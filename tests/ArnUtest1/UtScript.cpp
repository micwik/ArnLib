// ArnLib unit tests: ArnScript (JS engine) and ArnScriptJobs

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnItem.hpp>
#include <ArnInc/ArnError.hpp>
#include <ArnInc/ArnScript.hpp>
#include <ArnInc/ArnScriptJob.hpp>
#include <ArnInc/ArnScriptJobs.hpp>
#include <QtTest>
#include <QSignalSpy>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QFile>


//// Object added to the script engine
class UtScriptObj : public QObject
{
    Q_OBJECT
    Q_PROPERTY( int num READ num WRITE setNum)
public:
    int  num()  const  { return _num; }
    void  setNum( int n)  { _num = n; }
    Q_INVOKABLE QString  hello( const QString& name)  { return "hello " + name; }
private:
    int  _num = 3;
};


//// Job factory without extensions
class UtJobFactory : public ArnScriptJobFactory
{
public:
    virtual bool  installExtension( const QString& id, ARN_JSENGINE& engine,
                                    const ArnScriptJobControl* jobControl = arnNullptr)
    {
        Q_UNUSED(id)  Q_UNUSED(engine)  Q_UNUSED(jobControl)
        return false;
    }
};


class UtScript : public QObject
{
    Q_OBJECT

private slots:
    void  cleanup();
    void  testScriptItem();
    void  testScriptArnInterface();
    void  testScriptChanged();
    void  testScriptTemplate();
    void  testScriptTemplateNotItem();
    void  testScriptAddObject();
    void  testScriptError();
    void  testScriptFileMissing();
    void  testScriptJob();
    void  testScriptJobConfigText();
    void  testScriptJobPrioZero();
    void  testScriptJobWatchdog();
    void  testScriptItemProperties();
    void  testScriptArnInterfaceMore();
    void  testScriptMonitorAndDepend();
    void  testScriptJobControl();
    void  testScriptJobRestart();
    void  testScriptJobSleep();
    void  testScriptJobFile();
};


//// Job factory installing a test interface for the extension id "utIf"
class UtIfJobFactory : public ArnScriptJobFactory
{
public:
    virtual bool  installExtension( const QString& id, ARN_JSENGINE& engine,
                                    const ArnScriptJobControl* jobControl = arnNullptr)
    {
        Q_UNUSED(jobControl)
        if (id != "utIf")  return false;
        return setupInterface( id, new UtScriptObj, engine);
    }
};


void  UtScript::cleanup()
{
    ArnM::destroyLink("/ut/scr/");
}


//// ArnItem created in JS reads and writes Arn
void  UtScript::testScriptItem()
{
    ArnM::setValue("/ut/scr/item/in", 11);
    ArnScript  scr;
    QVERIFY( scr.evaluate(
        "var it = new ArnItem('/ut/scr/item/v');"
        "it.intNum = 5;"
        "var rd = new ArnItem('/ut/scr/item/in');"
        "var got = rd.intNum;"
        "var str = new ArnItem('/ut/scr/item/s');"
        "str.string = 'js text';"
        "var p = it.path;"
        , "UtScriptItem"));
    QCOMPARE( ArnM::valueInt("/ut/scr/item/v"), 5);
    QCOMPARE( ArnM::valueString("/ut/scr/item/s"), QString("js text"));
    QCOMPARE( scr.globalProperty("got").toInt(), 11);
    QCOMPARE( scr.globalProperty("p").toString(), QString("/ut/scr/item/v"));
    QCOMPARE( scr.idName(), QString("UtScriptItem"));
}


//// The arn object gives ArnM access
void  UtScript::testScriptArnInterface()
{
    ArnScript  scr;
    QVERIFY( scr.evaluate(
        "arn.setString('/ut/scr/arn/s', 'abc');"
        "arn.setIntNum('/ut/scr/arn/i', 42);"
        "var s = arn.string('/ut/scr/arn/s');"
        "var ex = arn.exist('/ut/scr/arn/i');"
        "var nex = arn.exist('/ut/scr/arn/none');"
        "var tw = arn.twinPath('/ut/scr/arn/i');"
        , "UtScriptArn"));
    QCOMPARE( ArnM::valueString("/ut/scr/arn/s"), QString("abc"));
    QCOMPARE( ArnM::valueInt("/ut/scr/arn/i"), 42);
    QCOMPARE( scr.globalProperty("s").toString(), QString("abc"));
    QCOMPARE( scr.globalProperty("ex").toBool(), true);
    QCOMPARE( scr.globalProperty("nex").toBool(), false);
    QCOMPARE( scr.globalProperty("tw").toString(), QString("/ut/scr/arn/i!"));
}


//// A JS function connected to changedVoid is called on change
void  UtScript::testScriptChanged()
{
    ArnScript  scr;
    QVERIFY( scr.evaluate(
        "var count = 0;"
        "var last = 0;"
        "var it = new ArnItem('/ut/scr/chg/v');"
        "it.changedVoid.connect( function() { count++; last = it.intNum; });"
        , "UtScriptChanged"));

    ArnItem  c("/ut/scr/chg/v");
    c.setIgnoreSameValue( false);
    c = 3;
    QTRY_COMPARE_WITH_TIMEOUT( scr.globalProperty("count").toInt(), 1, 2000);
    c = 4;
    QTRY_COMPARE_WITH_TIMEOUT( scr.globalProperty("count").toInt(), 2, 2000);
    QCOMPARE( scr.globalProperty("last").toInt(), 4);
}


//// Template item in JS gives its mode to new items
void  UtScript::testScriptTemplate()
{
    ArnScript  scr;
    QVERIFY( scr.evaluate(
        "var tpl = new ArnItem;"
        "tpl.templateMode = true;"
        "tpl.saveMode = true;"
        "var it = new ArnItem( tpl, '/ut/scr/tpl/v');"
        "var isSave = it.saveMode;"
        , "UtScriptTemplate"));
    QCOMPARE( scr.globalProperty("isSave").toBool(), true);
    ArnItem  chk("/ut/scr/tpl/v");
    QVERIFY( chk.isSaveMode());
}


//// L17: a template that is not an ArnItem logs an error, no fallback item is left as a child
void  UtScript::testScriptTemplateNotItem()
{
    for (int i = 0; i < 2; ++i) {  // Second time uses the same fallback
        UtErrCatch  err;
        ArnScript  scr;
        QVERIFY( scr.evaluate("var it = new ArnItem( 5, '/ut/scr/tplbad/v');", "UtScriptTemplateNotItem"));
        QVERIFY( err.count( ArnError::CreateError) >= 1);  // "Should be template"
        ArnItemJs*  it = qobject_cast<ArnItemJs*>( scr.globalProperty("it").toQObject());
        QVERIFY( it);
        QVERIFY( it->children().isEmpty());
    }
}


//// addObject makes a QObject available by id
void  UtScript::testScriptAddObject()
{
    ArnScript  scr;
    UtScriptObj*  obj = new UtScriptObj;  // No parent, addObject() reparents it to the script
    scr.addObject("myObj", obj);
    QCOMPARE( obj->parent(), &scr);
    QVERIFY( scr.evaluate(
        "var n = myObj.num;"
        "myObj.num = 8;"
        "var h = myObj.hello('arn');"
        , "UtScriptObj"));
    QCOMPARE( scr.globalProperty("n").toInt(), 3);
    QCOMPARE( obj->num(), 8);
    QCOMPARE( scr.globalProperty("h").toString(), QString("hello arn"));
}


//// Syntax and run errors give false, errorText and an error log; print() gives an Info log
void  UtScript::testScriptError()
{
    UtErrCatch  err;
    ArnScript  scr;
    QSignalSpy  spyErr( &scr, SIGNAL(errorText(QString)));

    QVERIFY( !scr.evaluate("var x = ;", "UtScriptSyntax"));
    QCOMPARE( spyErr.count(), 1);
    QVERIFY( err.contains("UtScriptSyntax"));

    QVERIFY( !scr.evaluate("noSuchFunction();", "UtScriptRun"));
    QCOMPARE( spyErr.count(), 2);
    QVERIFY( err.contains("UtScriptRun"));

    QVERIFY( scr.evaluate("print('hello from js');", "UtScriptPrint"));
    QVERIFY( err.contains("hello from js"));
    QVERIFY( err.count( ArnError::Info) >= 1);
}


//// N13: a missing script file is an error, not an empty script (a job keeps its script)
void  UtScript::testScriptFileMissing()
{
    const QString  missing = "/nonexistent/ut_missing.js";
    UtErrCatch  err;
    ArnScript  scr;
    QSignalSpy  spyErr( &scr, SIGNAL(errorText(QString)));
    QVERIFY( !scr.evaluateFile( missing));
    QCOMPARE( err.count( ArnError::NotFound), 1);
    QVERIFY( err.contains("ut_missing.js"));
    QCOMPARE( spyErr.count(), 1);

    ArnScriptJobControl  ctrl;
    ctrl.setName("Keep");
    ctrl.setScript("var a = 1;");
    QSignalSpy  spyChg( &ctrl, SIGNAL(scriptChanged(int)));
    QSignalSpy  spyCtrlErr( &ctrl, SIGNAL(errorText(QString)));
    ctrl.loadScriptFile( missing);
    QCOMPARE( ctrl.name(), QString("Keep"));
    QCOMPARE( ctrl.script(), QByteArray("var a = 1;"));
    QCOMPARE( spyChg.count(), 0);
    QCOMPARE( spyCtrlErr.count(), 1);
    QCOMPARE( err.count( ArnError::NotFound), 2);
}


//// A cooperative job runs jobInit, sees its config and can use Arn
void  UtScript::testScriptJob()
{
    UtJobFactory  factory;
    ArnScriptJobs  jobs;
    jobs.setFactory( &factory);
    ArnScriptJobControl*  ctrl = new ArnScriptJobControl( &jobs);
    ctrl->setName("UtJob");
    ctrl->setConfig("basePath", QString("/ut/scr/job/"));
    QCOMPARE( ctrl->config("basePath").toString(), QString("/ut/scr/job/"));
    ctrl->setScript(
        "function jobInit() {"
        "  arn.setString( config.basePath + 'name', job.name);"
        "  arn.setIntNum( config.basePath + 'v', 7);"
        "}");
    jobs.addJob( ctrl);
    jobs.start( ArnScriptJobs::Type::Cooperative);

    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt("/ut/scr/job/v"), 7, 3000);
    QCOMPARE( ArnM::valueString("/ut/scr/job/name"), QString("UtJob"));
}


//// L38: any config text reaches the job script unchanged (as string), also a dotted name
void  UtScript::testScriptJobConfigText()
{
    UtJobFactory  factory;
    ArnScriptJobs  jobs;
    jobs.setFactory( &factory);
    ArnScriptJobControl*  ctrl = new ArnScriptJobControl( &jobs);
    ctrl->setName("UtJobCfgText");
    ctrl->setConfig("q",   QString("say \"hi\""));
    ctrl->setConfig("bs",  QString("C:\\temp"));
    ctrl->setConfig("nl",  QString("a\nb"));
    ctrl->setConfig("a.b", QString("dot"));
    ctrl->setConfig("n",   5);
    ctrl->setScript(
        "function jobInit() {"
        "  arn.setString('/ut/scr/cfg/q',  config.q);"
        "  arn.setString('/ut/scr/cfg/bs', config.bs);"
        "  arn.setString('/ut/scr/cfg/nl', config.nl);"
        "  arn.setString('/ut/scr/cfg/ab', config.a_b);"
        "  arn.setString('/ut/scr/cfg/nType', typeof config.n);"
        "  arn.setString('/ut/scr/cfg/n', config.n);"
        "}");
    jobs.addJob( ctrl);
    jobs.start( ArnScriptJobs::Type::Cooperative);

    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString("/ut/scr/cfg/n"), QString("5"), 3000);
    QCOMPARE( ArnM::valueString("/ut/scr/cfg/q"),     QString("say \"hi\""));
    QCOMPARE( ArnM::valueString("/ut/scr/cfg/bs"),    QString("C:\\temp"));
    QCOMPARE( ArnM::valueString("/ut/scr/cfg/nl"),    QString("a\nb"));
    QCOMPARE( ArnM::valueString("/ut/scr/cfg/ab"),    QString("dot"));
    QCOMPARE( ArnM::valueString("/ut/scr/cfg/nType"), QString("string"));
}


//// L16: a job added with priority 0 runs, the scheduling doesn't divide by zero
void  UtScript::testScriptJobPrioZero()
{
    UtJobFactory  factory;
    ArnScriptJobs  jobs;
    jobs.setFactory( &factory);
    ArnScriptJobControl*  ctrl = new ArnScriptJobControl( &jobs);
    ctrl->setName("UtJobPrio0");
    ctrl->setScript(
        "var n = 0;"
        "function jobInit() {}"
        "function jobEnter() {"
        "  n++;"
        "  arn.setIntNum('/ut/scr/prio0/n', n);"
        "  job.yield();"
        "}"
        "function jobLeave() {}");
    jobs.addJob( ctrl, 0);
    jobs.start( ArnScriptJobs::Type::Cooperative);

    QTRY_VERIFY_WITH_TIMEOUT( ArnM::valueInt("/ut/scr/prio0/n") >= 3, 3000);  // Several job switches
}


//// An endless loop in a job is stopped by the watchdog
void  UtScript::testScriptJobWatchdog()
{
    UtJobFactory  factory;
    ArnScriptJobs  jobs;
    jobs.setFactory( &factory);
    ArnScriptJobControl*  ctrl = new ArnScriptJobControl( &jobs);
    QStringList  errTexts;
    connect( ctrl, &ArnScriptJobControl::errorText, this,
             [&errTexts]( const QString& txt) { errTexts += txt; });
    ctrl->setName("UtJobLoop");
    //// The endless loop is in a later jobEnter(), after some job switches. A loop in the
    //// script load, jobInit() or the first jobEnter() is tested in ArnFTest1 (M26)
    ctrl->setScript(
        "var n = 0;"
        "function jobInit() { job.watchDog = 300; }"
        "function jobEnter() {"
        "  n++;"
        "  arn.setIntNum('/ut/scr/wd/started', n);"
        "  if (n >= 3) { while (true) {} }"
        "  job.yield();"
        "}"
        "function jobLeave() {}");
    jobs.addJob( ctrl);

    QElapsedTimer  timer;
    timer.start();
    jobs.start( ArnScriptJobs::Type::Cooperative);
    QTRY_VERIFY_WITH_TIMEOUT( !errTexts.isEmpty(), 5000);
    QVERIFY2( timer.elapsed() < 4000, qPrintable( QString::number( timer.elapsed())));
    QCOMPARE( ArnM::valueInt("/ut/scr/wd/started"), 3);
    QVERIFY2( errTexts.join(" ").contains("timeout"), qPrintable( errTexts.join(" | ")));
}


//// ArnItem in JS: value, mode and variant properties, bit and add functions
void  UtScript::testScriptItemProperties()
{
    ArnScript  scr;
    QVERIFY( scr.evaluate(
        "var it = new ArnItem('/ut/scr/prop/v');"
        "it.ignoreSameValue = false;"
        "it.intNum = 12;  it.setBits(0x3, 0x1);  var bits = it.intNum;"
        "it.addIntNum(5);  var added = it.intNum;"
        "it.num = 1.5;  it.addNum(0.25);  var num = it.num;"
        "it.bytes = 'raw';  var bytes = it.bytes;"
        "it.variantType = 'int';  it.variant = '42';  var vt = it.variantType;"
        "it.variantType = 'NoSuchType';  var vt2 = it.variantType;"  // Unknown kept out
        "it.variant = 'notAnInt';"                                       // Not converted, kept
        "it.variantType = '';  var vt3 = it.variantType;"
        "var m = new ArnItem('/ut/scr/prop/m');"
        "m.biDirMode = true;  m.saveMode = true;  m.masterMode = true;  m.autoDestroyMode = true;"
        "m.atomicOpProvider = true;  m.delay = 30;  m.templateMode = true;"
        "var modes = [m.biDirMode, m.saveMode, m.masterMode, m.autoDestroyMode, m.atomicOpProvider,"
        "             m.delay, m.templateMode].join(',');"
        "var p = new ArnItem('/ut/scr/prop/p');  p.pipeMode = true;  var pipe = p.pipeMode;"
        "var u = new ArnItem();  u.useUuid = true;  u.path = '/ut/scr/prop/u';  var uu = u.useUuid;"
        "var moved = new ArnItem('/ut/scr/prop/a');  moved.path = '/ut/scr/prop/b';  moved.intNum = 7;"
        , "UtScriptProps"));
    QCOMPARE( scr.globalProperty("bits").toInt(), 13);
    QCOMPARE( scr.globalProperty("added").toInt(), 18);
    QCOMPARE( scr.globalProperty("num").toNumber(), 1.75);
    QCOMPARE( scr.globalProperty("bytes").toString(), QString("raw"));
    QCOMPARE( scr.globalProperty("vt").toString(), QString("int"));
    QCOMPARE( scr.globalProperty("vt2").toString(), QString("int"));
    QCOMPARE( scr.globalProperty("vt3").toString(), QString());
    QCOMPARE( ArnM::valueVariant("/ut/scr/prop/v").toInt(), 42);
    QCOMPARE( scr.globalProperty("modes").toString(), QString("true,true,true,true,true,30,true"));
    QVERIFY( scr.globalProperty("pipe").toBool());
    QVERIFY( ArnM::exist("/ut/scr/prop/m!"));
    QVERIFY( ArnM::isAtomicOpProvider("/ut/scr/prop/m"));
    QVERIFY( scr.globalProperty("uu").toBool());
    bool  hasUuid = false;
    foreach (const QString& s, ArnM::items("/ut/scr/prop/"))
        hasUuid |= s.startsWith("u{");
    QVERIFY( hasUuid);
    QCOMPARE( ArnM::valueInt("/ut/scr/prop/b"), 7);
}


//// More of the arn object: items, type checks, typed setters and path helpers
void  UtScript::testScriptArnInterfaceMore()
{
    ArnM::setValue("/ut/scr/arn2/f/leaf", 1);
    ArnScript  scr;
    QVERIFY( scr.evaluate(
        "arn.setBytes('/ut/scr/arn2/b', 'bin');"
        "arn.setNum('/ut/scr/arn2/n', 2.5);"
        "arn.setValue('/ut/scr/arn2/v', 'val');"
        "arn.setVariant('/ut/scr/arn2/vi', '9', 'int');"
        "var r = [arn.bytes('/ut/scr/arn2/b'), arn.num('/ut/scr/arn2/n'), arn.value('/ut/scr/arn2/v'),"
        "         arn.variant('/ut/scr/arn2/vi'), arn.intNum('/ut/scr/arn2/vi'),"
        "         arn.items('/ut/scr/arn2/f/').join('|'),"
        "         arn.isFolder('/ut/scr/arn2/f/'), arn.isLeaf('/ut/scr/arn2/f/leaf'),"
        "         arn.isFolderPath('/a/'), arn.isProviderPath('/a!'), arn.itemName('/a/b'),"
        "         arn.changeBasePath('/a/', '/b/', '/a/x'), arn.childPath('/a/', '/a/b/c'),"
        "         arn.makePath('/a/', 'b'), arn.providerPath('/a', true), arn.info.length > 0].join(',');"
        , "UtScriptArn2"));
    QCOMPARE( scr.globalProperty("r").toString(),
              QString("bin,2.5,val,9,9,leaf,true,true,true,true,b,/b/x,/a/b/,/a/b,/a!,true"));
    QCOMPARE( ArnM::valueVariant("/ut/scr/arn2/vi").type(), QVariant::Int);
}


//// ArnMonitor, ArnDependOffer and ArnDepend made from a script
void  UtScript::testScriptMonitorAndDepend()
{
    ArnM::setValue("/ut/scr/jsmon/a", 1);
    ArnScript  scr;
    QVERIFY( scr.evaluate(
        "var found = 0;  var completed = false;"
        "var mon = new ArnMonitor();"
        "mon.arnChildFound.connect(function(p) { found++ });"
        "mon.monitorPath = '/ut/scr/jsmon/';"
        "var mp = mon.monitorPath;  var cid = mon.clientId;"
        "var off = new ArnDependOffer();"
        "off.advertise('UtScrSvc');"  // Documented order: advertise, then the state
        "off.stateName = 'Up';  off.stateId = 1;"
        "var sn = off.stateName;  var sid = off.stateId;"
        "var dep = new ArnDepend();"
        "dep.completed.connect(function() { completed = true });"
        "dep.setMonitorName('utScrDep');"
        "dep.add('UtScrSvc', 1);"
        "dep.add('UtScrSvc', 'Up');"
        "dep.startMonitor();"
        "function restart() { mon.reStart() }"
        , "UtScriptMon"));
    QCOMPARE( scr.globalProperty("mp").toString(), QString("/ut/scr/jsmon/"));
    QCOMPARE( scr.globalProperty("cid").toString(), QString());
    QCOMPARE( scr.globalProperty("sn").toString(), QString("Up"));
    QCOMPARE( scr.globalProperty("sid").toInt(), 1);
    QTRY_COMPARE_WITH_TIMEOUT( scr.globalProperty("found").toInt(), 1, 2000);
    QTRY_VERIFY_WITH_TIMEOUT( scr.globalProperty("completed").toBool(), 3000);
    QVERIFY( scr.evaluate("restart();", "UtScriptMon"));
    QTRY_COMPARE_WITH_TIMEOUT( scr.globalProperty("found").toInt(), 2, 2000);
}


//// Job control: extension interfaces from the factory, config from an object, script file
void  UtScript::testScriptJobControl()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    QString  fileName = tmp.path() + "/UtJobFile.js";
    QFile  f( fileName);
    QVERIFY( f.open( QIODevice::WriteOnly));
    f.write("function jobInit() {"
            "  arn.setString(config.basePath + 'hello', utIf.hello(config.who));"
            "  arn.setIntNum(config.basePath + 'num', utIf.num);"
            "}");
    f.close();

    QObject  cfg;
    cfg.setProperty("basePath", QString("/ut/scr/jc/"));
    cfg.setProperty("who", QString("job"));

    UtIfJobFactory  factory;
    ArnScriptJobs  jobs;
    jobs.setFactory( &factory);
    ArnScriptJobControl*  ctrl = new ArnScriptJobControl( &jobs);
    ctrl->setThreaded( false);
    ctrl->addInterface("utIf");
    ctrl->addInterfaceList( QStringList() << "utIf" << "noSuchIf");  // Duplicate removed, unknown ignored
    ctrl->addConfig( &cfg);
    QCOMPARE( ctrl->config("who").toString(), QString("job"));
    QVERIFY( !ctrl->setConfig( arnNullptr, 1));
    QVERIFY( !ctrl->config( arnNullptr).isValid());
    ctrl->loadScriptFile( fileName);
    QCOMPARE( ctrl->name(), QString("UtJobFile"));
    QVERIFY( ctrl->id() > 0);
    jobs.addJob( ctrl);
    jobs.start( ArnScriptJobs::Type::Cooperative);

    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString("/ut/scr/jc/hello"), QString("hello job"), 3000);
    QCOMPARE( ArnM::valueInt("/ut/scr/jc/num"), 3);
}


//// A changed script of a running cooperative job restarts the job with the new script
void  UtScript::testScriptJobRestart()
{
    UtJobFactory  factory;
    ArnScriptJobs  jobs;
    jobs.setFactory( &factory);
    ArnScriptJobControl*  ctrl = new ArnScriptJobControl( &jobs);
    ctrl->setName("UtJobRestart");
    ctrl->setScript(
        "var n = 0;"
        "function jobInit() {}"
        "function jobEnter() { n++;  arn.setIntNum('/ut/scr/rs/old', n);  job.yield() }"
        "function jobLeave() {}");
    jobs.addJob( ctrl);
    jobs.start( ArnScriptJobs::Type::Cooperative);
    QTRY_VERIFY_WITH_TIMEOUT( ArnM::valueInt("/ut/scr/rs/old") >= 3, 3000);

    ctrl->setScript(
        "function jobInit() { arn.setIntNum('/ut/scr/rs/new', 1) }"
        "function jobEnter() { job.yield() }"
        "function jobLeave() {}");
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt("/ut/scr/rs/new"), 1, 3000);
    int  oldN = ArnM::valueInt("/ut/scr/rs/old");
    QTest::qWait( 100);
    QCOMPARE( ArnM::valueInt("/ut/scr/rs/old"), oldN);  // The old script doesn't run any more
}


//// job.sleepState stops a job from being entered, job properties are readable
void  UtScript::testScriptJobSleep()
{
    UtJobFactory  factory;
    ArnScriptJobs  jobs;
    jobs.setFactory( &factory);
    ArnScriptJobControl*  ctrl = new ArnScriptJobControl( &jobs);
    ctrl->setName("UtJobSleep");
    ctrl->setScript(
        "var n = 0;"
        "function jobInit() {"
        "  job.poll = 1000;"
        "  arn.setString('/ut/scr/sl/info', job.name + ':' + job.poll + ':' + job.running + ':' + job.sleepState);"
        "}"
        "function jobEnter() {"
        "  n++;  arn.setIntNum('/ut/scr/sl/n', n);"
        "  if (n >= 2)  job.sleepState = true;"
        "  else  job.yield();"
        "}"
        "function jobLeave() {}");
    jobs.addJob( ctrl);
    jobs.start( ArnScriptJobs::Type::Cooperative);
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt("/ut/scr/sl/n"), 2, 3000);
    QTest::qWait( 200);
    QCOMPARE( ArnM::valueInt("/ut/scr/sl/n"), 2);  // Sleeping, not entered again
    QCOMPARE( ArnM::valueString("/ut/scr/sl/info"), QString("UtJobSleep:1000:false:false"));
}


//// ArnScriptJob directly: evaluate a script file, setup, enter and leave, quit request
void  UtScript::testScriptJobFile()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    QString  fileName = tmp.path() + "/UtJobDirect.js";
    QFile  f( fileName);
    QVERIFY( f.open( QIODevice::WriteOnly));
    f.write("var e = 0;"
            "function jobInit() { arn.setIntNum('/ut/scr/jf/init', 1) }"
            "function jobEnter() { e++;  arn.setIntNum('/ut/scr/jf/enter', e) }"
            "function jobLeave() { arn.setIntNum('/ut/scr/jf/leave', e) }");
    f.close();

    QObject  owner;  // A job has a parent (as in ArnScriptJobs), else JS takes ownership of "job"
    ArnScriptJob&  job = *new ArnScriptJob( 77, &owner);
    QCOMPARE( job.id(), 77);
    QVERIFY( job.evaluateScriptFile( fileName));
    QVERIFY( job.setupScript());
    QCOMPARE( ArnM::valueInt("/ut/scr/jf/init"), 1);
    QVERIFY( job.isRunable());
    job.enterScript();
    QVERIFY( job.isRunning());
    job.leaveScript();
    QVERIFY( !job.isRunning());
    QCOMPARE( ArnM::valueInt("/ut/scr/jf/enter"), 1);
    QCOMPARE( ArnM::valueInt("/ut/scr/jf/leave"), 1);

    QSignalSpy  spyQuit( &job, SIGNAL(quitRequest(int)));
    job.quit();
    job.quit();  // Already in progress, ignored
    QTRY_COMPARE_WITH_TIMEOUT( spyQuit.count(), 1, 2000);
    QCOMPARE( spyQuit.at(0).at(0).toInt(), 77);
}


QObject*  newUtScript()  { return new UtScript; }

#include "UtScript.moc"
