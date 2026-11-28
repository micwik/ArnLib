// ArnLib function tests: ArnM life (first use, main thread, exit), each case in a fresh
// helper process (ArnFTestProc), as ArnM is set up only once per process.

#include "../common/UtestCommon.hpp"
#include <QtTest>
#include <QMap>


class FtArnM : public QObject
{
    Q_OBJECT

private slots:
    void  testFirstUseWorker();
    void  testFirstUseBeforeApp();
    void  testCleanExit_data();
    void  testCleanExit();
    void  testDestroyRoot();
    void  testProviderFolder();
    void  testNoCreateType();
};


//// L5: first ArnM use from a worker, the QCoreApplication thread becomes the main thread
void  FtArnM::testFirstUseWorker()
{
    QMap<QString,int>  out;
    QString  err;
    int  exitCode = -1;
    UT_RUN_HELPER( FT_PROCPATH, QStringList() << "worker", out, err, exitCode);
    QCOMPARE( exitCode, 0);
    QCOMPARE( out.value("warn", -1), 1);            // Warned once
    QCOMPARE( out.value("arnThreadIsApp", -1), 1);  // ArnM moved to the app thread
    QCOMPARE( out.value("mainInMain", -1), 1);
    QCOMPARE( out.value("mainInWorker", -1), 0);
    QCOMPARE( out.value("threaded", -1), 1);
    QCOMPARE( out.value("value", -1), 5);           // Value set from the worker
    QCOMPARE( out.value("legal", -1), 1);           // postSetup() has run
}


//// L5: first ArnM use before QCoreApplication exists, that thread is the main thread
void  FtArnM::testFirstUseBeforeApp()
{
    QMap<QString,int>  out;
    QString  err;
    int  exitCode = -1;
    UT_RUN_HELPER( FT_PROCPATH, QStringList() << "beforeApp", out, err, exitCode);
    QCOMPARE( exitCode, 0);
    QCOMPARE( out.value("warn", -1), 0);
    QCOMPARE( out.value("arnThreadIsApp", -1), 1);
    QCOMPARE( out.value("mainInMain", -1), 1);
    QCOMPARE( out.value("threaded", -1), 0);
    QCOMPARE( out.value("value", -1), 7);
    QCOMPARE( out.value("legal", -1), 1);           // postSetup() ran when the event loop started
}


void  FtArnM::testCleanExit_data()
{
    QTest::addColumn<QString>("mode");
    QTest::newRow("normal")    << QString("normal");
    QTest::newRow("worker")    << QString("worker");
    QTest::newRow("beforeApp") << QString("beforeApp");
}


//// L5: the process exits normally, no Qt timer or thread warnings (post routine stops the timer)
void  FtArnM::testCleanExit()
{
    QFETCH( QString, mode);
    QMap<QString,int>  out;
    QString  err;
    int  exitCode = -1;
    UT_RUN_HELPER( FT_PROCPATH, QStringList() << mode, out, err, exitCode);
    QCOMPARE( exitCode, 0);
    QVERIFY( out.contains("legal"));  // Ran to the end
    const char*  badTexts[] = { "Timers cannot", "QThread: Destroyed", "QObject::killTimer",
                                "QBasicTimer", "Cannot create children", nullptr };
    for (int i = 0; badTexts[i]; ++i)
        QVERIFY2( !err.contains( badTexts[i]), qPrintable( err));
}


//// Destroy of "/" destroys its children except /Local/, the root stays usable
void  FtArnM::testDestroyRoot()
{
    QMap<QString,int>  out;
    QString  err;
    int  exitCode = -1;
    UT_RUN_HELPER( FT_PROCPATH, QStringList() << "destroyRoot", out, err, exitCode);
    QCOMPARE( exitCode, 0);
    QCOMPARE( out.value("rootUsable", -1), 1);  // New objects can be created
    QCOMPARE( out.value("oldGone", -1), 1);
    QCOMPARE( out.value("localKept", -1), 1);   // /Local/Sys/... not destroyed
    QCOMPARE( out.value("retiredErr", -1), 0);
    const char*  badTexts[] = { "Timers cannot", "QThread: Destroyed", "QObject::killTimer",
                                "QBasicTimer", "Cannot create children", nullptr };
    for (int i = 0; badTexts[i]; ++i)
        QVERIFY2( !err.contains( badTexts[i]), qPrintable( err));
}


//// H10: a folder named with a trailing "!" is a plain folder, open, items and destroy don't crash
void  FtArnM::testProviderFolder()
{
    QMap<QString,int>  out;
    QString  err;
    int  exitCode = -1;
    UT_RUN_HELPER( FT_PROCPATH, QStringList() << "providerFolder", out, err, exitCode);
    QCOMPARE( exitCode, 0);  // No crash
    QCOMPARE( out.value("opened", -1), 1);
    QCOMPARE( out.value("notProvider", -1), 1);
    QCOMPARE( out.value("isFolder", -1), 1);
    QCOMPARE( out.value("items", -1), 1);
    QCOMPARE( out.value("destroyed", -1), 1);
}


//// N7: import and rpc arg of a type that can't be created (void) are refused, no assert (helper has asserts on)
void  FtArnM::testNoCreateType()
{
    QMap<QString,int>  out;
    QString  err;
    int  exitCode = -1;
    UT_RUN_HELPER( FT_PROCPATH, QStringList() << "noCreateType", out, err, exitCode);
    QCOMPARE( exitCode, 0);  // No assert abort
    QCOMPARE( out.value("voidNoCreate", -1), 1);  // Precondition: void can't be created
    QCOMPARE( out.value("importRefused", -1), 1);
    QCOMPARE( out.value("rpcRefused", -1), 1);
    QCOMPARE( out.value("done", -1), 1);
}


QObject*  newFtArnM()  { return new FtArnM; }

#include "FtArnM.moc"
