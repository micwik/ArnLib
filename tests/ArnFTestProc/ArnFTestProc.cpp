// ArnLib function test helper: runs one case in this fresh process.
// Usage: ArnFTestProc <mode>, mode = normal | worker | beforeApp | destroyRoot  (ArnM life)
//                                  | preemDelete | preemExit                    (script jobs)
//                                  | coopWatchdog top|init|enter | preemRestart (script jobs)
//                                  | providerFolder | noCreateType               (Arn objects)
// Built with asserts on (debug).
// Results are printed as "FT key=value" lines on stdout. Exit code 0, or 2 for an unknown mode.

#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnItem.hpp>
#include <ArnInc/ArnPipe.hpp>
#include <ArnInc/ArnRpc.hpp>
#include <ArnInc/XStringMap.hpp>
#include <ArnInc/ArnCompat.hpp>
#include <ArnInc/ArnError.hpp>
#include <ArnInc/ArnLib.hpp>
#include <ArnInc/ArnScriptJob.hpp>
#include <ArnInc/ArnScriptJobs.hpp>
#include <QCoreApplication>
#include <QPoint>
#include <QThread>
#include <QTimer>
#include <QElapsedTimer>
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


//// Job factory without extensions
class FtJobFactory : public ArnScriptJobFactory
{
public:
    virtual bool  installExtension( const QString& id, ARN_JSENGINE& engine,
                                    const ArnScriptJobControl* jobControl = arnNullptr)
    {
        Q_UNUSED(id)  Q_UNUSED(engine)  Q_UNUSED(jobControl)
        return false;
    }
};

//// Add a job counting at path, arn.setIntNum() by path waits for the main thread at each step
static void  ftAddCountJob( ArnScriptJobs& jobs, const QString& path)
{
    ArnScriptJobControl*  ctrl = new ArnScriptJobControl( &jobs);
    ctrl->setName("FtCountJob");
    ctrl->setScript(
        "var n = 0;"
        "function jobInit() {}"
        "function jobEnter() {"
        "  n++;"
        "  arn.setIntNum('" + path.toUtf8() + "', n);"
        "  job.yield();"
        "}"
        "function jobLeave() {}");
    jobs.addJob( ctrl);
}

//// Run the events until the value at path is at least minValue, return true if reached
static bool  ftWaitValue( const QString& path, int minValue, int timeoutMs)
{
    QElapsedTimer  timer;
    timer.start();
    while (ArnM::valueInt( path) < minValue) {
        if (timer.elapsed() > timeoutMs)  return false;
        QCoreApplication::processEvents( QEventLoop::AllEvents, 10);
        QThread::msleep(1);
    }
    return true;
}

//// Run the events for ms
static void  ftRunEvents( int ms)
{
    QElapsedTimer  timer;
    timer.start();
    while (timer.elapsed() < ms) {
        QCoreApplication::processEvents( QEventLoop::AllEvents, 10);
        QThread::msleep(1);
    }
}

//// Report if the counting job has stopped, the value doesn't change for a while
static void  ftReportStopped( const QString& path)
{
    int  n = ArnM::valueInt( path);
    ftRunEvents( 300);
    ftOut("stopped", ArnM::valueInt( path) == n);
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

    if (mode == "destroyRoot") {  // Destroy of "/" destroys the children (not /Local/), root stays
        QCoreApplication  app( argc, argv);
        ArnM::setConsoleError( false);
        ArnM::setValue("/ft/r/a", 1);
        ArnM::setValue("/ft/r2/sub/b", 2);
        int  retiredErr = 0;
        QTimer::singleShot( 200, &app, [&]() {  // After postSetup() (Legal, Metric)
            QObject::connect( &ArnM::instance(), &ArnM::errorLogSig, &app,
                              [&retiredErr]( const QString&, uint code, void*) {
                if (code == ArnError::Retired)  ++retiredErr;
            });
            ArnM::destroyLink("/");
            QTimer::singleShot( 100, &app, [&]() {
                ArnM::setValue("/ft/r/new", 5);
                ftOut("rootUsable", ArnM::valueInt("/ft/r/new") == 5);
                ftOut("oldGone",    !ArnM::exist("/ft/r/a") && !ArnM::exist("/ft/r2/sub/b"));
                ftOut("localKept",  ArnM::exist( ftLegalPath)
                                 && ArnM::exist("/Local/Sys/Metric/ObjectLeaves/value"));
                ftOut("retiredErr", retiredErr);
                ftOut("legal",      ArnM::exist( ftLegalPath));
                app.quit();
            });
        });
        return app.exec();
    }

    if (mode == "providerFolder") {  // H10: a folder named "x!" is a plain folder, not a provider
        QCoreApplication  app( argc, argv);
        ArnM::setConsoleError( false);
        ArnM::setValue("/ft/pf/x!/y", 1);
        QTimer::singleShot( 0, &app, [&]() {
            {
                ArnItem  item;
                ftOut("opened",      item.open("/ft/pf/x!/"));
                ftOut("notProvider", !item.isProvider());
            }
            ftOut("isFolder", ArnM::isFolder("/ft/pf/x!/"));
            ftOut("items",    ArnM::items("/ft/pf/x!/") == QStringList("y"));
            ArnM::destroyLink("/ft/pf/");
            QTimer::singleShot( 100, &app, [&]() {
                ftOut("destroyed", !ArnM::exist("/ft/pf/x!/y") && !ArnM::exist("/ft/pf/x!/"));
                app.quit();
            });
        });
        return app.exec();
    }

    if (mode == "noCreateType") {  // N7: remote data with a type that can't be created is refused, no assert
        QCoreApplication  app( argc, argv);
        ArnM::setConsoleError( false);
        QStringList  errTexts;
        QObject::connect( &ArnM::instance(), &ArnM::errorLogSig, &app,
                          [&errTexts]( const QString& txt, uint, void*) { errTexts += txt; });
        int  voidId = Arn::metaTypeId("void");
        void*  voidData = voidId ? Arn::metaTypeCreate( voidId) : arnNullptr;
        ftOut("voidNoCreate", (voidId != 0) && !voidData);
        if (voidData)  Arn::metaTypeDestroy( voidId, voidData);

        //// Item import of a binary variant of type void
        ArnItem  v("/ft/nc/v");
        v = QVariant( QPoint( 1, 2));
        QByteArray  bin;
        bin += char( Arn::ExportCode::VariantBin);
        bin += char(0);
        bin += char( DATASTREAM_VER);
        bin += "void:";
        bin += "xyz";
        v.arnImport( bin);
        bool  isImpErr = errTexts.join(" ").contains("Can't create");
        ftOut("importRefused", isImpErr && (v.toVariant().toPoint() == QPoint( 1, 2)));

        //// Rpc call with a binary arg of type void
        errTexts.clear();
        QObject  receiver;
        ArnRpc  rpc;
        rpc.setMethodPrefix("rpc_");
        rpc.setReceiver( &receiver);
        rpc.setMode( ArnRpc::Mode::Provider);
        ArnPipe  req;
        bool  isOpen = rpc.open("/ft/nc/rpc") && req.open("/ft/nc/rpc");
        Arn::XStringMap  xsm;
        xsm.add("", "x");
        xsm.add("tb<void>", QByteArray( 1, '\0') + char( DATASTREAM_VER) + QByteArray("abc"));
        req = xsm.toXString();
        ftRunEvents( 200);
        ftOut("rpcRefused", isOpen && errTexts.join(" ").contains("Can't create"));
        ftOut("done", 1);
        return 0;
    }

    if (mode == "preemDelete") {  // M23: delete started preemptive jobs, the job thread stops
        QCoreApplication  app( argc, argv);
        ArnM::setConsoleError( false);
        const QString  path = "/ft/pd/n";
        FtJobFactory  factory;
        ArnScriptJobs*  jobs = new ArnScriptJobs;
        jobs->setFactory( &factory);
        ftAddCountJob( *jobs, path);
        jobs->start( ArnScriptJobs::Type::Preemptive);
        ftOut("running", ftWaitValue( path, 10, 5000));

        QElapsedTimer  timer;
        timer.start();
        delete jobs;
        ftOut("deleteMs", int( timer.elapsed()));
        ftReportStopped( path);
        return 0;
    }

    if (mode == "preemExit") {  // M23: app quits with preemptive jobs running, owner deleted after
        QCoreApplication  app( argc, argv);
        ArnM::setConsoleError( false);
        const QString  path = "/ft/pe/n";
        FtJobFactory  factory;
        int  ret;
        {
            QObject  owner;
            ArnScriptJobs*  jobs = new ArnScriptJobs( &owner);
            jobs->setFactory( &factory);
            ftAddCountJob( *jobs, path);
            jobs->start( ArnScriptJobs::Type::Preemptive);
            QTimer  poll;
            QObject::connect( &poll, &QTimer::timeout, &app, [&app, path]() {
                if (ArnM::valueInt( path) < 10)  return;
                ftOut("running", 1);
                app.quit();  // Job is still running
            });
            poll.start( 10);
            ret = app.exec();
        }  // Jobs deleted with owner, no event loop running
        ftReportStopped( path);
        return ret;
    }

    if (mode == "preemRestart") {  // A changed script restarts a preemptive job with the new script
        QCoreApplication  app( argc, argv);
        ArnM::setConsoleError( false);
        FtJobFactory  factory;
        ArnScriptJobs*  jobs = new ArnScriptJobs;
        jobs->setFactory( &factory);
        ArnScriptJobControl*  ctrl = new ArnScriptJobControl( jobs);
        ctrl->setName("FtRestartJob");
        ctrl->setScript(
            "var n = 0;"
            "function jobInit() {}"
            "function jobEnter() { n++;  arn.setIntNum('/ft/pr/old', n);  job.yield(); }"
            "function jobLeave() {}");
        jobs->addJob( ctrl);
        jobs->start( ArnScriptJobs::Type::Preemptive);
        ftOut("oldRunning", ftWaitValue("/ft/pr/old", 5, 5000));

        ctrl->setScript(
            "var m = 0;"
            "function jobInit() {}"
            "function jobEnter() { m++;  arn.setIntNum('/ft/pr/new', m);  job.yield(); }"
            "function jobLeave() {}");
        ftOut("newRunning", ftWaitValue("/ft/pr/new", 5, 5000));
        int  oldN = ArnM::valueInt("/ft/pr/old");
        ftRunEvents( 200);
        ftOut("oldStopped", ArnM::valueInt("/ft/pr/old") == oldN);
        delete jobs;
        ftOut("done", 1);
        return 0;
    }

    if (mode == "coopWatchdog") {  // M26: endless loop in script setup or first jobEnter is aborted
        QCoreApplication  app( argc, argv);
        ArnM::setConsoleError( false);
        QByteArray  loopCase = argc > 2 ? QByteArray( argv[2]) : QByteArray();
        QByteArray  script;
        if (loopCase == "top")
            script = "job.watchDog = 300;"
                     "function jobInit() {}"
                     "function jobEnter() { arn.setIntNum('/ft/cw/entered', 1);  job.yield(); }"
                     "function jobLeave() {}"
                     "while (true) {}";
        else if (loopCase == "init")
            script = "function jobInit() { job.watchDog = 300;  while (true) {} }"
                     "function jobEnter() { arn.setIntNum('/ft/cw/entered', 1);  job.yield(); }"
                     "function jobLeave() {}";
        else if (loopCase == "enter")
            script = "function jobInit() { job.watchDog = 300; }"
                     "function jobEnter() { arn.setIntNum('/ft/cw/entered', 1);  while (true) {} }"
                     "function jobLeave() {}";
        else {
            std::fprintf( stderr, "Unknown coopWatchdog case: %s\n", loopCase.constData());
            return 2;
        }

        FtJobFactory  factory;
        ArnScriptJobs  jobs;
        jobs.setFactory( &factory);
        ArnScriptJobControl*  ctrl = new ArnScriptJobControl( &jobs);
        ctrl->setName("FtCoopWatchdog");
        ctrl->setScript( script);
        QStringList  errTexts;
        QObject::connect( ctrl, &ArnScriptJobControl::errorText, &app,
                          [&errTexts]( const QString& txt) { errTexts += txt; });
        jobs.addJob( ctrl);

        QElapsedTimer  timer;
        timer.start();
        jobs.start( ArnScriptJobs::Type::Cooperative);
        while (!errTexts.join(" ").contains("timeout") && (timer.elapsed() < 3000))
            ftRunEvents( 10);
        int  ms = int( timer.elapsed());
        ftRunEvents( 300);
        ftOut("timeout", errTexts.join(" ").contains("timeout"));
        ftOut("entered", ArnM::valueInt("/ft/cw/entered"));
        ftOut("ms",      ms);
        return 0;
    }

    std::fprintf( stderr, "Unknown mode: %s\n", mode.constData());
    return 2;
}
