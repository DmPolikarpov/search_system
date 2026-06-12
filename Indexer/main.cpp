#include <QCoreApplication>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QTextStream>
#include <QRegularExpression>
#include <QDebug>
#include <QMap>

bool initializeDatabaseSchema(QSqlDatabase &db);

int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);
    qInfo() << "***** Search Engine Indexer Service Started *****";

    // configuration loading (read config.ini)
    QSettings settings("config.ini", QSettings::IniFormat);

    // database connection parameters
    QString dbHost = settings.value("DB/Host", "localhost").toString();
    int dbPort = settings.value("DB/Port", 5432).toInt();
    QString dbName = settings.value("DB/Name", "search_engine_db").toString();
    QString dbUser = settings.value("DB/User", "postgres").toString();
    QString dbPass = settings.value("DB/Password", "").toString();

    // directories to parse
    QString dirsStr = settings.value("Indexer/Directories", "").toString();
    // files extensions to parse
    QString extsStr = settings.value("Indexer/Extensions", "txt").toString();

    if (dirsStr.isEmpty()) {
        qCritical() << "Error: No target directories specified in config.ini!";
        return 1;
    }

    // parse directories and file extensions
    QStringList directories = dirsStr.split(";", Qt::SkipEmptyParts);
    QStringList extensions = extsStr.split(",", Qt::SkipEmptyParts);

    QStringList nameFilters;
    for (const QString &ext : extensions) {
        nameFilters << "*." + ext.trimmed();
    }

    // database connection initialization
    QSqlDatabase db = QSqlDatabase::addDatabase("QPSQL");
    db.setHostName(dbHost);
    db.setPort(dbPort);
    db.setDatabaseName(dbName);
    db.setUserName(dbUser);
    db.setPassword(dbPass);

    if (!db.open()) {
        qCritical() << "database connection failed: " << db.lastError().text();
        return 1;
    }
    qInfo() << "successfully established connection with PostgreSQL server.";

    // switch off localization to get message in console in English
    db.exec("SET lc_messages TO 'en_US.UTF-8';");

    // setup Database Schema
    if (!initializeDatabaseSchema(db)) {
        qCritical() << "database structure setup failed.";
        return 1;
    }

    // iterate file system recursively
    for (const QString &rawPath : directories) {
        QDir targetDir(rawPath.trimmed());
        if (!targetDir.exists()) {
            qWarning() << "target directory does not exist, skipping: " << rawPath;
            continue;
        }

        qInfo() << "scanning path recursively:" << targetDir.absolutePath();

        // initialize file iterator
        QDirIterator it(targetDir.absolutePath(), nameFilters, QDir::Files, QDirIterator::Subdirectories);

        while (it.hasNext()) {
            QString filePath = it.next();
            qInfo() << "processing file: " << filePath;

            // initiate database transaction
            db.transaction();

            // insert new record or update existing one to get the ID
            QSqlQuery docQuery(db);
            docQuery.prepare("INSERT INTO documents (filepath) VALUES (?) "
                             "ON CONFLICT (filepath) DO UPDATE SET filepath = EXCLUDED.filepath "
                             "RETURNING id;");
            docQuery.addBindValue(filePath);

            if (!docQuery.exec() || !docQuery.next()) {
                qWarning() << "failed to register document in database: " << docQuery.lastError().text();
                db.rollback();
                continue;
            }
            int docId = docQuery.value(0).toInt();

            // clear old reference indexes for this document to prevent duplicate counting during re-indexing
            QSqlQuery deleteQuery(db);
            deleteQuery.prepare("DELETE FROM word_document WHERE document_id = ?;");
            deleteQuery.addBindValue(docId);
            if (!deleteQuery.exec()) {
                qWarning() << "failed to clean legacy indexes: " << deleteQuery.lastError().text();
                db.rollback();
                continue;
            }

            // tokenization and parsing of text file
            QFile file(filePath);
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                qWarning() << "system could not open file for reading: " << filePath;
                db.rollback();
                continue;
            }

            QTextStream in(&file);
            in.setCodec("UTF-8");

            QMap<QString, int> wordFreqMap;
            // get all punctuation marks, line breaks, tabs, and digits
            QRegularExpression cleanerPattern("[\\p{P}\\n\\r\\t\\d]");

            while (!in.atEnd()) {
                QString line = in.readLine().toLower();
                line.replace(cleanerPattern, " "); // replace bad characters with empty spaces

                // splits string into clean independent vocabulary tokens
                QStringList tokens = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);

                for (const QString &token : tokens) {
                    // discard extremely short noise words and too long strings
                    if (token.length() < 3 || token.length() > 32) continue;
                    wordFreqMap[token]++; // increment dictionary frequency weight
                }
            }
            file.close();

            // if the file was completely empty or contained only stop-words, commit the document record and proceed
            if (wordFreqMap.isEmpty()) {
                db.commit();
                continue;
            }

            // load data
            bool fileIndexingSuccess = true;
            QMap<QString, int>::const_iterator mapIt = wordFreqMap.constBegin();

            while (mapIt != wordFreqMap.constEnd()) {
                QString word = mapIt.key();
                int frequency = mapIt.value();

                // update token record
                QSqlQuery wordQuery(db);
                wordQuery.prepare("INSERT INTO words (word) VALUES (?) "
                                  "ON CONFLICT (word) DO UPDATE SET word = EXCLUDED.word "
                                  "RETURNING id;");
                wordQuery.addBindValue(word);

                if (!wordQuery.exec() || !wordQuery.next()) {
                    qWarning() << "dictionary structural insert error:" << wordQuery.lastError().text();
                    fileIndexingSuccess = false;
                    break;
                }
                int wordId = wordQuery.value(0).toInt();

                // create reference link
                QSqlQuery linkQuery(db);
                linkQuery.prepare("INSERT INTO word_document (word_id, document_id, frequency) "
                                  "VALUES (?, ?, ?);");
                linkQuery.addBindValue(wordId);
                linkQuery.addBindValue(docId);
                linkQuery.addBindValue(frequency);

                if (!linkQuery.exec()) {
                    qWarning() << "reference link insertion error:" << linkQuery.lastError().text();
                    fileIndexingSuccess = false;
                    break;
                }

                ++mapIt;
            }

            // transaction control
            if (fileIndexingSuccess) {
                db.commit();
                qInfo() << "successfully indexed and mapped: " << filePath << "with" << wordFreqMap.size() << "unique terms.";
            } else {
                db.rollback();
                qWarning() << "critical parsing failure. Changes rolled back securely for document: " << filePath;
            }
        }
    }

    qInfo() << "***** Indexing Background Pipeline Completed ******";
    return 0;
}

bool initializeDatabaseSchema(QSqlDatabase &db) {
    QSqlQuery query(db);

    // create documents tracking table
    if (!query.exec("CREATE TABLE IF NOT EXISTS documents ("
                    "id SERIAL PRIMARY KEY, "
                    "filepath TEXT UNIQUE NOT NULL);")) {
        qCritical() << "failed to create documents table: " << query.lastError().text();
        return false;
    }

    // create dictionary table
    if (!query.exec("CREATE TABLE IF NOT EXISTS words ("
                    "id SERIAL PRIMARY KEY, "
                    "word VARCHAR(32) UNIQUE NOT NULL);")) {
        qCritical() << "failed to create words table: " << query.lastError().text();
        return false;
    }

    // create many-to-many cross-reference table with frequency weights
    if (!query.exec("CREATE TABLE IF NOT EXISTS word_document ("
                    "word_id INT REFERENCES words(id) ON DELETE CASCADE, "
                    "document_id INT REFERENCES documents(id) ON DELETE CASCADE, "
                    "frequency INT NOT NULL, "
                    "PRIMARY KEY (word_id, document_id));")) {
        qCritical() << "failed to create word_document table: " << query.lastError().text();
        return false;
    }

    return true;
}
