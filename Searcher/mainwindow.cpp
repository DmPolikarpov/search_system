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
    // prepare table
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
