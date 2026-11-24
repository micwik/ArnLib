// ArnLib unit tests 2: network and persist, all test classes in this one process

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <QCoreApplication>
#include <QtTest>

QObject*  newUtNet();
QObject*  newUtPersist();
QObject*  newUtNet2();
QObject*  newUtDiscover();

int  main( int argc, char* argv[])
{
    QCoreApplication  app( argc, argv);
    ArnM::setConsoleError( false);
    QList<QObject*>  tests;
    tests << newUtNet() << newUtNet2() << newUtPersist() << newUtDiscover();
    int  status = utRunTests( tests, argc, argv);
    qDeleteAll( tests);
    return status;
}
