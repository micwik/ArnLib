// ArnLib unit tests: path helpers, Math, XStringMap, ArnLinkHandle and enum texts

#include "../common/UtestCommon.hpp"
#include <ArnInc/Arn.hpp>
#include <ArnInc/Math.hpp>
#include <ArnInc/XStringMap.hpp>
#include <ArnInc/ArnLinkHandle.hpp>
#include <ArnInc/ArnEvent.hpp>
#include <ArnInc/ArnError.hpp>
#include <QtTest>
#include <QSet>

using Arn::XStringMap;


class UtBase : public QObject
{
    Q_OBJECT

private slots:
    void  testConvertName_data();
    void  testConvertName();
    void  testConvertPath_data();
    void  testConvertPath();
    void  testPathParts();
    void  testPathTwinProvider();
    void  testUuidPath();
    void  testHostWithInfo();
    void  testRealToInt_data();
    void  testRealToInt();
    void  testTextToInt_data();
    void  testTextToInt();
    void  testMath();
    void  testXStringMapEdit();
    void  testXStringMapLookup();
    void  testXStringMapEnum();
    void  testXStringMapConvert();
    void  testXStringMapCopyOptions();
    void  testLinkHandle();
    void  testEnumTexts();
};


typedef Arn::NameF  NameF;


void  UtBase::testConvertName_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<int>("nameF");
    QTest::addColumn<QString>("expect");

    QTest::newRow("plain")         << "abc"   << int( NameF::Default)      << "abc";
    QTest::newRow("empty")         << ""      << int( NameF::Default)      << "@";
    QTest::newRow("empty ok")      << ""      << int( NameF::EmptyOk)      << "";
    QTest::newRow("at empty ok")   << "@"     << int( NameF::EmptyOk)      << "";
    QTest::newRow("at default")    << "@"     << int( NameF::Default)      << "@";
    QTest::newRow("folder")        << "abc/"  << int( NameF::Default)      << "abc/";
    QTest::newRow("no foldermark") << "abc/"  << int( NameF::NoFolderMark) << "abc";
    QTest::newRow("empty folder")  << "/"     << int( NameF::Default)      << "@/";
    QTest::newRow("empty folder ok") << "/"   << int( NameF::EmptyOk)      << "/";
}


void  UtBase::testConvertName()
{
    QFETCH( QString, name);
    QFETCH( int, nameF);
    QFETCH( QString, expect);
    QCOMPARE( Arn::convertName( name, NameF::fromInt( nameF)), expect);
}


void  UtBase::testConvertPath_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<int>("nameF");
    QTest::addColumn<QString>("expect");

    QTest::newRow("root")            << ""          << int( NameF::Default)  << "/";
    QTest::newRow("root slash")      << "/"         << int( NameF::Default)  << "/";
    QTest::newRow("relative in")     << "a/b"       << int( NameF::Default)  << "/a/b";
    QTest::newRow("absolute")        << "/a/b"      << int( NameF::Default)  << "/a/b";
    QTest::newRow("folder")          << "/a/b/"     << int( NameF::Default)  << "/a/b/";
    QTest::newRow("trimmed")         << "  /a/b  "  << int( NameF::Default)  << "/a/b";
    QTest::newRow("empty link")      << "/a//b"     << int( NameF::Default)  << "/a/@/b";
    QTest::newRow("empty link ok")   << "/a//b"     << int( NameF::EmptyOk)  << "/a//b";
    QTest::newRow("at link ok")      << "/@/test"   << int( NameF::EmptyOk)  << "//test";
    QTest::newRow("relative out")    << "/a/b/"     << int( NameF::Relative) << "a/b/";
    QTest::newRow("relative no empty") << "/a//b"   << (int( NameF::Relative) | int( NameF::EmptyOk)) << "a/@/b";
    QTest::newRow("foldermark kept") << "/a/"       << int( NameF::NoFolderMark) << "/a/";
}


void  UtBase::testConvertPath()
{
    QFETCH( QString, path);
    QFETCH( int, nameF);
    QFETCH( QString, expect);
    QCOMPARE( Arn::convertPath( path, NameF::fromInt( nameF)), expect);
}


void  UtBase::testPathParts()
{
    //// fullPath
    QCOMPARE( Arn::fullPath("/a/b"), QString("/a/b"));
    QCOMPARE( Arn::fullPath("x/y"), Arn::pathLocal + "x/y");

    //// itemName
    QCOMPARE( Arn::itemName("/a/b/c"), QString("c"));
    QCOMPARE( Arn::itemName("/a/b/"), QString("b/"));
    QCOMPARE( Arn::itemName("c"), QString("c"));

    //// parentPath
    QCOMPARE( Arn::parentPath("/a/b/c"), QString("/a/b/"));
    QCOMPARE( Arn::parentPath("/a/b/"), QString("/a/"));
    QCOMPARE( Arn::parentPath("/a"), QString("/"));
    QVERIFY( Arn::parentPath("abc").isNull());

    //// childPath
    QCOMPARE( Arn::childPath("/a/", "/a/b/c"), QString("/a/b/"));
    QCOMPARE( Arn::childPath("/a", "/a/b"), QString("/a/b"));
    QVERIFY( Arn::childPath("/x/", "/a/b").isNull());

    //// changeBasePath
    QCOMPARE( Arn::changeBasePath("/a", "/z/", "/a/b/c"), QString("/z/b/c"));
    QCOMPARE( Arn::changeBasePath("/a/", "/a", "/a/b"), QString("/a/b"));
    QCOMPARE( Arn::changeBasePath("/a/", "/z/", "/x/b"), QString("/x/b"));  // Not below old base

    //// makePath and addPath
    QCOMPARE( Arn::makePath("/a", "b"), QString("/a/b"));
    QCOMPARE( Arn::makePath("/a/", "b/"), QString("/a/b/"));
    QCOMPARE( Arn::makePath("/a/", ""), QString("/a/"));
    QCOMPARE( Arn::addPath("/a", "b/c"), QString("/a/b/c"));
    QCOMPARE( Arn::addPath("/a/", "b/", NameF::Relative), QString("a/b/"));

    //// Folder and provider checks
    QVERIFY( Arn::isFolderPath("/a/"));
    QVERIFY( !Arn::isFolderPath("/a"));
    QVERIFY( Arn::isProviderPath("/a!"));
    QVERIFY( !Arn::isProviderPath("/a"));
}


void  UtBase::testPathTwinProvider()
{
    QCOMPARE( Arn::twinPath("/a/b"), QString("/a/b!"));
    QCOMPARE( Arn::twinPath("/a/b!"), QString("/a/b"));
    QCOMPARE( Arn::twinPath("/a/"), QString("/a/"));  // No twin for a folder

    QCOMPARE( Arn::providerPathIf("/a/b"), QString("/a/b!"));
    QCOMPARE( Arn::providerPathIf("/a/b!"), QString("/a/b!"));
    QCOMPARE( Arn::providerPathIf("/a/b!", false), QString("/a/b"));
    QCOMPARE( Arn::providerPathIf("/a/b", false), QString("/a/b"));
}


void  UtBase::testUuidPath()
{
    QString  u1 = Arn::uuidPath("/ut/base/pipe");
    QString  u2 = Arn::uuidPath("/ut/base/pipe");
    QVERIFY( u1 != u2);
    QVERIFY2( u1.startsWith("/ut/base/pipe{") && u1.endsWith("}"), qPrintable( u1));

    QString  pv = Arn::uuidPath("/ut/base/pipe!");
    QVERIFY2( pv.startsWith("/ut/base/pipe{") && pv.endsWith("}!"), qPrintable( pv));
    QVERIFY( Arn::isProviderPath( pv));
}


void  UtBase::testHostWithInfo()
{
    QCOMPARE( Arn::makeHostWithInfo("host", "info"), QString("host  [info]"));
    QCOMPARE( Arn::makeHostWithInfo("host", ""), QString("host"));
    QCOMPARE( Arn::makeHostWithInfo("host", "host"), QString("host"));
    QCOMPARE( Arn::hostFromHostWithInfo("host  [info]"), QString("host"));
    QCOMPARE( Arn::hostFromHostWithInfo("host"), QString("host"));
}


void  UtBase::testRealToInt_data()
{
    const int  iMax = std::numeric_limits<int>::max();
    const int  iMin = std::numeric_limits<int>::min();
    const ARNREAL  inf = std::numeric_limits<ARNREAL>::infinity();
    QTest::addColumn<ARNREAL>("real");
    QTest::addColumn<int>("value");
    QTest::addColumn<bool>("isOk");
    QTest::newRow("real")    << ARNREAL( 3.7)   << 3    << true;
    QTest::newRow("negReal") << ARNREAL( -2.5)  << -2   << true;
    QTest::newRow("zero")    << ARNREAL( 0.0)   << 0    << true;
    QTest::newRow("big")     << ARNREAL( 1e30)  << iMax << true;
    QTest::newRow("negBig")  << ARNREAL( -1e30) << iMin << true;
    QTest::newRow("inf")     << inf             << iMax << true;
    QTest::newRow("negInf")  << -inf            << iMin << true;
    QTest::newRow("nan")     << std::numeric_limits<ARNREAL>::quiet_NaN() << 0 << false;
}


//// L21: real truncated toward zero and clamped to the int range, NaN not ok
void  UtBase::testRealToInt()
{
    QFETCH( ARNREAL, real);
    QFETCH( int, value);
    QFETCH( bool, isOk);

    bool  ok = !isOk;
    QCOMPARE( Arn::realToInt( real, &ok), value);
    QCOMPARE( ok, isOk);
    QCOMPARE( Arn::realToInt( real), value);  // No isOk
}


void  UtBase::testTextToInt_data()
{
    QTest::addColumn<QByteArray>("txt");
    QTest::addColumn<int>("value");
    QTest::addColumn<bool>("isOk");
    QTest::newRow("int")       << QByteArray("42")       << 42 << true;
    QTest::newRow("negInt")    << QByteArray("-7")       << -7 << true;
    QTest::newRow("intMax")    << QByteArray("2147483647") << std::numeric_limits<int>::max() << true;
    QTest::newRow("real")      << QByteArray("3.7")      << 3  << true;
    QTest::newRow("negReal")   << QByteArray("-2.5")     << -2 << true;
    QTest::newRow("exp")       << QByteArray("1e3")      << 1000 << true;
    QTest::newRow("smallExp")  << QByteArray("1.5e-05")  << 0  << true;
    QTest::newRow("big")       << QByteArray("1e30")     << std::numeric_limits<int>::max() << true;
    QTest::newRow("negBig")    << QByteArray("-1e30")    << std::numeric_limits<int>::min() << true;
    QTest::newRow("nan")       << QByteArray("nan")      << 0  << false;
    QTest::newRow("inf")       << QByteArray("inf")      << std::numeric_limits<int>::max() << true;
    QTest::newRow("text")      << QByteArray("abc")      << 0  << false;
    QTest::newRow("empty")     << QByteArray("")         << 0  << false;
}


//// L21: integer text as is, real text truncated and clamped, same for QByteArray and QString
void  UtBase::testTextToInt()
{
    QFETCH( QByteArray, txt);
    QFETCH( int, value);
    QFETCH( bool, isOk);

    bool  ok = !isOk;
    QCOMPARE( Arn::textToInt( txt, &ok), value);
    QCOMPARE( ok, isOk);
    ok = !isOk;
    QCOMPARE( Arn::textToInt( QString::fromLatin1( txt), &ok), value);
    QCOMPARE( ok, isOk);
    QCOMPARE( Arn::textToInt( txt), value);  // No isOk
}


void  UtBase::testMath()
{
    //// mod is always in the range of y (like a mathematical modulo)
    QCOMPARE( Arn::mod( 7, 5), 2);
    QCOMPARE( Arn::mod( -1, 5), 4);
    QCOMPARE( Arn::mod( -5, 5), 0);
    QCOMPARE( Arn::mod( 1, -5), -4);
    QCOMPARE( Arn::mod( qlonglong( -1), qlonglong( 10000000000LL)), qlonglong( 9999999999LL));

    QCOMPARE( Arn::circVal( 370, 0, 360), 10);
    QCOMPARE( Arn::circVal( -10, 0, 360), 350);
    QCOMPARE( Arn::circVal( 5, -180, 180), 5);
    QCOMPARE( Arn::circVal( 190, -180, 180), -170);

    QVERIFY( Arn::isPower2( 64));
    QVERIFY( !Arn::isPower2( 0));
    QVERIFY( !Arn::isPower2( 6));
    QCOMPARE( Arn::log2( 1u), 0);
    QCOMPARE( Arn::log2( 1024u), 10);
    QCOMPARE( Arn::log2( 1025u), 10);
    QCOMPARE( Arn::log2( 0u), -1);
    QCOMPARE( Arn::log2( qulonglong( 1) << 40), 40);

    QCOMPARE( Arn::minLim( 3, 5), 5);
    QCOMPARE( Arn::minLim( 7, 5), 7);
    QCOMPARE( Arn::maxLim( 7, 5), 5);
    QCOMPARE( Arn::maxLim( 3, 5), 3);
    QCOMPARE( Arn::rangeLim( -1, 0, 10), 0);
    QCOMPARE( Arn::rangeLim( 11, 0, 10), 10);
    QCOMPARE( Arn::rangeLim( 4, 0, 10), 4);
}


void  UtBase::testXStringMapEdit()
{
    XStringMap  xsm;
    xsm.add("a", "1").add("b", "2").add("c", "3");
    QCOMPARE( xsm.size(), 3);

    //// set: existing key changes, missing key is added
    xsm.set("b", "20");
    xsm.set("d", "4");
    QCOMPARE( xsm.keys(), QStringList() << "a" << "b" << "c" << "d");
    QCOMPARE( xsm.values(), QStringList() << "1" << "20" << "3" << "4");
    xsm.set( 0, QByteArray("10"));
    xsm.setKey( 0, "aa");
    QCOMPARE( xsm.value("aa"), QByteArray("10"));

    //// remove by index, key and value
    xsm.remove( 1);
    QCOMPARE( xsm.keys(), QStringList() << "aa" << "c" << "d");
    xsm.remove("c");
    xsm.removeValue( QByteArray("4"));
    QCOMPARE( xsm.keys(), QStringList() << "aa");
    xsm.remove( 99);   // Out of range is ignored
    xsm.remove("zz");
    QCOMPARE( xsm.size(), 1);

    //// reverseOrder, squeeze and clear
    xsm.add("x", "8").add("y", "9");
    xsm.reverseOrder();
    QCOMPARE( xsm.keys(), QStringList() << "y" << "x" << "aa");
    xsm.squeeze();
    QCOMPARE( xsm.toXString(), QByteArray("y=9 x=8 aa=10"));
    xsm.clear();
    QCOMPARE( xsm.size(), 0);
    QCOMPARE( xsm.toXString(), QByteArray());

    //// Copy and operator+=
    XStringMap  a;
    a.add("k1", "v1");
    XStringMap  b( a);
    b.add("k2", "v2");
    a += b;
    QCOMPARE( a.toXString(), QByteArray("k1=v1 k1=v1 k2=v2"));
}


void  UtBase::testXStringMapLookup()
{
    XStringMap  xsm;
    xsm.add("k1", "same").add("k2", "other").add("k3", "same");

    QCOMPARE( xsm.indexOf("k2"), 1);
    QCOMPARE( xsm.indexOf("nope"), -1);
    QCOMPARE( xsm.indexOf( QString("k3")), 2);
    QCOMPARE( xsm.indexOfValue( QByteArray("same")), 0);
    QCOMPARE( xsm.indexOfValue( QByteArray("same"), 1), 2);
    QCOMPARE( xsm.key( QByteArray("other")), QByteArray("k2"));
    QCOMPARE( xsm.keyString( QString("other")), QString("k2"));
    QCOMPARE( xsm.key( QByteArray("none"), "def"), QByteArray("def"));

    QCOMPARE( xsm.value("nope", "def"), QByteArray("def"));
    QVERIFY( xsm.value("nope").isNull());
    QCOMPARE( xsm.value( 1), QByteArray("other"));
    QCOMPARE( xsm.value( 9, "def"), QByteArray("def"));
    QCOMPARE( xsm.valueString("k1"), QString("same"));
    QCOMPARE( xsm.valueString("nope", "dflt"), QString("dflt"));

    //// Numbers
    XStringMap  num;
    num.addNum("i", -5).addNum("u", 7u).addNum("d", 0.25).addNum("p", 3.14159, 3);
    QCOMPARE( num.toXString(), QByteArray("i=-5 u=7 d=0.25 p=3.14"));
    QCOMPARE( num.value("d").toDouble(), 0.25);

    //// addValues gives empty keys, setEmptyKeysToValue fills them
    XStringMap  vals;
    vals.addValues( QStringList() << "red" << "green");
    QCOMPARE( vals.keys(), QStringList() << "" << "");
    QCOMPARE( vals.values(), QStringList() << "red" << "green");
    vals.setEmptyKeysToValue();
    QCOMPARE( vals.keys(), QStringList() << "red" << "green");
}


void  UtBase::testXStringMapEnum()
{
    XStringMap  xsm;
    xsm.add("item", 0, QByteArray("zero"));
    xsm.add("item", 3, QString("three"));
    xsm.add("other", 7, QByteArray("x"));
    xsm.add("itemX", QByteArray("not a number"));

    QCOMPARE( xsm.maxEnumOf("item"), 3);
    QCOMPARE( xsm.maxEnumOf("other"), 7);
    QCOMPARE( xsm.maxEnumOf("none"), -1);
    QCOMPARE( xsm.value("item", 3), QByteArray("three"));
    QCOMPARE( xsm.valueString("item", 0u), QString("zero"));
    QCOMPARE( xsm.value("item", 1, "def"), QByteArray("def"));
    QCOMPARE( xsm.values("item"), QStringList() << "zero" << "three" << "not a number");
}


void  UtBase::testXStringMapConvert()
{
    //// QVariantMap in and out
    QVariantMap  vm;
    vm.insert("a", "1");
    vm.insert("b", QString::fromUtf8("\xC3\xA5"));
    XStringMap  xsm( vm);
    QCOMPARE( xsm.size(), 2);
    QCOMPARE( xsm.valueString("b"), QString::fromUtf8("\xC3\xA5"));
    MQVariantMap  back = xsm.toVariantMap( true);
    QCOMPARE( back.value("a").toString(), QString("1"));
    QCOMPARE( back.value("b").toString(), QString::fromUtf8("\xC3\xA5"));
    QCOMPARE( xsm.toVariantMap( false).value("a").toByteArray(), QByteArray("1"));

    //// String form round trip
    XStringMap  s1;
    s1.add("k", "v w");
    QString  xstr = s1.toXStringString();
    XStringMap  s2;
    QVERIFY( s2.fromXString( xstr));
    QCOMPARE( s2.value("k"), QByteArray("v w"));

    //// stringCode and stringDecode are each others inverse, for every option set
    QByteArray  src( "a b\nc=d\\e\0f^~__________g", 25);
    QList<int>  optList;
    optList << 0 << int( XStringMap::Options::NullTilde) << int( XStringMap::Options::RepeatLen)
            << (int( XStringMap::Options::NullTilde) | int( XStringMap::Options::RepeatLen));
    foreach (int opt, optList) {
        XStringMap  c;
        c.setOptions( XStringMap::Options::fromInt( opt));
        QByteArray  coded, decoded;
        c.stringCode( coded, src);
        QVERIFY2( !coded.contains(' ') && !coded.contains('\n'), coded.constData());
        c.stringDecode( decoded, coded);
        QCOMPARE( decoded, src);
    }
}


//// N1: a copy keeps the options, so it encodes the same
void  UtBase::testXStringMapCopyOptions()
{
    const int  opt = int( XStringMap::Options::NullTilde) | int( XStringMap::Options::RepeatLen)
                   | int( XStringMap::Options::Frame);
    XStringMap  a;
    a.setOptions( XStringMap::Options::fromInt( opt));
    a.add("k", "").add("r", "aaaaaaaaaaaaaaaaaaaa").add("x", "y");  // Null value and repeats are coded by options

    XStringMap  plain;  // Same entries, default options
    plain.add("k", "").add("r", "aaaaaaaaaaaaaaaaaaaa").add("x", "y");
    QVERIFY( a.toXString() != plain.toXString());  // The options matter for the encoding

    XStringMap  b( a);
    XStringMap  c;
    c = a;
    QCOMPARE( b.options().toInt(), opt);
    QCOMPARE( c.options().toInt(), opt);
    QCOMPARE( b.toXString(), a.toXString());
    QCOMPARE( c.toXString(), a.toXString());
}


void  UtBase::testLinkHandle()
{
    QVERIFY( ArnLinkHandle::null().isNull());
    ArnLinkHandle  h;
    QVERIFY( h.isNull());
    QVERIFY( !h.has( ArnLinkHandle::SeqNo));

    h.add( ArnLinkHandle::SeqNo, QVariant( 42));
    QVERIFY( !h.isNull());
    QVERIFY( h.has( ArnLinkHandle::SeqNo));
    QVERIFY( !h.has( ArnLinkHandle::QueueFindRegexp));
    QCOMPARE( h.valueRef( ArnLinkHandle::SeqNo).toInt(), 42);
    QVERIFY( !h.valueRef( ArnLinkHandle::QueueFindRegexp).isValid());

    //// Copy keeps codes, data and flags
    h.flags().set( ArnLinkHandle::Flags::FromRemote);
    ArnLinkHandle  c( h);
    QVERIFY( c.has( ArnLinkHandle::SeqNo));
    QCOMPARE( c.valueRef( ArnLinkHandle::SeqNo).toInt(), 42);
    QVERIFY( c.flags().is( ArnLinkHandle::Flags::FromRemote));

    //// Only flags set is not null
    ArnLinkHandle  f( ArnLinkHandle::Flags::FromPersist);
    QVERIFY( !f.isNull());
    QVERIFY( f.flags().is( ArnLinkHandle::Flags::FromPersist));
    QVERIFY( !f.flags().is( ArnLinkHandle::Flags::Text));
}


void  UtBase::testEnumTexts()
{
    //// Every error code has a unique text, and it converts back
    QSet<QString>  texts;
    for (int e = ArnError::CreateError; e < ArnError::Err_N; ++e) {
        QString  txt = ArnError::txt().getTxtString( e);
        QVERIFY2( !txt.isEmpty(), qPrintable( QString::number( e)));
        QVERIFY2( !texts.contains( txt), qPrintable( txt));
        texts += txt;
        QCOMPARE( ArnError::txt().getEnumVal( txt, -1), e);
    }
    QCOMPARE( ArnError( ArnError::NotFound).toString(), QString("NotFound"));
    QCOMPARE( int( ArnError::fromString("PipeQueueOverflow")), int( ArnError::PipeQueueOverflow));

    //// Atomic op texts, normal and the short com namespace
    QCOMPARE( ArnAtomicOp( ArnAtomicOp::AddInt).toString(), QString("AddInt"));
    QCOMPARE( ArnAtomicOp( ArnAtomicOp::BitSet).toString( ArnAtomicOp::NsCom), QString("bs"));
    QCOMPARE( ArnAtomicOp( ArnAtomicOp::AddReal).toString( ArnAtomicOp::NsCom), QString("+r"));
    QCOMPARE( ArnAtomicOp( ArnAtomicOp::None).toString( ArnAtomicOp::NsCom), QString("None"));

    //// Arn event types have names
    QVERIFY( ArnEvent::toString( ArnEvValueChange::type()).startsWith("ValueChange("));
    QVERIFY( ArnEvent::toString( ArnEvMonitor::type()).startsWith("Monitor("));
    QVERIFY( ArnEvent::toString( ArnEvRetired::type()).startsWith("Retired("));
    QVERIFY( ArnEvent::toString( ArnEvLinkCreate::type()).startsWith("LinkCreate("));
}


QObject*  newUtBase()  { return new UtBase; }

#include "UtBase.moc"
