#include "mainwindow.h"

#include <QApplication>
#include <QCoreApplication>

int main(int argc, char *argv[])
{
    QCoreApplication::setOrganizationName(QStringLiteral("FileExplorer"));
    QCoreApplication::setApplicationName(QStringLiteral("FileExplorer"));

    QApplication a(argc, argv);
    MainWindow w;
    w.show();
    return a.exec();
}
