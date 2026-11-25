// ArnLib unit tests 2: network and persist, all test classes in this one process

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <QCoreApplication>
#include <QtTest>

QObject*  newUtNet();
QObject*  newUtNet2();
QObject*  newUtPersist();
QObject*  newUtMitm();

//// The test classes of ArnUtest2, in run order (also used by ArnTestAll)
QList<QObject*>  arnUtest2Tests()
{
    QList<QObject*>  tests;
    tests << newUtNet() << newUtNet2() << newUtMitm() << newUtPersist();
    return tests;
}


#ifndef ARNUTEST_ALL
int  main( int argc, char* argv[])
{
    QCoreApplication  app( argc, argv);
    ArnM::setConsoleError( false);
    QList<QObject*>  tests = arnUtest2Tests();
    int  status = utRunTests( tests, argc, argv);
    qDeleteAll( tests);
    return status;
}
#endif
