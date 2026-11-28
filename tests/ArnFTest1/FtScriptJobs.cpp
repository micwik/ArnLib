// ArnLib function tests: preemptive ArnScriptJobs stop, each case in a fresh helper process
// (ArnFTestProc), as a failure is a hang or a crash.

#include "../common/UtestCommon.hpp"
#include <QtTest>
#include <QMap>


class FtScriptJobs : public QObject
{
    Q_OBJECT

private slots:
    void  testPreemptiveDelete();
    void  testPreemptiveExit();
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


QObject*  newFtScriptJobs()  { return new FtScriptJobs; }

#include "FtScriptJobs.moc"
