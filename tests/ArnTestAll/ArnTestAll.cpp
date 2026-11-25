// ArnLib tests, all in one program: the test classes of ArnUtest1, ArnUtest2, ArnUtest3
// (when built with it) and ArnFTest1 run in this one process, one after another.
// A single test function can be given by name, e.g. "ArnTestAll testRpcBasic".

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <QCoreApplication>
#include <QtTest>

QList<QObject*>  arnUtest1Tests();
QList<QObject*>  arnUtest2Tests();
#ifdef ARNUTEST3
QList<QObject*>  arnUtest3Tests();
#endif
QList<QObject*>  arnFTest1Tests();

int  main( int argc, char* argv[])
{
    QCoreApplication  app( argc, argv);
    ArnM::setConsoleError( false);
    QList<QObject*>  tests;
    tests << arnUtest1Tests() << arnUtest2Tests();
#ifdef ARNUTEST3
    tests << arnUtest3Tests();
#endif
    tests << arnFTest1Tests();
    int  status = utRunTests( tests, argc, argv);
    qDeleteAll( tests);
    return status;
}
