#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    MainWindow executionInterfaceWindow;
    executionInterfaceWindow.show();
    
    return app.exec();
}