// ArnLib unit tests: QML types (ArnItem, Arn, XStringMap, ArnMonitor, ArnSapi, MFileIO, MQtObject,
// arn: url loading) in a QQmlEngine

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnItem.hpp>
#include <ArnInc/ArnQml.hpp>
#include <ArnInc/ArnQmlMSystem.hpp>
#include <ArnInc/ArnQmlMQt.hpp>
#include <QtTest>
#include <QQmlEngine>
#include <QQmlComponent>
#include <QQmlListReference>
#include <QTimer>
#include <QTemporaryDir>
#include <QFile>
#include <QScopedPointer>


class UtQml : public QObject
{
    Q_OBJECT

    QQmlEngine*  _engine = nullptr;

    //// Create a QML object from source, nullptr (with failure text) at error
    QObject*  create( const QByteArray& qml, QString& errText)
    {
        QQmlComponent  comp( _engine);
        comp.setData( qml, QUrl("qrc:/ut.qml"));
        QObject*  obj = comp.create();
        if (!obj)  errText = comp.errorString();
        return obj;
    }

    static QVariant  call( QObject* obj, const char* func, const QVariant& arg = QVariant())
    {
        QVariant  ret;
        if (arg.isValid())
            QMetaObject::invokeMethod( obj, func, Q_RETURN_ARG( QVariant, ret), Q_ARG( QVariant, arg));
        else
            QMetaObject::invokeMethod( obj, func, Q_RETURN_ARG( QVariant, ret));
        return ret;
    }

private slots:
    void  initTestCase();
    void  cleanupTestCase();
    void  cleanup();
    void  testQmlItem();
    void  testQmlItemVariant();
    void  testQmlArnSingleton();
    void  testQmlXStringMap();
    void  testQmlMonitor();
    void  testQmlMonitorRootPath();
    void  testQmlFileIO();
    void  testQmlFileIOWriteFail();
    void  testQmlItemProperties();
    void  testQmlItemModes();
    void  testQmlItemVariantType();
    void  testQmlItemDelay();
    void  testQmlXStringMapMethods();
    void  testQmlMQtObject();
    void  testQmlSapi();
    void  testQmlArnUrlComponent();
    void  testQmlArnUrlLateValue();
    void  testQmlMonitorClientId();
};


void  UtQml::initTestCase()
{
    _engine = new QQmlEngine;
    ArnQml::setup( _engine, ArnQml::UseFlags::All);
}


void  UtQml::cleanupTestCase()
{
    delete _engine;
    _engine = nullptr;
}


void  UtQml::cleanup()
{
    ArnQml::setArnRootPath("/");  // In case a test failed before restoring it
    ArnM::destroyLink("/ut/qml/");
}


//// ArnItem in QML: reads, writes and gets valueChanged
void  UtQml::testQmlItem()
{
    ArnM::setValue("/ut/qml/item/v", 5);
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  id: root\n"
        "  property int count: 0\n"
        "  property QtObject it: ArnItem { path: '/ut/qml/item/v'; onValueChanged: root.count++ }\n"
        "  function value() { return it.intNum }\n"
        "  function setValue(v) { it.intNum = v }\n"
        "  function itemPath() { return it.path }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));

    QCOMPARE( call( root.data(), "value").toInt(), 5);  // Present value at open
    QCOMPARE( call( root.data(), "itemPath").toString(), QString("/ut/qml/item/v"));
    int  count0 = root->property("count").toInt();

    ArnM::setValue("/ut/qml/item/v", 6);
    QTRY_VERIFY_WITH_TIMEOUT( root->property("count").toInt() > count0, 2000);
    QCOMPARE( call( root.data(), "value").toInt(), 6);

    call( root.data(), "setValue", 9);
    QCOMPARE( ArnM::valueInt("/ut/qml/item/v"), 9);
}


//// M16: variant write without variantType stores the value as is
void  UtQml::testQmlItemVariant()
{
    //// Deterministic: construct in memory filled with garbage (like ASAN malloc fill)
    alignas( ArnItemQml) char  buf[ sizeof( ArnItemQml)];
    memset( buf, 0xbe, sizeof( buf));
    ArnItemQml*  it = new (buf) ArnItemQml;
    QVERIFY( it->open("/ut/qml/var/v"));
    it->setVariant( QVariant( QString("abc")));
    QCOMPARE( ArnM::valueString("/ut/qml/var/v"), QString("abc"));
    QVERIFY( it->variantType().isEmpty());
    it->~ArnItemQml();

    //// From QML
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  property QtObject it: ArnItem { path: '/ut/qml/var/q' }\n"
        "  function setVar(v) { it.variant = v }\n"
        "  function varType() { return it.variantType }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    call( root.data(), "setVar", QString("xyz"));
    QCOMPARE( ArnM::valueString("/ut/qml/var/q"), QString("xyz"));
    QCOMPARE( call( root.data(), "varType").toString(), QString());
}


//// Arn singleton and the arn context property
void  UtQml::testQmlArnSingleton()
{
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  function run() {\n"
        "    Arn.setString('/ut/qml/arn/s', 'qml text')\n"
        "    arn.setIntNum('/ut/qml/arn/i', 77)\n"
        "    return Arn.string('/ut/qml/arn/s') + ':' + Arn.exist('/ut/qml/arn/i') + ':' + arn.intNum('/ut/qml/arn/i')\n"
        "  }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    QCOMPARE( call( root.data(), "run").toString(), QString("qml text:true:77"));
    QCOMPARE( ArnM::valueString("/ut/qml/arn/s"), QString("qml text"));
}


//// XStringMap in QML
void  UtQml::testQmlXStringMap()
{
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  property QtObject xsm: XStringMap { xstring: 'a=1 b=2' }\n"
        "  function run() {\n"
        "    xsm.add('c', '3')\n"
        "    return xsm.size + ':' + xsm.value('b') + ':' + xsm.key(2) + ':' + xsm.xstring\n"
        "  }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    QCOMPARE( call( root.data(), "run").toString(), QString("3:2:c:a=1 b=2 c=3"));
}


//// ArnMonitor in QML finds present children
void  UtQml::testQmlMonitor()
{
    ArnM::setValue("/ut/qml/mon/a", 1);
    ArnM::setValue("/ut/qml/mon/b", 2);
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  id: root\n"
        "  property var found: []\n"
        "  property QtObject mon: ArnMonitor {\n"
        "    monitorPath: '/ut/qml/mon/'\n"
        "    onArnChildFound: function(path) { var f = root.found; f.push(path); root.found = f }\n"
        "  }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    QTRY_COMPARE_WITH_TIMEOUT( root->property("found").toList().size(), 2, 2000);
    QStringList  found = root->property("found").toStringList();
    found.sort();
    QCOMPARE( found, QStringList() << "/ut/qml/mon/a" << "/ut/qml/mon/b");
}


//// L24: QML monitor with a root path, deleted/mode paths converted and a re-created child found again
void  UtQml::testQmlMonitorRootPath()
{
    ArnQml::setArnRootPath("/ut/qml/root/");
    ArnM::setValue("/ut/qml/root/m/a", 1);
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  id: root\n"
        "  property var found: []\n"
        "  property var deleted: []\n"
        "  property var modeChg: []\n"
        "  property QtObject mon: ArnMonitor {\n"
        "    monitorPath: '/m/'\n"
        "    onArnChildFound: function(path) { var f = root.found; f.push(path); root.found = f }\n"
        "    onArnChildDeleted: function(path) { var f = root.deleted; f.push(path); root.deleted = f }\n"
        "    onArnChildModeChanged: function(path, mode) { var f = root.modeChg; f.push(path); root.modeChg = f }\n"
        "  }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    QTRY_COMPARE_WITH_TIMEOUT( root->property("found").toStringList(), QStringList() << "/m/a", 2000);

    ArnM::destroyLink("/ut/qml/root/m/a");
    QTRY_VERIFY_WITH_TIMEOUT( !root->property("deleted").toList().isEmpty(), 2000);
    QCOMPARE( root->property("deleted").toStringList(), QStringList() << "/m/a");

    ArnM::setValue("/ut/qml/root/m/a", 2);  // Re-created, found again
    QTRY_COMPARE_WITH_TIMEOUT( root->property("found").toList().size(), 2, 2000);
    QCOMPARE( root->property("found").toStringList().value(1), QString("/m/a"));

    ArnItem  a("/ut/qml/root/m/a");
    a.setSaveMode();
    QTRY_VERIFY_WITH_TIMEOUT( root->property("modeChg").toStringList().contains("/m/a"), 2000);

    root.reset();
    ArnQml::setArnRootPath("/");
}


//// MFileIO (MSystem) writes and reads a file, the path can be a plain path or a file url
void  UtQml::testQmlFileIO()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    QString  fileName = tmp.path() + "/qml.txt";
    QString  fileUrl  = QUrl::fromLocalFile( fileName).toString();
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import MSystem 1.0\n"
        "QtObject {\n"
        "  property QtObject fio: MFileIO {}\n"
        "  function writeText(path, text) { fio.path = path; return fio.write(text) }\n"
        "  function readText(path) { fio.path = path; return fio.read() }\n"
        "  function writeBin(path) { fio.path = path; return fio.writeBytes(fio.readBytes()) }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));

    QVariant  ret;
    QMetaObject::invokeMethod( root.data(), "writeText", Q_RETURN_ARG( QVariant, ret),
                               Q_ARG( QVariant, fileName), Q_ARG( QVariant, QString("line1\nline2")));
    QVERIFY( ret.toBool());
    QCOMPARE( call( root.data(), "readText", fileUrl).toString(), QString("line1\nline2"));
    QCOMPARE( call( root.data(), "readText", fileName).toString(), QString("line1\nline2"));

    QMetaObject::invokeMethod( root.data(), "writeText", Q_RETURN_ARG( QVariant, ret),
                               Q_ARG( QVariant, fileUrl), Q_ARG( QVariant, QString("by url")));
    QVERIFY( ret.toBool());
    QFile  f( fileName);
    QVERIFY( f.open( QIODevice::ReadOnly));
    QCOMPARE( f.readAll(), QByteArray("by url"));
    f.close();

    //// readBytes() and writeBytes() with a url
    QVERIFY( call( root.data(), "writeBin", fileUrl).toBool());
    QVERIFY( f.open( QIODevice::ReadOnly));
    QCOMPARE( f.readAll(), QByteArray("by url"));
}


//// N9: a failed write (here a full device) is reported, not success
void  UtQml::testQmlFileIOWriteFail()
{
    if (!QFile::exists("/dev/full"))
        QSKIP("No /dev/full on this system");

    Arn::QmlMFileIO  fio;
    fio.setPath("/dev/full");
    QVERIFY( !fio.write("abc"));
    QVERIFY( !fio.writeBytes("abc"));
}


//// ArnItem QML value properties, type, setBits, addIntNum, addNum and the mode functions
void  UtQml::testQmlItemProperties()
{
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  property QtObject it: ArnItem { path: '/ut/qml/prop/v' }\n"
        "  function run() {\n"
        "    var r = []\n"
        "    it.string = 'text';  r.push(it.string + ':' + (it.type === Arn.DataType_String))\n"
        "    it.bytes = 'raw';    r.push(it.bytes)\n"
        "    it.num = 2.5;        r.push(it.num + ':' + (it.type === Arn.DataType_Real))\n"
        "    it.intNum = 12;      r.push(it.intNum)\n"
        "    it.setBits(0x3, 0x1);  r.push(it.intNum)\n"
        "    it.addIntNum(5);     r.push(it.intNum)\n"
        "    it.addNum(0.5);      r.push(it.num)\n"
        "    it.addMode(Arn.ObjectMode_Save);  r.push((it.getMode() & Arn.ObjectMode_Save) != 0)\n"
        "    return r.join(',')\n"
        "  }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    QCOMPARE( call( root.data(), "run").toString(), QString("text:true,raw,2.5:true,12,13,18,18.5,true"));
}


//// ArnItem QML mode properties set the modes on the object
void  UtQml::testQmlItemModes()
{
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  property QtObject bidir: ArnItem { path: '/ut/qml/mode/bidir'; biDirMode: true }\n"
        "  property QtObject pipe: ArnItem { path: '/ut/qml/mode/pipe'; pipeMode: true }\n"
        "  property QtObject save: ArnItem { path: '/ut/qml/mode/save'; saveMode: true }\n"
        "  property QtObject master: ArnItem { path: '/ut/qml/mode/master'; masterMode: true }\n"
        "  property QtObject autoDel: ArnItem { path: '/ut/qml/mode/auto'; autoDestroyMode: true }\n"
        "  property QtObject atomic: ArnItem { path: '/ut/qml/mode/atomic'; atomicOpProvider: true }\n"
        "  property QtObject same: ArnItem { path: '/ut/qml/mode/same'; ignoreSameValue: false }\n"
        "  property QtObject uuid: ArnItem { path: '/ut/qml/mode/u'; useUuid: true }\n"
        "  function run() {\n"
        "    return [bidir.biDirMode, pipe.pipeMode, save.saveMode, master.masterMode,\n"
        "            autoDel.autoDestroyMode, atomic.atomicOpProvider, same.ignoreSameValue,\n"
        "            uuid.useUuid].join(',')\n"
        "  }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    QCOMPARE( call( root.data(), "run").toString(), QString("true,true,true,true,true,true,false,true"));
    QVERIFY( ArnM::exist("/ut/qml/mode/bidir!"));  // BiDir gives a twin
    QVERIFY( ArnM::exist("/ut/qml/mode/pipe!"));
    QVERIFY( ArnM::isAtomicOpProvider("/ut/qml/mode/atomic"));
    QStringList  uuidItems = ArnM::items("/ut/qml/mode/");
    bool  hasUuid = false;
    foreach (const QString& s, uuidItems)
        hasUuid |= s.startsWith("u{") && s.endsWith("}");  // Path + uuid
    QVERIFY2( hasUuid, qPrintable( uuidItems.join(" ")));
}


//// ArnItem QML variantType converts a written variant, an unknown type is refused
void  UtQml::testQmlItemVariantType()
{
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  property QtObject it: ArnItem { path: '/ut/qml/vt/v'; variantType: 'int' }\n"
        "  function setVar(v) { it.variant = v }\n"
        "  function setType(t) { it.variantType = t }\n"
        "  function varType() { return it.variantType }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    QCOMPARE( call( root.data(), "varType").toString(), QString("int"));
    call( root.data(), "setVar", QString("42"));
    QCOMPARE( ArnM::valueVariant("/ut/qml/vt/v").toInt(), 42);
    QCOMPARE( ArnItem("/ut/qml/vt/v").type().e, Arn::DataType::Variant);

    UtMsgCatch  msg;
    call( root.data(), "setType", QString("NoSuchType"));  // Refused, keeps "int"
    QCOMPARE( call( root.data(), "varType").toString(), QString("int"));
    call( root.data(), "setVar", QString("notAnInt"));  // Can't convert, value kept
    QCOMPARE( ArnM::valueVariant("/ut/qml/vt/v").toInt(), 42);

    call( root.data(), "setType", QString());
    QCOMPARE( call( root.data(), "varType").toString(), QString());
}


//// ArnItem QML delay: several updates within the delay give one valueChanged
void  UtQml::testQmlItemDelay()
{
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  id: root\n"
        "  property int count: 0\n"
        "  property QtObject it: ArnItem { path: '/ut/qml/delay/v'; delay: 100; onValueChanged: root.count++ }\n"
        "  function delayVal() { return it.delay }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    QCOMPARE( call( root.data(), "delayVal").toInt(), 100);
    ArnItem  w("/ut/qml/delay/v");
    w.setIgnoreSameValue( false);
    int  count0 = root->property("count").toInt();
    w = 1;  w = 2;  w = 3;
    QTRY_COMPARE_WITH_TIMEOUT( root->property("count").toInt(), count0 + 1, 2000);
    QTest::qWait( 200);
    QCOMPARE( root->property("count").toInt(), count0 + 1);
}


//// XStringMap QML methods
void  UtQml::testQmlXStringMapMethods()
{
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  property QtObject xsm: XStringMap { xstring: 'a=1 b=2 c=3' }\n"
        "  property QtObject other: XStringMap { xstring: 'd=4' }\n"
        "  function run() {\n"
        "    var r = []\n"
        "    r.push(xsm.indexOf('b'), xsm.indexOfValue('3'), xsm.key('2'), xsm.value(0))\n"
        "    xsm.set(0, 'x').set('b', 'y')\n"
        "    r.push(xsm.xstring)\n"
        "    xsm.add(other)\n"
        "    r.push(xsm.keys().join('|'), xsm.values().join('|'))\n"
        "    xsm.add('a', 'z')\n"
        "    var m = xsm.toMap();  r.push(m['d'], m['a'])\n"  // Repeated key gives the first value
        "    xsm.remove(0).remove('b').removeValue('3')\n"
        "    r.push(xsm.xstring)\n"
        "    xsm.add('', 'e')\n"
        "    xsm.setEmptyKeysToValue()\n"
        "    r.push(xsm.key(2))\n"
        "    xsm.clear()\n"
        "    r.push(xsm.size)\n"
        "    return r.join(',')\n"
        "  }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    QCOMPARE( call( root.data(), "run").toString(),
              QString("1,2,b,1,a=x b=y c=3,a|b|c|d,x|y|3|4,4,x,d=4 a=z,e,0"));
}


//// MQtObject: children in the default data property, parent property and completed()
void  UtQml::testQmlMQtObject()
{
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import MQtQml 1.0\n"
        "MQtObject {\n"
        "  id: root\n"
        "  property bool isCompleted: false\n"
        "  onCompleted: isCompleted = true\n"
        "  MQtObject { objectName: 'c1' }\n"
        "  MQtObject { id: c2; objectName: 'c2' }\n"
        "  function c2Parent() { return c2.parent === root }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    QVERIFY( root->property("isCompleted").toBool());
    QVERIFY( call( root.data(), "c2Parent").toBool());

    QQmlListReference  data( root.data(), "data");
    QVERIFY( data.isValid());
    QCOMPARE( data.count(), 2);
    QCOMPARE( data.at( 0)->objectName(), QString("c1"));
    QVERIFY( !data.at( 5));  // Out of range gives null

    Arn::QmlMQtObject*  c1 = qobject_cast<Arn::QmlMQtObject*>( data.at( 0));
    QVERIFY( c1);
    QCOMPARE( c1->parentItem(), qobject_cast<Arn::QmlMQtObject*>( root.data()));
    QSignalSpy  spyParent( c1, SIGNAL(parentChanged(QmlMQtObject*)));
    c1->setParentItem( arnNullptr);
    QCOMPARE( spyParent.count(), 1);
    QCOMPARE( data.count(), 1);

    QObject*  extra = new QObject;
    data.append( extra);
    QCOMPARE( data.count(), 2);
    data.append( arnNullptr);  // Ignored
    QCOMPARE( data.count(), 2);
    data.clear();
    QCOMPARE( data.count(), 0);
    delete extra;
    delete c1;
}


//// ArnSapi in QML: a requester calls a provider and gets the reply (parent is the receiver)
void  UtQml::testQmlSapi()
{
    QString  err;
    QScopedPointer<QObject>  pv( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "import MQtQml 1.0\n"
        "MQtObject {\n"
        "  property string got: ''\n"
        "  signal rq_reply(string msg)\n"
        "  function pv_hello(name) { got = name; rq_reply('hi ' + name) }\n"
        "  ArnSapi { objectName: 'sapi'; pipePath: '/ut/qml/sapi/p'; mode: ArnSapi.Provider }\n"
        "}\n", err));
    QVERIFY2( pv, qPrintable( err));
    QScopedPointer<QObject>  rq( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "import MQtQml 1.0\n"
        "MQtObject {\n"
        "  property string reply: ''\n"
        "  signal pv_hello(string name)\n"
        "  function rq_reply(msg) { reply = msg }\n"
        "  function send(n) { pv_hello(n) }\n"
        "  ArnSapi { objectName: 'sapi'; pipePath: '/ut/qml/sapi/p' }\n"
        "}\n", err));
    QVERIFY2( rq, qPrintable( err));
    QObject*  pvSapi = pv->findChild<QObject*>("sapi");
    QVERIFY( pvSapi);
    QCOMPARE( pvSapi->property("pipePath").toString(), QString("/ut/qml/sapi/p"));
    QVERIFY( pvSapi->property("receiver").value<QObject*>() == pv.data());

    call( rq.data(), "send", QString("Bob"));
    QTRY_COMPARE_WITH_TIMEOUT( pv->property("got").toString(), QString("Bob"), 2000);
    QTRY_COMPARE_WITH_TIMEOUT( rq->property("reply").toString(), QString("hi Bob"), 2000);
}


//// A component is loaded from an arn: url (Arn value), its directory qmldir is answered empty.
/// Note: the empty qmldir means a type next to it (e.g. Comp.qml) is not found by name.
void  UtQml::testQmlArnUrlComponent()
{
    ArnM::setValue("/ut/qml/net/Comp.qml", QString("import QtQml 2.0\nQtObject { property int v: 42 }\n"));
    ArnM::setValue("/ut/qml/net/Main.qml",
                   QString("import QtQuick 1.1\nQtObject { property int w: 43 }\n"));  // Old import is rewritten
    QQmlComponent  comp( _engine, QUrl("arn:/ut/qml/net/Main.qml"));
    QTRY_VERIFY_WITH_TIMEOUT( !comp.isLoading(), 3000);
    QVERIFY2( comp.isReady(), qPrintable( comp.errorString()));
    QScopedPointer<QObject>  obj( comp.create());
    QVERIFY2( obj, qPrintable( comp.errorString()));
    QCOMPARE( obj->property("w").toInt(), 43);

    QQmlComponent  comp2( _engine, QUrl("arn:/ut/qml/net/Comp.qml"));
    QTRY_VERIFY_WITH_TIMEOUT( !comp2.isLoading(), 3000);
    QVERIFY2( comp2.isReady(), qPrintable( comp2.errorString()));
    QScopedPointer<QObject>  obj2( comp2.create());
    QVERIFY( obj2);
    QCOMPARE( obj2->property("v").toInt(), 42);
}


//// An arn: url to a value that doesn't exist yet waits for it
void  UtQml::testQmlArnUrlLateValue()
{
    QTimer::singleShot( 200, []() {
        ArnM::setValue("/ut/qml/late/Late.qml", QString("import QtQml 2.0\nQtObject { property string s: 'late' }\n"));
    });
    QQmlComponent  comp( _engine, QUrl("arn:/ut/qml/late/Late.qml"));
    QVERIFY( comp.isLoading());
    QTRY_VERIFY_WITH_TIMEOUT( !comp.isLoading(), 3000);
    QVERIFY2( comp.isReady(), qPrintable( comp.errorString()));
    QScopedPointer<QObject>  obj( comp.create());
    QVERIFY( obj);
    QCOMPARE( obj->property("s").toString(), QString("late"));
}


//// ArnMonitor QML clientId: an unknown client id gives a local monitor
void  UtQml::testQmlMonitorClientId()
{
    ArnM::setValue("/ut/qml/monc/a", 1);
    QString  err;
    QScopedPointer<QObject>  root( create(
        "import QtQml 2.0\n"
        "import ArnLib 1.0\n"
        "QtObject {\n"
        "  id: root\n"
        "  property int found: 0\n"
        "  property QtObject mon: ArnMonitor {\n"
        "    clientId: 'noSuchClient'\n"
        "    monitorPath: '/ut/qml/monc/'\n"
        "    onArnChildFound: root.found++\n"
        "  }\n"
        "  function cid() { return mon.clientId }\n"
        "  function restart() { mon.reStart() }\n"
        "}\n", err));
    QVERIFY2( root, qPrintable( err));
    QCOMPARE( call( root.data(), "cid").toString(), QString("noSuchClient"));
    QTRY_COMPARE_WITH_TIMEOUT( root->property("found").toInt(), 1, 2000);
    call( root.data(), "restart");
    QTRY_COMPARE_WITH_TIMEOUT( root->property("found").toInt(), 2, 2000);
}


QObject*  newUtQml()  { return new UtQml; }

#include "UtQml.moc"
