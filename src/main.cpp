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
    // TODO: the Windows .exe icon itself requires a real .ico + .rc at build time.
    QApplication::setWindowIcon(QIcon(":/sprites/sprites/gate_and.svg"));

    MainWindow w;
    w.show();
    return app.exec();
}
