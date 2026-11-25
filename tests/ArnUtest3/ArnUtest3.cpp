// ArnLib unit tests 3: tests needing external libs (mDNS), all test classes in this one process

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <QCoreApplication>
#include <QtTest>

QObject*  newUtDiscover();

//// The test classes of ArnUtest3, in run order (also used by ArnTestAll)
QList<QObject*>  arnUtest3Tests()
{
    QList<QObject*>  tests;
    tests << newUtDiscover();
    return tests;
}


#ifndef ARNUTEST_ALL
int  main( int argc, char* argv[])
{
    QCoreApplication  app( argc, argv);
    ArnM::setConsoleError( false);
    QList<QObject*>  tests = arnUtest3Tests();
    int  status = utRunTests( tests, argc, argv);
    qDeleteAll( tests);
    return status;
}
#endif
