#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSqlDatabase>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void on_btn_details_clicked();

    void on_le_search_returnPressed();

    void on_le_search_textChanged();

    void on_btn_search_clicked();

private:
    Ui::MainWindow *ui;

    void setupUI();
    bool connectToDb();
    void fillAnalyticsTabWithInitialData();
    void triggerSearchAction();

    QSqlDatabase db;
    QStringList searchCache;

};

#endif // MAINWINDOW_H
