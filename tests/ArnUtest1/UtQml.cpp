// ArnLib unit tests: QML types (ArnItem, Arn, XStringMap, ArnMonitor, MFileIO) in a QQmlEngine

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnItem.hpp>
#include <ArnInc/ArnQml.hpp>
#include <ArnInc/ArnQmlMSystem.hpp>
#include <QtTest>
#include <QQmlEngine>
#include <QQmlComponent>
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
    void  testQmlXStringMapMethods();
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


QObject*  newUtQml()  { return new UtQml; }

#include "UtQml.moc"
