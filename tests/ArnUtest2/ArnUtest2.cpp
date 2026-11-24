// ArnLib unit tests 2: network and persist, all test classes in this one process

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <QCoreApplication>
#include <QtTest>

QObject*  newUtNet();
QObject*  newUtPersist();

int  main( int argc, char* argv[])
{
    QCoreApplication  app( argc, argv);
    ArnM::setConsoleError( false);
    QList<QObject*>  tests;
    tests << newUtNet() << newUtPersist();
    int  status = utRunTests( tests, argc, argv);
    qDeleteAll( tests);
    return status;
}
