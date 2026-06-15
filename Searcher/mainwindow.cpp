#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QSettings>
#include <QFile>
#include <QMessageBox>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QHeaderView>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    // setup user interface
    setupUI();
    // connect to DB
    if (!connectToDb()) {
        QMessageBox::critical(this, "Database Connection Error",
            "Unable to connect to database.\nCheck parameters inside 'config.ini'.");
        ui->btn_search->setDisabled(true);
    } else {
        fillAnalyticsTabWithInitialData();
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}

// set user interface settings
void MainWindow::setupUI()
{
    // common settings
    this->setWindowTitle("Поисковая система");
    this->resize(950, 650);
    ui->tabWidget->setCurrentIndex(0);

    // tab 1: Search panel
    ui->le_search->setPlaceholderText("Впишите слова поиска (максимум 4 слова через пробел)...");
    ui->btn_search->setDisabled(true);

    // tab 2: Analytics panel
    ui->btn_details->setDisabled(true);
}

// set up connection with database
bool MainWindow::connectToDb()
{
    // load configuration settings
    QSettings settings("config.ini", QSettings::IniFormat);
    // database connection parameters
    QString dbHost = settings.value("DB/Host", "localhost").toString();
    int dbPort = settings.value("DB/Port", 5432).toInt();
    QString dbName = settings.value("DB/Name", "search_engine_db").toString();
    QString dbUser = settings.value("DB/User", "postgres").toString();
    QString dbPass = settings.value("DB/Password", "").toString();

    db = QSqlDatabase::addDatabase("QPSQL");
    db.setHostName(dbHost);
    db.setPort(dbPort);
    db.setDatabaseName(dbName);
    db.setUserName(dbUser);
    db.setPassword(dbPass);

    if (!db.open()) {
        qCritical() << "database connection failed: " << db.lastError().text();
        return false;
    }
    qInfo() << "successfully established connection with PostgreSQL server.";
    return true;
}

// fill analytics tab with initial data from the database
void MainWindow::fillAnalyticsTabWithInitialData()
{
    qInfo() << "fill metrics table with initial data process starts...";
    // prepare metric table
    ui->table_metrics->setColumnCount(2);
    ui->table_metrics->setRowCount(0);
    ui->table_metrics->setHorizontalHeaderLabels(QStringList() << "Слово" << "Частота в базе");
    ui->table_metrics->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    ui->table_metrics->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    // get all metrics data from database
    QString sqlQuery =
        "SELECT words.word, SUM(word_document.frequency) as frequency_sum "
        "FROM words "
        "JOIN word_document ON words.id = word_document.word_id "
        "GROUP BY words.id, words.word "
        "ORDER BY words.word ASC;";
    QSqlQuery query(db);
    if (!query.exec(sqlQuery))
    {
        qCritical() << "Error to get data from database: "<< query.lastError().text();
        return;
    }
    // word counter
    int gridRowIdx = 0;
    // process db response and fill metrics table
    while (query.next()) {
        ui->table_metrics->insertRow(gridRowIdx);
        ui->table_metrics->setItem(gridRowIdx, 0, new QTableWidgetItem(query.value(0).toString()));
        ui->table_metrics->setItem(gridRowIdx, 1, new QTableWidgetItem(query.value(1).toString()));
        gridRowIdx++;
    }
    qInfo() << "fill metrics table with initial data process successfully finished.";
}

void MainWindow::on_btn_details_clicked()
{
    // reset relevance table
    ui->table_relevance->setVisible(false);
    ui->table_relevance->setRowCount(0);
    if (searchCache.isEmpty()) return;

    // prepare table to fill
    ui->table_relevance->setColumnCount(2);
    ui->table_relevance->setHorizontalHeaderLabels(QStringList() << "Путь к файлу" << "Общая релевантность");
    ui->table_relevance->verticalHeader()->setVisible(false);
    ui->table_relevance->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    ui->table_relevance->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    // get part of query string from input data
    // instead of words it contains signs ? to protect from SQL-injection
    QString SQLPlaceholdersString;
    for (int idx = 0; idx < searchCache.size(); ++idx) {
        SQLPlaceholdersString += (idx == 0) ? "?" : ", ?";
    }

    // create full query string
    QString sqlString =
        "SELECT d.filepath, SUM(wd.frequency) as total_aggregated_relevance "
        "FROM documents d "
        "JOIN word_document wd ON d.id = wd.document_id "
        "JOIN words w ON wd.word_id = w.id "
        "WHERE w.word IN (" + SQLPlaceholdersString + ") "
        "GROUP BY d.id, d.filepath "
        "HAVING COUNT(DISTINCT w.id) = ? "
        "ORDER BY total_aggregated_relevance DESC;";

    QSqlQuery sqlQuery(db);
    sqlQuery.prepare(sqlString);

    // fill sql query with input data (words) and its count
    for (const QString &term : searchCache) {
        sqlQuery.addBindValue(term);
    }
    sqlQuery.addBindValue(searchCache.size());

    // execute sql query
    if (!sqlQuery.exec()){
        QMessageBox::critical(this, "Database error", "Some database error occurred.");
        return;
    }

    // fill relevance table
    int rowNumber = 0;
    while (sqlQuery.next()) {
        ui->table_relevance->insertRow(rowNumber);
        ui->table_relevance->setItem(rowNumber, 0, new QTableWidgetItem(sqlQuery.value(0).toString()));
        ui->table_relevance->setItem(rowNumber, 1, new QTableWidgetItem(sqlQuery.value(1).toString()));
        rowNumber++;
    }
    if (rowNumber > 0) {
        ui->table_relevance->setVisible(true);
    }
}

void MainWindow::on_le_search_returnPressed()
{
    triggerSearchAction();
}

// check data inserted by user to enable search button
void MainWindow::on_le_search_textChanged()
{
    // get text from input
    QString rawText = ui->le_search->text().trimmed();

    // filter illegal characters
    // \p{L} — any letter, \p{N} — any digit, \s — space
    rawText.remove(QRegularExpression("[^\\p{L}\\p{N}\\s]"));

    QStringList separateTokensList = rawText.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);

    // check words number bounds (0 < words <= 4)
    if (separateTokensList.isEmpty() || separateTokensList.size() > 4) {
        ui->btn_search->setDisabled(true);
    } else {
        ui->btn_search->setEnabled(true);
    }
}

void MainWindow::on_btn_search_clicked()
{
    triggerSearchAction();
}

// find requested data in database and display it
void MainWindow::triggerSearchAction() {
    // check if search button disabled
    if (!ui->btn_search->isEnabled()) return;

    // prepare panel output components to display new data
    ui->list_result->clear();
    ui->table_relevance->setRowCount(0);
    ui->btn_details->setDisabled(true);

    // get and prepare data from input field
    QString rawSearchText = ui->le_search->text().toLower();
    rawSearchText.remove(QRegularExpression("[^\\p{L}\\p{N}\\s]"));

    searchCache = rawSearchText.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
    if (searchCache.isEmpty()) return;

    // get part of query string from input data
    // instead of words it contains signs ? to protect from SQL-injection
    QString SQLPlaceholdersString;
    for (int idx = 0; idx < searchCache.size(); ++idx) {
        SQLPlaceholdersString += (idx == 0) ? "?" : ", ?";
    }

    // create full query string
    QString queryString =
        "SELECT d.filepath, SUM(wd.frequency) as total_aggregated_relevance "
        "FROM documents d "
        "JOIN word_document wd ON d.id = wd.document_id "
        "JOIN words w ON wd.word_id = w.id "
        "WHERE w.word IN (" + SQLPlaceholdersString + ") "
        "GROUP BY d.id, d.filepath "
        "HAVING COUNT(DISTINCT w.id) = ? "
        "ORDER BY total_aggregated_relevance DESC "
        "LIMIT 10;";

    QSqlQuery sqlQuery(db);
    sqlQuery.prepare(queryString);

    // fill sql query with input data (words) and its count
    for (const QString &term : searchCache) {
        sqlQuery.addBindValue(term);
    }
    sqlQuery.addBindValue(searchCache.size());

    // execute sql query
    if (!sqlQuery.exec()) {
        QMessageBox::critical(this, "Database error", "Some database error occurred.");
        return;
    }

    bool matchingRecordsFound = false;
    // process results
    while (sqlQuery.next()) {
        matchingRecordsFound = true;
        QString docPath = sqlQuery.value(0).toString();
        int frequency = sqlQuery.value(1).toInt();

        ui->list_result->addItem(QString("%1 -> [Total frequency: %2]").arg(docPath).arg(frequency));
    }

    if (!matchingRecordsFound) {
        ui->list_result->addItem("Query сompleted: No matched records.");
    } else {
        ui->btn_details->setEnabled(true);
    }
}
