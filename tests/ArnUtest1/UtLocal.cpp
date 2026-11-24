// ArnLib unit tests: local (no network) functionality

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnItem.hpp>
#include <ArnInc/ArnBasicItem.hpp>
#include <ArnInc/ArnPipe.hpp>
#include <ArnInc/ArnItemValve.hpp>
#include <ArnInc/ArnDepend.hpp>
#include <ArnInc/ArnCompat.hpp>
#include <ArnInc/ArnZeroConf.hpp>
#include <ArnInc/XStringMap.hpp>
#include <ArnInc/Arn.hpp>
#include <QtTest>
#include <QPoint>
#include <QDate>
#include <QSet>
#include <QDataStream>
#include <QElapsedTimer>

using Arn::XStringMap;


//// Exposes the protected TXT record functions, as ArnZeroConfRegister/Resolve do
class UtZeroConf : public ArnZeroConfB
{
public:
    using ArnZeroConfB::setTxtRecordMap;
    using ArnZeroConfB::getTxtRecordMap;
    using ArnZeroConfB::setTxtRecord;
    using ArnZeroConfB::txtRecord;
};


//// Split a raw TXT record into its entries, false if a length byte is wrong
static bool  splitTxt( const QByteArray& rec, QList<QByteArray>& out)
{
    int  pos = 0;
    while (pos < rec.size()) {
        int  len = quint8( rec.at( pos));
        if (pos + 1 + len > rec.size())  return false;
        out += rec.mid( pos + 1, len);
        pos += 1 + len;
    }
    return true;
}


//// Big-endian quint32
static QByteArray  be32( quint32 v)
{
    QByteArray  ret;
    QDataStream  s( &ret, QIODevice::WriteOnly);
    s << v;
    return ret;
}


class UtLocal : public QObject
{
    Q_OBJECT

private slots:
    void  testXStringMapMalformed_data();
    void  testXStringMapMalformed();
    void  testXStringMapFuzz();
    void  testExportImportUtf8();
    void  testExportDecode();
    void  testVariantImport();
    void  testCompatHelpers();
    void  testSetValueMaster();
    void  testRand();
    void  testRemoteRegexSafe_data();
    void  testRemoteRegexSafe();
    void  testZeroConfTxt();
    void  testLinkSetThreaded();
    void  testBiDirThreaded();
    void  testThreadProxyStress();
    void  testArnPipeSeq();
    void  testArnItemValve();
    void  testArnDependLocal();
};


void  UtLocal::testXStringMapMalformed_data()
{
    QTest::addColumn<QByteArray>("in");
    QTest::addColumn<bool>("ok");
    QTest::addColumn<int>("size");
    QTest::newRow("negLen")    << QByteArray("k|=-1<abc>")        << false << 0;
    QTest::newRow("hugeLen")   << QByteArray("k|=999999<abc>")    << false << 0;
    QTest::newRow("intMaxLen") << QByteArray("k|=2147483647<x>")  << false << 0;
    QTest::newRow("cutFrame")  << QByteArray("k|=3<ab")           << false << 0;
    QTest::newRow("noLen")     << QByteArray("k|=<>")             << false << 0;
    QTest::newRow("badLen")    << QByteArray("k|=x<abc>")         << false << 0;
    QTest::newRow("noEnd")     << QByteArray("k|=3<abcd>")        << false << 0;
    QTest::newRow("empty")     << QByteArray("")                  << true  << 0;
    QTest::newRow("spaces")    << QByteArray("   ")               << true  << 0;
    QTest::newRow("trailing")  << QByteArray("a=1   ")            << true  << 1;
    QTest::newRow("emptyFr")   << QByteArray("k|=0<>")            << true  << 1;
    QTest::newRow("frameOk")   << QByteArray("k|=3<a b> c=2")     << true  << 2;
}


//// C2: malformed frames must not read out of bounds, loop or crash
void  UtLocal::testXStringMapMalformed()
{
    QFETCH( QByteArray, in);  QFETCH( bool, ok);  QFETCH( int, size);
    XStringMap  xsm;
    QCOMPARE( xsm.fromXString( in), ok);
    if (ok)
        QCOMPARE( xsm.size(), size);
}


//// C2: random input parses (or fails) quickly without crash
void  UtLocal::testXStringMapFuzz()
{
    quint32  seed = 4711;
    QElapsedTimer  timer;  timer.start();
    const char  alphabet[] = "k|=<>0123456789- _\\^:ab";
    for (int n = 0; n < 3000; ++n) {
        QByteArray  in;
        int  len = 1 + int(seed % 40);
        for (int i = 0; i < len; ++i) {
            seed = seed * 1103515245u + 12345u;
            in += alphabet[ (seed >> 16) % (sizeof(alphabet) - 1)];
        }
        XStringMap  xsm;
        xsm.fromXString( in);
    }
    QVERIFY( timer.elapsed() < 5000);

    //// Frame round trip
    XStringMap  xsm;
    xsm.setOptions( XStringMap::Options::Frame);
    xsm.add("apa", "a  b <x> c").add("bepa", "");
    XStringMap  back;
    QVERIFY( back.fromXString( xsm.toXString()));
    QCOMPARE( back.value("apa"), QByteArray("a  b <x> c"));
}


//// H7: UTF-8 text with a lead byte >= 0x80 survives export / import
void  UtLocal::testExportImportUtf8()
{
    ArnItem  a("/ut/local/utf8/a");
    ArnItem  b("/ut/local/utf8/b");
    QString  txt = QString::fromUtf8("\xc3\xa5\xc3\xa4\xc3\xb6 \xc3\x85");  // "åäö Å"
    a = txt;
    QByteArray  exp = a.arnExport();
    QVERIFY( !exp.isEmpty());
    QCOMPARE( int( uchar( exp.at(0))), int( Arn::ExportCode::String));  // Stuffed code
    b.arnImport( exp);
    QCOMPARE( b.toString(), txt);

    b.arnImport( QByteArray("\xc3\xa5" "bc"));  // Unstuffed UTF-8, e.g. from old ARM peer
    QCOMPARE( b.toString(), QString::fromUtf8("\xc3\xa5" "bc"));

    a = QByteArray("\x01\x02xy", 4);
    exp = a.arnExport();
    QCOMPARE( int( uchar( exp.at(0))), int( Arn::ExportCode::ByteArray));
    b.arnImport( exp);
    QCOMPARE( b.toByteArray(), QByteArray("\x01\x02xy", 4));
}


void  UtLocal::testExportDecode()
{
    quint8  code;
    QByteArray  raw;
    ArnBasicItem::arnExportDecode( QByteArray("\x03" "abc"), code, raw);
    QCOMPARE( int(code), int( Arn::ExportCode::ByteArray));
    QCOMPARE( raw, QByteArray("abc"));
    ArnBasicItem::arnExportDecode( QByteArray("plain"), code, raw);
    QCOMPARE( int(code), int( Arn::ExportCode::String));
    QCOMPARE( raw, QByteArray("plain"));
    ArnBasicItem::arnExportDecode( QByteArray(), code, raw);
    QCOMPARE( int(code), int( Arn::ExportCode::String));
    QVERIFY( raw.isEmpty());
    ArnBasicItem::arnExportDecode( QByteArray("\x11" "x"), code, raw);
    QCOMPARE( int(code), int( Arn::ExportCode::VariantBin));
    QCOMPARE( raw, QByteArray("x"));
}


//// M9: variant export / import, incomplete binary data is refused
void  UtLocal::testVariantImport()
{
    UtErrCatch  err;
    ArnItem  a("/ut/local/var/a");
    ArnItem  b("/ut/local/var/b");

    a = QVariant( QPoint( 1, 2));  // Binary variant
    b.arnImport( a.arnExport());
    QCOMPARE( b.toVariant().toPoint(), QPoint( 1, 2));

    a = QVariant( QDate( 2026, 11, 24));  // Textual variant
    b.arnImport( a.arnExport());
    QCOMPARE( b.toVariant().toDate(), QDate( 2026, 11, 24));

    QList<QVariant>  vals;
    vals << QVariant( QVariantList() << 1 << "two") << QVariant( 42) << QVariant( QStringList() << "s");
    foreach (const QVariant& v, vals) {  // Legacy Variant format
        QByteArray  leg;
        QDataStream  ls( &leg, QIODevice::WriteOnly);
        ls.setVersion( DATASTREAM_VER);
        ls << quint8( Arn::ExportCode::Variant) << v;
        b.arnImport( leg);
        QCOMPARE( b.toVariant(), v);
    }
    QVERIFY( err.texts.isEmpty());

    ArnItem  c("/ut/local/var/c");
    c = QVariant( QPoint( 5, 5));
    a = QVariant( QPoint( 7, 8));
    QByteArray  trunc = a.arnExport();
    trunc.chop( 6);
    c.arnImport( trunc);
    QCOMPARE( c.toVariant().toPoint(), QPoint( 5, 5));  // Unchanged
    QVERIFY( !err.texts.isEmpty());

    ArnItem  d("/ut/local/var/d");
    d = QVariant( QVariantList() << 1 << 2);
    QByteArray  huge;
    huge += char( Arn::ExportCode::VariantBin);
    huge += char(0);
    huge += char( DATASTREAM_VER);
    huge += "QVariantList:";
    huge += be32( 0xFFFFFFF0) + QByteArray( 8, '\0');
    d.arnImport( huge);
    QCOMPARE( d.toVariant().toList().size(), 2);  // Unchanged
}


//// P2: Qt version independent meta type helpers
void  UtLocal::testCompatHelpers()
{
    QCOMPARE( Arn::metaTypeId("QPoint"), int( QMetaType::QPoint));
    QCOMPARE( Arn::metaTypeId("NoSuchType_xyz"), 0);
    QCOMPARE( QByteArray( Arn::metaTypeName( QMetaType::QPoint)), QByteArray("QPoint"));

    QVariant  v( QString("42"));
    QVERIFY( Arn::variantConvert( v, QMetaType::Int));
    QCOMPARE( v.toInt(), 42);
    QVERIFY( Arn::canConvertToString( QVariant( 5)));
    QVERIFY( !Arn::canConvertToString( QVariant( QPoint( 1, 1))));

    QVariant  empty = Arn::variantOfType( QMetaType::QPoint);
    QCOMPARE( empty.userType(), int( QMetaType::QPoint));
    QCOMPARE( empty.toPoint(), QPoint());

    QPoint  src( 3, 4);
    QByteArray  buf;
    {
        QDataStream  s( &buf, QIODevice::WriteOnly);
        QVERIFY( Arn::metaTypeSave( s, QMetaType::QPoint, &src));
    }
    void*  dst = Arn::metaTypeCreate( QMetaType::QPoint);
    QVERIFY( dst);
    QDataStream  s( buf);
    QVERIFY( Arn::metaTypeLoad( s, QMetaType::QPoint, dst));
    QCOMPARE( *static_cast<QPoint*>( dst), src);
    Arn::metaTypeDestroy( QMetaType::QPoint, dst);

    void*  cpy = Arn::metaTypeCreate( QMetaType::QPoint, &src);
    QCOMPARE( *static_cast<QPoint*>( cpy), src);
    Arn::metaTypeDestroy( QMetaType::QPoint, cpy);
}


//// L6: all ArnM::setValue overloads set sync mode Master
void  UtLocal::testSetValueMaster()
{
    ArnM::setValue("/ut/local/master/int",   42);
    ArnM::setValue("/ut/local/master/real",  ARNREAL( 1.5));
    ArnM::setValue("/ut/local/master/str",   QString("s"));
    ArnM::setValue("/ut/local/master/bytes", QByteArray("b"));
    ArnM::setValue("/ut/local/master/var",   QVariant( QDate( 2026, 11, 22)));
    ArnM::setValue("/ut/local/master/char",  "c");
    const char*  paths[] = { "int", "real", "str", "bytes", "var", "char" };
    for (int i = 0; i < 6; ++i) {
        ArnItem  it( QString("/ut/local/master/") + paths[i]);
        QVERIFY2( UtPeek::linkIsMaster( &it), paths[i]);
    }
}


//// L8: varying full 32-bit values
void  UtLocal::testRand()
{
    QSet<uint>  seen;
    bool  high = false;
    bool  low  = false;
    for (int i = 0; i < 1000; ++i) {
        uint  v = Arn::rand();
        seen += v;
        high |= (v >> 16) != 0;
        low  |= (v & 0xffff) != 0;
    }
    QVERIFY( seen.size() > 990);
    QVERIFY( high && low);
}


void  UtLocal::testRemoteRegexSafe_data()
{
    QTest::addColumn<QByteArray>("pattern");
    QTest::addColumn<bool>("safe");
    QTest::newRow("ping")      << QByteArray("^ping\\b") << true;
    QTest::newRow("func")      << QByteArray("^doThing\\b") << true;
    QTest::newRow("uuid")      << ARN_RegExp::escape("{8c6d2a3e-1f0b-4c1d-9a7e-3b2f5d6c7e8f}").toUtf8() << true;
    QTest::newRow("bounded")   << QByteArray("^a{2,5}b") << true;
    QTest::newRow("group+")    << QByteArray("^(?:ab)+c") << true;
    QTest::newRow("class")     << QByteArray("^[(+*]+x") << true;
    QTest::newRow("twoStar")   << QByteArray("^a.*b.*c") << true;
    QTest::newRow("nested+")   << QByteArray("(a+)+$") << false;
    QTest::newRow("nested*")   << QByteArray("(.*)*x") << false;
    QTest::newRow("nestedDeep")<< QByteArray("((ab)+c)*") << false;
    QTest::newRow("alt*")      << QByteArray("(a|aa)*$") << false;
    QTest::newRow("nestedRng") << QByteArray("(a{1,9}){1,9}") << false;
    QTest::newRow("backref")   << QByteArray("(a)\\1") << false;
    QTest::newRow("threeStar") << QByteArray("a*a*a*b") << false;
    QTest::newRow("unbound{}") << QByteArray("a{2,}b+c*") << false;
    QTest::newRow("long")      << QByteArray( 300, 'x') << false;
    QTest::newRow("invalid")   << QByteArray("^(ab") << false;
    QTest::newRow("badClass")  << QByteArray("^[ab") << false;
}


//// M8: anti congest regexp from a peer must be simple
void  UtLocal::testRemoteRegexSafe()
{
    QFETCH( QByteArray, pattern);  QFETCH( bool, safe);
    QCOMPARE( UtPeek::remoteRegexSafe( pattern), safe);
}


//// L7: ZeroConf TXT record encode / decode
void  UtLocal::testZeroConfTxt()
{
    {
        UtMsgCatch  msg;
        UtZeroConf  zc;
        XStringMap  xsm;
        xsm.add("a", "1").add("big", QByteArray( 300, 'x')).add("z", "2");
        zc.setTxtRecordMap( xsm);
        QList<QByteArray>  parts;
        QVERIFY( splitTxt( zc.txtRecord(), parts));
        QCOMPARE( parts, QList<QByteArray>() << "a=1" << "z=2");
        QVERIFY( msg.contains("longer than 255"));
    }
    {
        UtZeroConf  zc;
        zc.setTxtRecord( QByteArray("\x06" "server" "\x05" "a=1=2"));
        XStringMap  got;
        QVERIFY( zc.getTxtRecordMap( got));
        QCOMPARE( got.size(), 2);
        QCOMPARE( got.key(0), QByteArray("server"));
        QVERIFY( got.value("server").isEmpty());
        QCOMPARE( got.value("a"), QByteArray("1=2"));
    }
    {
        UtZeroConf  zc;
        zc.setTxtRecord( QByteArray("\x00" "\x03" "k=v", 5));
        XStringMap  got;
        QVERIFY( zc.getTxtRecordMap( got));
        QCOMPARE( got.size(), 1);
        QCOMPARE( got.value("k"), QByteArray("v"));
    }
    {
        UtZeroConf  zc;
        XStringMap  xsm;
        xsm.add("protovers", "1.0").add("server", "1").add("hostIp0", "192.168.1.5").add("empty", "");
        zc.setTxtRecordMap( xsm);
        XStringMap  got;
        QVERIFY( zc.getTxtRecordMap( got));
        QCOMPARE( got.toXString(), xsm.toXString());
    }
}


//// M10: setThreaded() gives mutexes all the way to the root
void  UtLocal::testLinkSetThreaded()
{
    ArnItem  it("/ut/local/thr/a/b/c");
    QList<bool>  before = UtPeek::linkChainHasMutex( &it);
    QCOMPARE( before.size(), 7);  // c b a thr local ut root
    QVERIFY( !before.at(0));      // Main thread link is not threaded
    UtPeek::linkSetThreaded( &it);
    foreach (bool hasMutex, UtPeek::linkChainHasMutex( &it))
        QVERIFY( hasMutex);

    //// Item from another thread
    QList<bool>  chain;
    QString  got;
    utRunInThread( [&chain, &got]() {
        ArnItem  t("/ut/local/thr2/x/y");
        t = "from thread";
        chain = UtPeek::linkChainHasMutex( &t);
        got = t.toString();
    });
    QCOMPARE( got, QString("from thread"));
    foreach (bool hasMutex, chain)
        QVERIFY( hasMutex);
    ArnItem  main("/ut/local/thr2/x/y");
    QCOMPARE( main.toString(), QString("from thread"));
}


//// M10: bidirectional mode, also threaded, without deadlock
void  UtLocal::testBiDirThreaded()
{
    ArnItem  b("/ut/local/bidir/v");
    QVERIFY( !b.isBiDirMode());
    b.setBiDirMode();
    QVERIFY( b.isBiDirMode());
    QVERIFY( b.getMode().is( Arn::ObjectMode::BiDir));

    bool  isBiDir   = false;
    bool  modeBiDir = false;
    utRunInThread( [&isBiDir, &modeBiDir]() {
        ArnItem  t("/ut/local/bidir/w");
        t.setBiDirMode();
        t.setSaveMode();
        isBiDir   = t.isBiDirMode();
        modeBiDir = t.getMode().is( Arn::ObjectMode::BiDir) && t.getMode().is( Arn::ObjectMode::Save);
    });
    QVERIFY( isBiDir);
    QVERIFY( modeBiDir);
}


//// M3: many threads creating and using items through the main thread proxy
void  UtLocal::testThreadProxyStress()
{
    const int  nThreads = 6;
    const int  nItems   = 100;
    QList<QThread*>  threads;
    QAtomicInt  done( 0);
    QAtomicInt  bad( 0);
    for (int t = 0; t < nThreads; ++t) {
        threads += QThread::create( [t, &done, &bad, nItems]() {
            for (int i = 0; i < nItems; ++i) {
                ArnItem  it( QString("/ut/local/stress/t%1/i%2").arg(t).arg(i));
                it = t * 1000 + i;
                if (it.toInt() != t * 1000 + i)  bad.fetchAndAddRelaxed( 1);
            }
            done.fetchAndAddRelaxed( 1);
        });
    }
    foreach (QThread* th, threads)  th->start();
    QTRY_COMPARE_WITH_TIMEOUT( done.fetchAndAddRelaxed( 0), nThreads, 30000);
    foreach (QThread* th, threads) { th->wait();  delete th; }
    QCOMPARE( bad.fetchAndAddRelaxed( 0), 0);
    ArnItem  check("/ut/local/stress/t3/i42");
    QCOMPARE( check.toInt(), 3042);
}


//// Pipe sequence numbers: in order no error, out of order gives outOfSequence()
void  UtLocal::testArnPipeSeq()
{
    ArnPipe  prov;
    prov.setCheckSeq( true);
    QVERIFY( prov.open("/ut/local/pipeseq/p!"));
    int  oos = 0;
    QStringList  got;
    connect( &prov, &ArnPipe::outOfSequence, this, [&oos]() { ++oos; });
    connect( &prov, QOverload<const QByteArray&>::of( &ArnPipe::changed), this,
             [&got]( const QByteArray& v) { got += QString::fromUtf8( v); });

    {
        ArnPipe  req;
        req.setSendSeq( true);
        QVERIFY( req.open("/ut/local/pipeseq/p"));
        req = QByteArray("m1");
        req = QByteArray("m2");
        req = QByteArray("m3");
        QTRY_COMPARE_WITH_TIMEOUT( got.size(), 3, 2000);
        QCOMPARE( oos, 0);
    }
    {
        ArnPipe  req2;  // New sender restarts its sequence
        req2.setSendSeq( true);
        QVERIFY( req2.open("/ut/local/pipeseq/p"));
        req2 = QByteArray("n1");
        QTRY_COMPARE_WITH_TIMEOUT( got.size(), 4, 2000);
    }
    QCOMPARE( got, QStringList() << "m1" << "m2" << "m3" << "n1");
    QCOMPARE( oos, 1);
}


//// Valve closes and opens the stream to a target item
void  UtLocal::testArnItemValve()
{
    ArnItem  target("/ut/local/valve/v");
    ArnItem  other("/ut/local/valve/v");
    target.setIgnoreSameValue( false);
    QStringList  got;
    connect( &target, QOverload<>::of( &ArnItem::changed), this,
             [&got, &target]() { got += target.toString(); });
    ArnItemValve  valve;
    valve.setTarget( &target);
    valve = true;
    other = "a";
    QTRY_COMPARE_WITH_TIMEOUT( got.size(), 1, 2000);
    valve = false;  // Closed, target doesn't notify
    other = "b";
    QTest::qWait( 100);
    QCOMPARE( got, QStringList() << "a");
    valve = true;
    other = "c";
    QTRY_COMPARE_WITH_TIMEOUT( got.size(), 2, 2000);
    QCOMPARE( got.last(), QString("c"));
}


//// Dependency on a local service offer completes
void  UtLocal::testArnDependLocal()
{
    ArnDependOffer  offer;
    offer.advertise("UtLocalService");
    ArnDepend  dep;
    dep.setMonitorName("UtLocalMonitor");
    dep.add("UtLocalService");
    bool  completed = false;
    connect( &dep, &ArnDepend::completed, this, [&completed]() { completed = true; });
    dep.startMonitor();
    QTRY_VERIFY_WITH_TIMEOUT( completed, 5000);
}


QObject*  newUtLocal()  { return new UtLocal; }

#include "UtLocal.moc"
