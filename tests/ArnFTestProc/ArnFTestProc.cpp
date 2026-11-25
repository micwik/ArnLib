// ArnLib function test helper: runs one ArnM life case in this fresh process.
// Usage: ArnFTestProc <mode>, mode = normal | worker | beforeApp
// Results are printed as "FT key=value" lines on stdout. Exit code 0, or 2 for an unknown mode.

#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnLib.hpp>
#include <QCoreApplication>
#include <QThread>
#include <QTimer>
#include <QAtomicInt>
#include <cstdio>

static QAtomicInt  ftWarnCount;  // ArnM "first used outside the main thread" warnings

static void  ftMsgHandler( QtMsgType type, const QMessageLogContext& ctx, const QString& msg)
{
    if (msg.contains("first used outside the main thread"))
        ftWarnCount.ref();
    Q_UNUSED(type)  Q_UNUSED(ctx)
    // Always stderr (Qt's default handler may log to the journal), checked by the test
    std::fprintf( stderr, "%s\n", qPrintable( msg));
    std::fflush( stderr);
}

static void  ftOut( const char* key, int value)
{
    std::printf("FT %s=%d\n", key, value);
    std::fflush( stdout);
}

static const char*  ftLegalPath = "/Local/Sys/Legal/ArnLib_LGPL/value";

//// Report the common results, then quit after the event loop has run a while (postSetup)
static void  ftReportLater( QCoreApplication& app, const char* valuePath)
{
    QTimer::singleShot( 200, &app, [&app, valuePath]() {
        ftOut("warn",           ftWarnCount.loadAcquire());
        ftOut("arnThreadIsApp", ArnM::instance().thread() == app.thread());
        ftOut("mainInMain",     ArnM::isMainThread());
        ftOut("threaded",       ArnM::isThreadedApp());
        ftOut("value",          ArnM::valueInt( valuePath));
        ftOut("legal",          ArnM::exist( ftLegalPath));
        app.quit();
    });
}


int  main( int argc, char* argv[])
{
    qInstallMessageHandler( &ftMsgHandler);
    QByteArray  mode = argc > 1 ? QByteArray( argv[1]) : QByteArray();

    if (mode == "normal") {
        QCoreApplication  app( argc, argv);
        ArnM::setConsoleError( false);
        ArnM::setValue("/ft/n/v", 3);
        ftReportLater( app, "/ft/n/v");
        return app.exec();
    }

    if (mode == "worker") {
        QCoreApplication  app( argc, argv);
        int  mainInWorker = -1;
        QThread*  worker = QThread::create( [&mainInWorker]() {
            ArnM::setValue("/ft/w/v", 5);  // First ArnM use, from this worker
            mainInWorker = ArnM::isMainThread();
        });
        QObject::connect( worker, &QThread::finished, &app, [&]() {
            ftOut("mainInWorker", mainInWorker);
            ftReportLater( app, "/ft/w/v");
        });
        QTimer::singleShot( 0, &app, [worker]() { worker->start(); });  // Main event loop is running
        int  ret = app.exec();
        worker->wait();
        delete worker;
        return ret;
    }

    if (mode == "beforeApp") {
        ArnM::setValue("/ft/b/v", 7);  // First ArnM use, no QCoreApplication yet
        QCoreApplication  app( argc, argv);
        ftReportLater( app, "/ft/b/v");
        return app.exec();
    }

    std::fprintf( stderr, "Unknown mode: %s\n", mode.constData());
    return 2;
}
