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


QObject*  newUtScript()  { return new UtScript; }

#include "UtScript.moc"
