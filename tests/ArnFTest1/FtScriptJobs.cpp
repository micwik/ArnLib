// ArnLib function tests: preemptive ArnScriptJobs stop and the cooperative watchdog, each case
// in a fresh helper process (ArnFTestProc), as a failure is a hang or a crash.

#include "../common/UtestCommon.hpp"
#include <QtTest>
#include <QMap>


class FtScriptJobs : public QObject
{
    Q_OBJECT

private slots:
    void  testPreemptiveDelete();
    void  testPreemptiveExit();
    void  testCooperativeWatchdogSetup_data();
    void  testCooperativeWatchdogSetup();
    void  testPreemptiveRestart();
};


static const char*  ftBadTexts[] = { "QThread: Destroyed", "waited >10s", nullptr };


//// M23: deleting started preemptive jobs stops the job thread, no hang (the job waits for the
//// main thread in arn.setIntNum() by path)
void  FtScriptJobs::testPreemptiveDelete()
{
    QMap<QString,int>  out;
    QString  err;
    int  exitCode = -1;
    UT_RUN_HELPER( FT_PROCPATH, QStringList() << "preemDelete", out, err, exitCode);
    QCOMPARE( exitCode, 0);
    QCOMPARE( out.value("running", -1), 1);
    QVERIFY2( out.value("deleteMs", 99999) < 3000, qPrintable( QString::number( out.value("deleteMs", -1))));
    QCOMPARE( out.value("stopped", -1), 1);
    for (int i = 0; ftBadTexts[i]; ++i)
        QVERIFY2( !err.contains( ftBadTexts[i]), qPrintable( err));
}


//// M23: the app quits with preemptive jobs running, deleting their owner after the event loop
//// stops the job thread and the process exits normally
void  FtScriptJobs::testPreemptiveExit()
{
    QMap<QString,int>  out;
    QString  err;
    int  exitCode = -1;
    UT_RUN_HELPER( FT_PROCPATH, QStringList() << "preemExit", out, err, exitCode);
    QCOMPARE( exitCode, 0);
    QCOMPARE( out.value("running", -1), 1);
    QCOMPARE( out.value("stopped", -1), 1);
    for (int i = 0; ftBadTexts[i]; ++i)
        QVERIFY2( !err.contains( ftBadTexts[i]), qPrintable( err));
}


//// M26: an endless loop in a cooperative job's top level code, jobInit() or first jobEnter()
//// is aborted by the watchdog, no hang. After a setup timeout the job is not entered.
void  FtScriptJobs::testCooperativeWatchdogSetup_data()
{
    QTest::addColumn<QString>("loopCase");
    QTest::addColumn<int>("entered");
    QTest::newRow("top")   << "top"   << 0;
    QTest::newRow("init")  << "init"  << 0;
    QTest::newRow("enter") << "enter" << 1;
}


void  FtScriptJobs::testCooperativeWatchdogSetup()
{
    QFETCH( QString, loopCase);
    QFETCH( int, entered);
    QMap<QString,int>  out;
    QString  err;
    int  exitCode = -1;
    UT_RUN_HELPER( FT_PROCPATH, QStringList() << "coopWatchdog" << loopCase, out, err, exitCode);
    QCOMPARE( exitCode, 0);
    QCOMPARE( out.value("timeout", -1), 1);
    QVERIFY2( out.value("ms", 99999) < 2500, qPrintable( QString::number( out.value("ms", -1))));
    QCOMPARE( out.value("entered", -1), entered);
}


//// A changed script restarts a running preemptive job with the new script, the old stops
void  FtScriptJobs::testPreemptiveRestart()
{
    QMap<QString,int>  out;
    QString  err;
    int  exitCode = -1;
    UT_RUN_HELPER( FT_PROCPATH, QStringList() << "preemRestart", out, err, exitCode);
    QCOMPARE( exitCode, 0);
    QCOMPARE( out.value("oldRunning", -1), 1);
    QCOMPARE( out.value("newRunning", -1), 1);
    QCOMPARE( out.value("oldStopped", -1), 1);
    QCOMPARE( out.value("done", -1), 1);
    for (int i = 0; ftBadTexts[i]; ++i)
        QVERIFY2( !err.contains( ftBadTexts[i]), qPrintable( err));
}


QObject*  newFtScriptJobs()  { return new FtScriptJobs; }

#include "FtScriptJobs.moc"
