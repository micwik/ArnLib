// ArnLib function tests 1: tests using helper processes, all test classes run in this process

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <QCoreApplication>
#include <QtTest>

QObject*  newFtArnM();
QObject*  newFtSslNoRes();
QObject*  newFtScriptJobs();

//// The test classes of ArnFTest1, in run order (also used by ArnTestAll)
QList<QObject*>  arnFTest1Tests()
{
    QList<QObject*>  tests;
    tests << newFtArnM() << newFtSslNoRes() << newFtScriptJobs();
    return tests;
}


#ifndef ARNUTEST_ALL
int  main( int argc, char* argv[])
{
    QCoreApplication  app( argc, argv);
    ArnM::setConsoleError( false);
    QList<QObject*>  tests = arnFTest1Tests();
    int  status = utRunTests( tests, argc, argv);
    qDeleteAll( tests);
    return status;
}
#endif
