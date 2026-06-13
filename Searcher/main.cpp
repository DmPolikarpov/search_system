#include <QApplication>
#include "mainwindow.h"

#include <QFile>
#include <QDebug>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // connect styles
    QFile styleFile(":/style.qss");
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        QString qss = QLatin1String(styleFile.readAll());
        app.setStyleSheet(qss);
        styleFile.close();
    } else {
        qDebug() << "Cannot apply styles";
    }

    MainWindow w;
    w.show();
    
    return app.exec();
}
