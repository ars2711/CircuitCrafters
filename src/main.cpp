#include <QApplication>
#include <QCoreApplication>
#include <QIcon>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("ars2711");
    QCoreApplication::setApplicationName("CircuitCrafters");

    // Runtime icon
    QApplication::setWindowIcon(QIcon(":/sprites/sprites/gate_and.svg"));

    MainWindow w;
    w.show();
    return app.exec();
}
