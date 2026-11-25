// ArnLib function tests: ArnM life (first use, main thread, exit), each case in a fresh
// helper process (ArnFTestProc), as ArnM is set up only once per process.

#include "../common/UtestCommon.hpp"
#include <QtTest>
#include <QProcess>
#include <QFileInfo>
#include <QMap>


class FtArnM : public QObject
{
    Q_OBJECT

    //// Run the helper in mode, results from its "FT key=value" lines
    static bool  runProc( const QString& mode, QMap<QString,int>& out, QString& err, int& exitCode,
                          QString& failText)
    {
        QString  procPath = QString::fromUtf8( FT_PROCPATH);
        if (!QFileInfo( procPath).isExecutable()) {
            failText = "Helper not found: " + procPath;
            return false;
        }
        QProcess  proc;
        proc.start( procPath, QStringList() << mode);
        if (!proc.waitForFinished( 15000)) {
            proc.kill();
            proc.waitForFinished( 2000);
            failText = "Helper timeout, mode=" + mode;
            return false;
        }
        if (proc.exitStatus() != QProcess::NormalExit) {
            failText = "Helper crashed, mode=" + mode;
            return false;
        }
        exitCode = proc.exitCode();
        err = QString::fromUtf8( proc.readAllStandardError());
        foreach (const QByteArray& line, proc.readAllStandardOutput().split('\n')) {
            if (!line.startsWith("FT "))  continue;
            int  eq = line.indexOf('=');
            if (eq < 0)  continue;
            out.insert( QString::fromUtf8( line.mid( 3, eq - 3)), line.mid( eq + 1).toInt());
        }
        return true;
    }

private slots:
    void  testFirstUseWorker();
    void  testFirstUseBeforeApp();
    void  testCleanExit_data();
    void  testCleanExit();
};


//// L5: first ArnM use from a worker, the QCoreApplication thread becomes the main thread
void  FtArnM::testFirstUseWorker()
{
    QMap<QString,int>  out;
    QString  err, failText;
    int  exitCode = -1;
    if (!runProc("worker", out, err, exitCode, failText)) {
        if (failText.startsWith("Helper not found"))  QSKIP( qPrintable( failText));
        QFAIL( qPrintable( failText));
    }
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
    QString  err, failText;
    int  exitCode = -1;
    if (!runProc("beforeApp", out, err, exitCode, failText)) {
        if (failText.startsWith("Helper not found"))  QSKIP( qPrintable( failText));
        QFAIL( qPrintable( failText));
    }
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
    QString  err, failText;
    int  exitCode = -1;
    if (!runProc( mode, out, err, exitCode, failText)) {
        if (failText.startsWith("Helper not found"))  QSKIP( qPrintable( failText));
        QFAIL( qPrintable( failText));
    }
    QCOMPARE( exitCode, 0);
    QVERIFY( out.contains("legal"));  // Ran to the end
    const char*  badTexts[] = { "Timers cannot", "QThread: Destroyed", "QObject::killTimer",
                                "QBasicTimer", "Cannot create children", nullptr };
    for (int i = 0; badTexts[i]; ++i)
        QVERIFY2( !err.contains( badTexts[i]), qPrintable( err));
}


QObject*  newFtArnM()  { return new FtArnM; }

#include "FtArnM.moc"
