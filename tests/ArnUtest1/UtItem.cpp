// ArnLib unit tests: ArnItem, ArnAdaptItem, ArnPipe and ArnM statics (local)

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnItem.hpp>
#include <ArnInc/ArnAdaptItem.hpp>
#include <ArnInc/ArnPipe.hpp>
#include <ArnInc/ArnError.hpp>
#include <ArnInc/Arn.hpp>
#include <private/ArnItem_p.hpp>
#include <QtTest>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QPoint>
#include <QMutex>
#include <QAtomicInt>
#include <QSemaphore>
#include <QElapsedTimer>


//// Collects ArnAdaptItem callbacks (called from any thread)
struct UtAdaptRec
{
    static QMutex&  mutex()  { static QMutex  m;  return m; }
    static QList<QByteArray>&  values()  { static QList<QByteArray>  l;  return l; }
    static QAtomicInt&  destroyed()  { static QAtomicInt  n;  return n; }

    static void  changedCB( ArnAdaptItem& item, const QByteArray& value)
    {
        Q_UNUSED(item)
        QMutexLocker  lock( &mutex());
        values() += value;
    }
    static void  destroyedCB( ArnAdaptItem& item)
    {
        Q_UNUSED(item)
        destroyed().ref();
    }
    static QList<QByteArray>  take()
    {
        QMutexLocker  lock( &mutex());
        QList<QByteArray>  ret = values();
        values().clear();
        return ret;
    }
    static int  count()
    {
        QMutexLocker  lock( &mutex());
        return values().size();
    }
};


class UtItem : public QObject
{
    Q_OBJECT

private slots:
    void  cleanup();
    void  testValueTypes();
    void  testChangedSignals();
    void  testChangedVariantOnly();
    void  testIgnoreSameAndEcho();
    void  testDelay();
    void  testModes();
    void  testTemplate();
    void  testUncrossed();
    void  testOpenVariants();
    void  testFolderSignals();
    void  testAtomicOps();
    void  testAtomicOpProviderBeforeOpen();
    void  testDestroy();
    void  testPipePair();
    void  testAdaptItem();
    void  testAdaptItemThread();
    void  testAdaptItemPipe();
    void  testAdaptItemApi();
    void  testAdaptItemModesAndEvents();
    void  testArnMValues();
    void  testDefaultIgnoreSameLive();
    void  testArnMTree();
    void  testArnMFile();
    void  testArnMErrorLog();
    void  testPendingEventsOfDeletedItem();
    void  testStaleEventsOfClosedItem();
    void  testItemVariantSignalInit();
    void  testPipeAddRealPrecision();
    void  testTextRealToInt();
    void  testFolderNoTwinMode();
};


void  UtItem::cleanup()
{
    ArnM::destroyLink("/ut/item/");
}


//// Set and get of each value type, type() and conversion status
void  UtItem::testValueTypes()
{
    ArnItem  it("/ut/item/types/v");
    ArnItem  rd("/ut/item/types/v");
    it.setIgnoreSameValue( false);

    QCOMPARE( rd.type().e, Arn::DataType::Null);

    it = 42;
    QCOMPARE( rd.toInt(), 42);
    QCOMPARE( rd.type().e, Arn::DataType::Int);
    QCOMPARE( rd.toString(), QString("42"));

    it = ARNREAL( 2.5);
    QCOMPARE( rd.toReal(), ARNREAL( 2.5));
    QCOMPARE( rd.toDouble(), 2.5);
    QCOMPARE( rd.type().e, Arn::DataType::Real);
    QCOMPARE( rd.toInt(), 2);

    it = QString::fromUtf8("\xC3\xA5\xC3\xA4\xC3\xB6");
    QCOMPARE( rd.toString(), QString::fromUtf8("\xC3\xA5\xC3\xA4\xC3\xB6"));
    QCOMPARE( rd.type().e, Arn::DataType::String);
    QCOMPARE( rd.toByteArray(), QByteArray("\xC3\xA5\xC3\xA4\xC3\xB6"));

    QByteArray  bin( "\x00\x01\xFF", 3);
    it = bin;
    QCOMPARE( rd.toByteArray(), bin);
    QCOMPARE( rd.type().e, Arn::DataType::ByteArray);

    it = QVariant( QPoint( 1, 2));
    QCOMPARE( rd.toVariant().toPoint(), QPoint( 1, 2));
    QCOMPARE( rd.type().e, Arn::DataType::Variant);

    bool  isOk = false;
    it = uint( 4000000000u);
    QCOMPARE( rd.toUInt( &isOk), uint( 4000000000u));
    QVERIFY( isOk);
    it = qint64( -5000000000LL);
    QCOMPARE( rd.toInt64( &isOk), qint64( -5000000000LL));
    QVERIFY( isOk);
    it = quint64( 18000000000000000000ULL);
    QCOMPARE( rd.toUInt64( &isOk), quint64( 18000000000000000000ULL));
    QVERIFY( isOk);

    it.setValue( true);
    QCOMPARE( rd.toBool(), true);
    it.toggleBool();
    QCOMPARE( rd.toBool(), false);
    it.toggleBool();
    QCOMPARE( rd.toBool(), true);

    it = "abc";
    isOk = true;
    rd.toDouble( &isOk);
    QVERIFY( !isOk);
    isOk = true;
    rd.toInt( &isOk);
    QVERIFY( !isOk);

    //// Copy value from other item
    ArnItem  other("/ut/item/types/other");
    other = 77;
    it.setValue( other);
    QCOMPARE( rd.toInt(), 77);

    //// Export and import keeps the type
    it = QVariant( QPoint( 3, 4));
    QByteArray  exp = it.arnExport();
    ArnItem  imp("/ut/item/types/imp");
    imp.arnImport( exp);
    QCOMPARE( imp.toVariant().toPoint(), QPoint( 3, 4));
}


//// Every changed() overload gets the new value
void  UtItem::testChangedSignals()
{
    ArnItem  src("/ut/item/sig/v");
    ArnItem  dst("/ut/item/sig/v");
    src.setIgnoreSameValue( false);
    QSignalSpy  spyVoid( &dst, SIGNAL(changed()));
    QSignalSpy  spyInt( &dst, SIGNAL(changed(int)));
    QSignalSpy  spyBool( &dst, SIGNAL(changed(bool)));
    QSignalSpy  spyStr( &dst, SIGNAL(changed(QString)));
    QSignalSpy  spyBa( &dst, SIGNAL(changed(QByteArray)));
    QSignalSpy  spyVar( &dst, SIGNAL(changed(QVariant)));
#if defined( ARNREAL_FLOAT)
    QSignalSpy  spyReal( &dst, SIGNAL(changed(float)));
#else
    QSignalSpy  spyReal( &dst, SIGNAL(changed(double)));
#endif

    src = 7;
    QTRY_COMPARE_WITH_TIMEOUT( spyVoid.count(), 1, 1000);
    QCOMPARE( spyInt.count(), 1);
    QCOMPARE( spyInt.at(0).at(0).toInt(), 7);
    QCOMPARE( spyReal.at(0).at(0).toDouble(), 7.0);
    QCOMPARE( spyBool.at(0).at(0).toBool(), true);
    QCOMPARE( spyStr.at(0).at(0).toString(), QString("7"));
    QCOMPARE( spyBa.at(0).at(0).toByteArray(), QByteArray("7"));
    QCOMPARE( spyVar.count(), 1);
    QCOMPARE( spyVar.at(0).at(0).value<QVariant>().toInt(), 7);

    src = 0;
    QTRY_COMPARE_WITH_TIMEOUT( spyBool.count(), 2, 1000);
    QCOMPARE( spyBool.at(1).at(0).toBool(), false);
}


//// changed(QVariant) alone (no other changed() connected) must also be emitted
void  UtItem::testChangedVariantOnly()
{
    ArnItem  src("/ut/item/sigvar/v");
    ArnItem  dst("/ut/item/sigvar/v");
    QSignalSpy  spyVar( &dst, SIGNAL(changed(QVariant)));
    src = 5;
    QTest::qWait( 50);
    QCOMPARE( spyVar.count(), 1);
}


//// IgnoreSameValue on the writer and BlockEcho on the writer item
void  UtItem::testIgnoreSameAndEcho()
{
    ArnItem  src("/ut/item/same/v");
    ArnItem  dst("/ut/item/same/v");
    QSignalSpy  spy( &dst, SIGNAL(changed(int)));
    QSignalSpy  spySrc( &src, SIGNAL(changed(int)));

    src.setIgnoreSameValue( true);
    QVERIFY( src.isIgnoreSameValue());
    src = 3;
    src = 3;
    QTest::qWait( 30);
    QCOMPARE( spy.count(), 1);
    QCOMPARE( spySrc.count(), 1);  // Echo to own item

    src.setIgnoreSameValue( false);
    src = 3;
    QTest::qWait( 30);
    QCOMPARE( spy.count(), 2);

    //// Per call override of IgnoreSame
    src.setValue( 3, Arn::SameValue::Ignore);
    QTest::qWait( 30);
    QCOMPARE( spy.count(), 2);

    //// BlockEcho: the writer item gets no signal, others do
    src.setBlockEcho( true);
    int  nSrc = spySrc.count();
    src = 4;
    QTest::qWait( 30);
    QCOMPARE( spy.count(), 3);
    QCOMPARE( spySrc.count(), nSrc);
    dst = 5;  // Change from another item still reaches src
    QTest::qWait( 30);
    QCOMPARE( spySrc.count(), nSrc + 1);
}


//// setDelay merges fast changes into one signal with the last value
void  UtItem::testDelay()
{
    ArnItem  src("/ut/item/delay/v");
    ArnItem  dst("/ut/item/delay/v");
    src.setIgnoreSameValue( false);
    dst.setDelay( 100);
    QCOMPARE( dst.delay(), 100);
    QSignalSpy  spy( &dst, SIGNAL(changed(int)));

    src = 1;
    src = 2;
    src = 3;
    QVERIFY( dst.isDelayPending());
    QCOMPARE( spy.count(), 0);
    QTRY_COMPARE_WITH_TIMEOUT( spy.count(), 1, 1000);
    QCOMPARE( spy.at(0).at(0).toInt(), 3);
    QVERIFY( !dst.isDelayPending());

    //// bypassDelayPending emits at once
    src = 4;
    QVERIFY( dst.isDelayPending());
    dst.bypassDelayPending();
    QCOMPARE( spy.count(), 2);
    QCOMPARE( spy.at(1).at(0).toInt(), 4);
    QVERIFY( !dst.isDelayPending());
}


//// Mode set via one item is seen (with modeChanged) by the others on the same object
void  UtItem::testModes()
{
    ArnItem  a("/ut/item/mode/v");
    ArnItem  b("/ut/item/mode/v");
    QSignalSpy  spy( &b, SIGNAL(modeChanged(Arn::ObjectMode)));

    QVERIFY( !b.isSaveMode());
    a.setSaveMode();
    QTRY_VERIFY_WITH_TIMEOUT( b.isSaveMode(), 1000);
    QTRY_VERIFY_WITH_TIMEOUT( spy.count() >= 1, 1000);

    QVERIFY( !b.isBiDirMode());
    a.setBiDirMode();
    QTRY_VERIFY_WITH_TIMEOUT( b.isBiDirMode(), 1000);
    QVERIFY( !b.isPipeMode());

    a.setPipeMode();
    QTRY_VERIFY_WITH_TIMEOUT( b.isPipeMode(), 1000);
    QVERIFY( b.getMode().is( Arn::ObjectMode::Pipe));
    QVERIFY( b.getMode().is( Arn::ObjectMode::BiDir));
    QVERIFY( b.getMode().is( Arn::ObjectMode::Save));

    //// Master is a sync mode set before open
    ArnItem  m;
    m.setMaster();
    QVERIFY( m.open("/ut/item/mode/master"));
    QVERIFY( m.isMaster());
    QVERIFY( m.syncMode().is( Arn::ObjectSyncMode::Master));
    ArnItem  m2("/ut/item/mode/master");
    QVERIFY( m2.isMaster());  // Sync mode is on the object
}


//// A template gives its modes to items created from it, a non template is refused
void  UtItem::testTemplate()
{
    ArnItem  tmpl;
    tmpl.setTemplate();
    QVERIFY( tmpl.isTemplate());
    tmpl.setMaster();
    tmpl.addMode( Arn::ObjectMode::Save);

    ArnItem  it( tmpl, "/ut/item/tmpl/v");
    QVERIFY( it.isOpen());
    QVERIFY( it.isMaster());
    QVERIFY( it.isSaveMode());
    QVERIFY( !it.isTemplate());

    UtErrCatch  err;
    ArnItem  notTmpl;
    ArnItem  bad( notTmpl, "/ut/item/tmpl/bad");
    QVERIFY( !bad.isOpen());
    QCOMPARE( err.count( ArnError::CreateError), 1);
}


//// BiDir: normally write goes to the twin, Uncrossed reads and writes the same object
void  UtItem::testUncrossed()
{
    ArnItem  req("/ut/item/unc/v");
    req.setBiDirMode();
    ArnItem  pv("/ut/item/unc/v!");
    req.setIgnoreSameValue( false);
    pv.setIgnoreSameValue( false);

    req = 1;
    QCOMPARE( pv.toInt(), 1);
    QCOMPARE( req.toInt(), 0);
    pv = 2;
    QCOMPARE( req.toInt(), 2);
    QVERIFY( !req.isUncrossed());

    req.setUncrossed();
    QVERIFY( req.isUncrossed());
    req = 5;
    QCOMPARE( req.toInt(), 5);
    QCOMPARE( pv.toInt(), 1);  // Twin not changed

    //// Uncrossed has no effect on a non BiDir item (always true)
    ArnItem  normal("/ut/item/unc/normal");
    QVERIFY( normal.isUncrossed());
}


//// openUuid, openUuidPipe and openFolder
void  UtItem::testOpenVariants()
{
    ArnItem  u1, u2;
    QVERIFY( u1.openUuid("/ut/item/uuid/p"));
    QVERIFY( u2.openUuid("/ut/item/uuid/p"));
    QVERIFY( u1.path() != u2.path());
    QVERIFY( u1.path().startsWith("/ut/item/uuid/p{"));

    ArnItem  up;
    QVERIFY( up.openUuidPipe("/ut/item/uuid/pipe!"));
    QVERIFY( up.isPipeMode());
    QVERIFY( up.isProvider());
    QVERIFY( up.path().endsWith("}!"));

    ArnItem  f;
    QVERIFY( f.openFolder("/ut/item/fold"));
    QVERIFY( f.isFolder());
    QCOMPARE( f.path(), QString("/ut/item/fold/"));
    QVERIFY( ArnM::isFolder("/ut/item/fold/"));

    //// Path and name formats
    ArnItem  v("/ut/item/fold/name");
    QCOMPARE( v.path(), QString("/ut/item/fold/name"));
    QCOMPARE( v.path( Arn::NameF::Relative), QString("ut/item/fold/name"));
    QVERIFY( v.itemId() != f.itemId());
    QVERIFY( v.linkId() != f.linkId());
    ArnItem  v2("/ut/item/fold/name");
    QCOMPARE( v2.linkId(), v.linkId());
    QVERIFY( v2.itemId() != v.itemId());
}


//// A folder item tells about created leaves and mode changes below it
void  UtItem::testFolderSignals()
{
    ArnItem  f;
    QVERIFY( f.openFolder("/ut/item/fsig/"));
    QSignalSpy  spyCreated( &f, SIGNAL(arnItemCreated(QString)));
    QSignalSpy  spyMode( &f, SIGNAL(arnModeChanged(QString,uint,Arn::ObjectMode)));

    ArnM::setValue("/ut/item/fsig/sub/leaf", 1);
    QTRY_COMPARE_WITH_TIMEOUT( spyCreated.count(), 1, 1000);
    QCOMPARE( spyCreated.at(0).at(0).toString(), QString("/ut/item/fsig/sub/leaf"));

    ArnItem  leaf("/ut/item/fsig/sub/leaf");
    QTest::qWait( 20);
    QCOMPARE( spyCreated.count(), 1);  // Existing, not created again
    leaf.setPipeMode();  // Also creates the twin "leaf!", it gets mode events too
    QTRY_VERIFY_WITH_TIMEOUT( spyMode.count() >= 1, 1000);
    bool  found = false;  // Mode arg not checked, Qt5 QSignalSpy can't store unregistered types
    for (int i = 0; i < spyMode.count(); ++i) {
        const QList<QVariant>&  args = spyMode.at(i);
        if ((args.at(0).toString() == "/ut/item/fsig/sub/leaf") && (args.at(1).toUInt() == leaf.linkId()))
            found = true;
    }
    QVERIFY( found);
    QVERIFY( leaf.isPipeMode());
}


//// setBits, addValue and the atomic op provider flag
void  UtItem::testAtomicOps()
{
    ArnItem  a("/ut/item/atom/v");
    ArnItem  b("/ut/item/atom/v");
    a = 0x0F;
    b.setBits( 0x3C, 0x30);
    QCOMPARE( a.toInt(), 0x33);
    b.addValue( 5);
    QCOMPARE( a.toInt(), 0x38);
    b.addValue( -0x38);
    QCOMPARE( a.toInt(), 0);
    a = ARNREAL( 1.5);
    b.addValue( ARNREAL( 0.25));
    QCOMPARE( a.toReal(), ARNREAL( 1.75));

    QVERIFY( !ArnM::isAtomicOpProvider("/ut/item/atom/pv!"));
    ArnM::setAtomicOpProvider("/ut/item/atom/pv!");
    QVERIFY( ArnM::isAtomicOpProvider("/ut/item/atom/pv!"));

    //// M15: a new link is never provider, also in the memory of a deleted provider link
    const QString  reuse = "/ut/item/atom/reuse/";
    ArnItem  folder;
    QVERIFY( folder.openFolder( reuse));  // Kept, only leaves are created and deleted
    for (int i = 0; i < 20; ++i) {
        ArnM::setAtomicOpProvider( reuse + "p");
        QVERIFY( ArnM::isAtomicOpProvider( reuse + "p"));
        ArnM::destroyLink( reuse + "p");  // Deleted at once (main thread, no reference)
        QVERIFY( !ArnM::exist( reuse + "p"));
        QString  newPath = reuse + "n" + QString::number( i);
        ArnM::setValue( newPath, 1);
        QVERIFY2( !ArnM::isAtomicOpProvider( newPath), qPrintable( newPath));
    }
}


//// setAtomicOpProvider() before open is kept and set on the link at open (as QML properties do)
void  UtItem::testAtomicOpProviderBeforeOpen()
{
    const QString  path = "/ut/item/atomBefore/pv";
    ArnItem  it;
    QVERIFY( !it.isAtomicOpProvider());
    it.setAtomicOpProvider();
    QVERIFY( it.isAtomicOpProvider());  // Requested, not open yet
    QVERIFY( !ArnM::exist( path));
    QVERIFY( it.open( path));
    QVERIFY( ArnM::isAtomicOpProvider( path));
    QVERIFY( it.isAtomicOpProvider());
}


//// destroyLink closes all items with arnLinkDestroyed, a closed item is a null device
void  UtItem::testDestroy()
{
    ArnItem  a("/ut/item/destr/sub/v");
    ArnItem  b("/ut/item/destr/sub/v");
    ArnItem  other("/ut/item/destr/keep");
    QSignalSpy  spyA( &a, SIGNAL(arnLinkDestroyed()));
    QSignalSpy  spyB( &b, SIGNAL(arnLinkDestroyed()));
    a = 1;

    ArnM::destroyLink("/ut/item/destr/sub/");
    QTRY_COMPARE_WITH_TIMEOUT( spyA.count(), 1, 1000);
    QCOMPARE( spyB.count(), 1);
    QVERIFY( !a.isOpen());
    QVERIFY( !ArnM::exist("/ut/item/destr/sub/v"));
    QVERIFY( !ArnM::exist("/ut/item/destr/sub/"));
    QVERIFY( ArnM::exist("/ut/item/destr/keep"));
    QVERIFY( other.isOpen());

    a = 5;  // Ok on a closed item, thrown away
    QVERIFY( !ArnM::exist("/ut/item/destr/sub/v"));

    //// Destroy via an item
    ArnItem  c("/ut/item/destr/c");
    QSignalSpy  spyC( &c, SIGNAL(arnLinkDestroyed()));
    c.destroyLink();
    QTRY_COMPARE_WITH_TIMEOUT( spyC.count(), 1, 1000);
    QVERIFY( !ArnM::exist("/ut/item/destr/c"));
}


//// Pipe pair: every value is passed (no ignore same), both directions
void  UtItem::testPipePair()
{
    ArnPipe  pv;
    ArnPipe  req;
    QVERIFY( pv.open("/ut/item/pipe/p!"));
    QVERIFY( req.open("/ut/item/pipe/p"));
    ArnItem  chk("/ut/item/pipe/p");
    QVERIFY( chk.isPipeMode());  // ArnPipe sets pipe mode on the object
    QList<QByteArray>  pvGot, reqGot;
    connect( &pv, QOverload<const QByteArray&>::of( &ArnPipe::changed), this,
             [&pvGot]( const QByteArray& v) { pvGot += v; });
    connect( &req, QOverload<const QByteArray&>::of( &ArnPipe::changed), this,
             [&reqGot]( const QByteArray& v) { reqGot += v; });

    req = QByteArray("a");
    req = QByteArray("a");
    req = QByteArray("b");
    QTRY_COMPARE_WITH_TIMEOUT( pvGot.size(), 3, 1000);
    QCOMPARE( pvGot, QList<QByteArray>() << "a" << "a" << "b");
    QVERIFY( reqGot.isEmpty());  // No echo of own sends

    pv = QByteArray("reply");
    QTRY_COMPARE_WITH_TIMEOUT( reqGot.size(), 1, 1000);
    QCOMPARE( reqGot.at(0), QByteArray("reply"));
}


//// ArnAdaptItem callbacks for changes and link destroy
void  UtItem::testAdaptItem()
{
    UtAdaptRec::take();
    UtAdaptRec::destroyed() = 0;
    ArnAdaptItem  ad;
    QVERIFY( ad.open("/ut/item/adapt/v"));
    QVERIFY( ad.isOpen());
    ad.setChangedCallback( &UtAdaptRec::changedCB);
    ad.setLinkDestroyedCallback( &UtAdaptRec::destroyedCB);
    QCOMPARE( ad.path(), QString("/ut/item/adapt/v"));

    ArnItem  it("/ut/item/adapt/v");
    it.setIgnoreSameValue( false);
    it = 12;
    QTRY_COMPARE_WITH_TIMEOUT( UtAdaptRec::count(), 1, 1000);
    QCOMPARE( UtAdaptRec::take().at(0), QByteArray("12"));
    QCOMPARE( ad.toInt(), 12);

    ad.setValue( 34);
    QCOMPARE( it.toInt(), 34);

    int  x = 5;
    ad.setReference( &x);
    QCOMPARE( ad.reference(), static_cast<void*>( &x));

    ArnM::destroyLink("/ut/item/adapt/");
    QTRY_COMPARE_WITH_TIMEOUT( int( UtAdaptRec::destroyed()), 1, 1000);
    QVERIFY( !ad.isOpen());
}


//// ArnAdaptItem used from a non main thread
void  UtItem::testAdaptItemThread()
{
    UtAdaptRec::take();
    ArnItem  it("/ut/item/adaptth/v");
    it.setIgnoreSameValue( false);
    QSignalSpy  spy( &it, SIGNAL(changed(int)));

    int  readBack = -1;
    bool  isOpen = false;
    utRunInThread( [&]() {
        ArnAdaptItem  ad;
        isOpen = ad.open("/ut/item/adaptth/v");
        ad.setChangedCallback( &UtAdaptRec::changedCB);
        ad.setValue( 99);
        readBack = ad.toInt();
    });
    QVERIFY( isOpen);
    QCOMPARE( readBack, 99);
    QTRY_COMPARE_WITH_TIMEOUT( spy.count(), 1, 1000);
    QCOMPARE( spy.at(0).at(0).toInt(), 99);
    QCOMPARE( it.toInt(), 99);
}


//// ArnAdaptItem in pipe mode: callback value is the plain value (no export code byte)
void  UtItem::testAdaptItemPipe()
{
    UtAdaptRec::take();
    ArnAdaptItem  ad;  // Opened first, the link is created threaded
    QVERIFY( ad.open("/ut/item/adaptpipe/p"));
    ad.setPipeMode();
    ad.setChangedCallback( &UtAdaptRec::changedCB);

    ArnPipe  pv;
    QVERIFY( pv.open("/ut/item/adaptpipe/p!"));
    pv = QByteArray("12");
    pv = QByteArray("ab");
    QTRY_COMPARE_WITH_TIMEOUT( UtAdaptRec::count(), 2, 1000);
    QCOMPARE( UtAdaptRec::take(), QList<QByteArray>() << "12" << "ab");
}


//// ArnAdaptItem value API: all setters, operators and conversions, info and import/export
void  UtItem::testAdaptItemApi()
{
    const QString  path = "/ut/item/adaptApi/v";
    ArnAdaptItem  ad;
    QVERIFY( ad.open( path));
    ad.setIgnoreSameValue( false);
    QVERIFY( !ad.isIgnoreSameValue());
    QCOMPARE( ad.name( Arn::NameF()), QString("v"));
    QVERIFY( ad.itemId() > 0);
    QVERIFY( ad.linkId() > 0);
    QVERIFY( ad.refCount() >= 1);
    QVERIFY( !ad.isFolder());
    QVERIFY( !ad.isProvider());
    QVERIFY( ad.thread() == QThread::currentThread());
    ad.mutex().lock();  // Recursive, the item can still be used
    ad.setValue( 1);
    ad.mutex().unlock();

    ad.setValue( 7);
    QCOMPARE( ad.toInt(), 7);
    QCOMPARE( ad.type().e, Arn::DataType::Int);
    ad.setValue( ARNREAL( 2.5));
    QCOMPARE( ad.toReal(), ARNREAL( 2.5));
    QCOMPARE( ad.toDouble(), 2.5);
    ad.setValue( true);
    QVERIFY( ad.toBool());
    ad.setValue( QString("text"));
    QCOMPARE( ad.toString(), QString("text"));
    ad.setValue( QByteArray("bytes"));
    QCOMPARE( ad.toByteArray(), QByteArray("bytes"));
    ad.setValue( QVariant( QPoint( 1, 2)));
    QCOMPARE( ad.toVariant().toPoint(), QPoint( 1, 2));
    ad.setValue( "chars");
    QCOMPARE( ad.toString(), QString("chars"));
    ad.setValue( uint( 4000000000u));
    QCOMPARE( ad.toUInt(), uint( 4000000000u));
    ad.setValue( qint64( -5000000000LL));
    QCOMPARE( ad.toInt64(), qint64( -5000000000LL));
    ad.setValue( quint64( 9000000000ULL));
    QCOMPARE( ad.toUInt64(), quint64( 9000000000ULL));

    ad = 3;                       QCOMPARE( ad.toInt(), 3);
    ad += 4;                      QCOMPARE( ad.toInt(), 7);
    ad = ARNREAL( 1.25);          QCOMPARE( ad.toReal(), ARNREAL( 1.25));
    ad += ARNREAL( 0.5);          QCOMPARE( ad.toReal(), ARNREAL( 1.75));
    ad = QString("s");            QCOMPARE( ad.toString(), QString("s"));
    ad = QByteArray("b");         QCOMPARE( ad.toByteArray(), QByteArray("b"));
    ad = QVariant( 42);           QCOMPARE( ad.toInt(), 42);
    ad = "c";                     QCOMPARE( ad.toString(), QString("c"));
    ad = uint( 5);                QCOMPARE( ad.toUInt(), uint( 5));
    ad = qint64( 6);              QCOMPARE( ad.toInt64(), qint64( 6));
    ad = quint64( 8);             QCOMPARE( ad.toUInt64(), quint64( 8));
    ad.setValue( 0x0f);
    ad.setBits( 0xf0, 0x20);      QCOMPARE( ad.toInt(), 0x2f);
    ad.addValue( 1);              QCOMPARE( ad.toInt(), 0x30);
    ad.addValue( ARNREAL( 0.5));  QCOMPARE( ad.toReal(), ARNREAL( 48.5));

    ArnAdaptItem  other;
    QVERIFY( other.open("/ut/item/adaptApi/o"));
    other = 99;
    ad = other;                   QCOMPARE( ad.toInt(), 99);
    other = 98;
    ad.setValue( other);          QCOMPARE( ad.toInt(), 98);

    QByteArray  exported = ad.arnExport();
    ad = 0;
    ad.arnImport( exported);
    QCOMPARE( ad.toInt(), 98);

    //// Copy: same link, callbacks copied
    ad.setChangedCallback( &UtAdaptRec::changedCB);
    ad.setLinkDestroyedCallback( &UtAdaptRec::destroyedCB);
    ArnAdaptItem  copy( ad);
    QVERIFY( copy.isOpen());
    QCOMPARE( copy.path(), ad.path());
    QVERIFY( copy.ChangedCallback() == &UtAdaptRec::changedCB);
    QVERIFY( copy.linkDestroyedCallback() == &UtAdaptRec::destroyedCB);
    QVERIFY( !copy.arnEventCallback());

    copy.close();
    QVERIFY( !copy.isOpen());
    ad.destroyLink();
    QVERIFY( !ArnM::exist( path));
}


static QList<int>  utAdaptEvIdx;
static void  utAdaptEvCB( QEvent* ev, int evIdx)  { Q_UNUSED(ev)  utAdaptEvIdx += evIdx; }

//// ArnAdaptItem modes, reference and uncrossed, the event callback gets the ArnEvents
void  UtItem::testAdaptItemModesAndEvents()
{
    utAdaptEvIdx.clear();
    ArnAdaptItem  ad;
    ad.setArnEventCallback( &utAdaptEvCB);
    QVERIFY( ad.arnEventCallback() == &utAdaptEvCB);
    ad.addMode( Arn::ObjectMode::Save);
    QVERIFY( ad.open("/ut/item/adaptMode/v"));
    QVERIFY( ad.isSaveMode());
    QVERIFY( ad.getMode().is( Arn::ObjectMode::Save));
    ad.setMaster();
    QVERIFY( ad.isMaster());
    QVERIFY( ad.syncMode().is( Arn::ObjectSyncMode::Master));
    ad.setAutoDestroy();
    QVERIFY( ad.isAutoDestroy());
    ad.setBiDirMode();
    QVERIFY( ad.isBiDirMode());
    QVERIFY( ArnM::exist("/ut/item/adaptMode/v!"));
    ad.setUncrossed();
    QVERIFY( ad.isUncrossed());
    ad.setUncrossed( false);

    ArnItem  other("/ut/item/adaptMode/v");
    other.setPipeMode();  // Mode change event to the adapt item: pipe mode never ignores same value
    QTRY_VERIFY_WITH_TIMEOUT( ad.isPipeMode(), 1000);
    QVERIFY( !ad.isIgnoreSameValue());
    ArnItem  prov("/ut/item/adaptMode/v!");  // Bidir: the provider side writes to the value
    prov = 5;
    QTRY_VERIFY_WITH_TIMEOUT( utAdaptEvIdx.contains( ArnEvent::Idx::ValueChange), 1000);
    QVERIFY( utAdaptEvIdx.contains( ArnEvent::Idx::ModeChange));

    ArnAdaptItem  pipe;
    pipe.setPipeMode();
    QVERIFY( pipe.open("/ut/item/adaptMode/p"));
    QVERIFY( pipe.isPipeMode());
    ArnAdaptItem  folder;
    QVERIFY( folder.open("/ut/item/adaptMode/"));
    QVERIFY( folder.isFolder());
}


//// ArnM value access by path
void  UtItem::testArnMValues()
{
    ArnM::setValue("/ut/item/arnm/i", 17);
    ArnM::setValue("/ut/item/arnm/r", ARNREAL( 0.5));
    ArnM::setValue("/ut/item/arnm/s", QString::fromUtf8("\xC3\xA5"));
    ArnM::setValue("/ut/item/arnm/b", QByteArray("bytes"));
    ArnM::setValue("/ut/item/arnm/c", "chars");
    ArnM::setValue("/ut/item/arnm/v", QVariant( QPoint( 5, 6)));

    QCOMPARE( ArnM::valueInt("/ut/item/arnm/i"), 17);
    QCOMPARE( ArnM::valueString("/ut/item/arnm/i"), QString("17"));
    QCOMPARE( ArnM::valueReal("/ut/item/arnm/r"), ARNREAL( 0.5));
    QCOMPARE( ArnM::valueDouble("/ut/item/arnm/r"), 0.5);
    QCOMPARE( ArnM::valueString("/ut/item/arnm/s"), QString::fromUtf8("\xC3\xA5"));
    QCOMPARE( ArnM::valueByteArray("/ut/item/arnm/b"), QByteArray("bytes"));
    QCOMPARE( ArnM::valueString("/ut/item/arnm/c"), QString("chars"));
    QCOMPARE( ArnM::valueVariant("/ut/item/arnm/v").toPoint(), QPoint( 5, 6));

    //// Missing paths give default values, reading creates the object (CreateAllowed)
    QCOMPARE( ArnM::valueInt("/ut/item/arnm/none"), 0);
    QVERIFY( ArnM::valueString("/ut/item/arnm/none2").isEmpty());
    QVERIFY( ArnM::exist("/ut/item/arnm/none"));

    //// Default ignore same value is used by new items
    bool  oldDef = ArnM::defaultIgnoreSameValue();
    ArnM::setDefaultIgnoreSameValue( false);
    ArnItem  i1("/ut/item/arnm/i");
    QVERIFY( !i1.isIgnoreSameValue());
    ArnM::setDefaultIgnoreSameValue( true);
    ArnItem  i2("/ut/item/arnm/i");
    QVERIFY( i2.isIgnoreSameValue());
    ArnM::setDefaultIgnoreSameValue( oldDef);

    //// Thread checks
    QVERIFY( ArnM::isMainThread());
    bool  inThreadMain = true;
    utRunInThread( [&]() { inThreadMain = ArnM::isMainThread(); });
    QVERIFY( !inThreadMain);
}


//// Default ignore same value also affects existing items without own setting
void  UtItem::testDefaultIgnoreSameLive()
{
    bool  oldDef = ArnBasicItem::defaultIgnoreSameValue();
    ArnBasicItem::setDefaultIgnoreSameValue( false);
    ArnItem  a("/ut/item/igndef/a");
    ArnItem  b("/ut/item/igndef/b");
    b.setIgnoreSameValue( false);  // Own setting
    QSignalSpy  spyA( &a, SIGNAL(changed(int)));
    QSignalSpy  spyB( &b, SIGNAL(changed(int)));
    a = 3;
    b = 3;
    QTest::qWait( 30);
    QCOMPARE( spyA.count(), 1);
    QCOMPARE( spyB.count(), 1);

    //// Default set after items are created
    ArnBasicItem::setDefaultIgnoreSameValue( true);
    QVERIFY( a.isIgnoreSameValue());
    QVERIFY( !b.isIgnoreSameValue());
    a = 3;
    b = 3;
    QTest::qWait( 30);
    QCOMPARE( spyA.count(), 1);  // Ignored by default
    QCOMPARE( spyB.count(), 2);  // Own setting

    //// Via ArnM, same setting
    ArnM::setDefaultIgnoreSameValue( false);
    QVERIFY( !ArnBasicItem::defaultIgnoreSameValue());
    QVERIFY( !ArnM::defaultIgnoreSameValue());
    QVERIFY( !a.isIgnoreSameValue());
    a = 3;
    QTest::qWait( 30);
    QCOMPARE( spyA.count(), 2);
    ArnM::setDefaultIgnoreSameValue( true);
    QVERIFY( ArnBasicItem::defaultIgnoreSameValue());
    QVERIFY( ArnM::defaultIgnoreSameValue());

    //// Pipe mode never ignores same value, also not by default
    ArnItem  p("/ut/item/igndef/pipe");
    QVERIFY( p.isIgnoreSameValue());
    p.setPipeMode();
    QVERIFY( !p.isIgnoreSameValue());

    //// Copy keeps own setting or follow of default
    ArnBasicItem  ba;
    ba.open("/ut/item/igndef/ba");
    ArnBasicItem  bb;
    bb.open("/ut/item/igndef/bb");
    bb.setIgnoreSameValue( false);
    ArnBasicItem  copyA( ba);
    ArnBasicItem  copyB( bb);
    QVERIFY( copyA.isIgnoreSameValue());
    QVERIFY( !copyB.isIgnoreSameValue());
    ArnBasicItem::setDefaultIgnoreSameValue( false);
    QVERIFY( !copyA.isIgnoreSameValue());
    QVERIFY( !copyB.isIgnoreSameValue());

    ArnBasicItem::setDefaultIgnoreSameValue( oldDef);
}


//// exist, isFolder, isLeaf and items
void  UtItem::testArnMTree()
{
    ArnM::setValue("/ut/item/tree/a", 1);
    ArnM::setValue("/ut/item/tree/sub/b", 2);
    ArnM::setValue("/ut/item/tree/@/c", 3);

    QVERIFY( ArnM::exist("/ut/item/tree/"));
    QVERIFY( ArnM::exist("/ut/item/tree/a"));
    QVERIFY( !ArnM::exist("/ut/item/tree/x"));
    QVERIFY( ArnM::isFolder("/ut/item/tree/sub/"));
    QVERIFY( !ArnM::isFolder("/ut/item/tree/a"));
    QVERIFY( ArnM::isLeaf("/ut/item/tree/a"));
    QVERIFY( !ArnM::isLeaf("/ut/item/tree/sub/"));

    QStringList  items = ArnM::items("/ut/item/tree/");
    items.sort();
    QCOMPARE( items, QStringList() << "@/" << "a" << "sub/");
    QVERIFY( ArnM::items("/ut/item/tree/none/").isEmpty());

    QVERIFY( !ArnM::info().isEmpty());
}


//// saveToFile and loadFromFile, text and binary
void  UtItem::testArnMFile()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    QString  txtFile = tmp.path() + "/t.txt";
    QString  binFile = tmp.path() + "/b.bin";

    ArnM::setValue("/ut/item/file/t", QString::fromUtf8("rad1\n\xC3\xA5\xC3\xA4\xC3\xB6"));
    QVERIFY( ArnM::saveToFile("/ut/item/file/t", txtFile, Arn::Coding::Text));
    QFile  f( txtFile);
    QVERIFY( f.open( QIODevice::ReadOnly));
    QVERIFY( f.readAll().startsWith("rad1"));
    f.close();
    QVERIFY( ArnM::loadFromFile("/ut/item/file/t2", txtFile, Arn::Coding::Text));
    QCOMPARE( ArnM::valueString("/ut/item/file/t2"), QString::fromUtf8("rad1\n\xC3\xA5\xC3\xA4\xC3\xB6"));

    QByteArray  bin( "\x00\x01\r\n\xFF", 5);
    ArnM::setValue("/ut/item/file/b", bin);
    QVERIFY( ArnM::saveToFile("/ut/item/file/b", binFile, Arn::Coding::Binary));
    QCOMPARE( QFileInfo( binFile).size(), qint64( 5));
    QVERIFY( ArnM::loadFromFile("/ut/item/file/b2", binFile, Arn::Coding::Binary));
    QCOMPARE( ArnM::valueByteArray("/ut/item/file/b2"), bin);

    QVERIFY( !ArnM::loadFromFile("/ut/item/file/x", tmp.path() + "/missing", Arn::Coding::Binary));
    QVERIFY( !ArnM::exist("/ut/item/file/x"));
    QVERIFY( !ArnM::saveToFile("/ut/item/file/t", tmp.path() + "/nodir/f", Arn::Coding::Binary));

    //// loadFromDirRoot maps the Arn path to a file below the dir root
    QDir().mkpath( tmp.path() + "/ut/item/file");
    QFile  dr( tmp.path() + "/ut/item/file/dr");
    QVERIFY( dr.open( QIODevice::WriteOnly));
    dr.write("dirroot");
    dr.close();
    QVERIFY( ArnM::loadFromDirRoot("/ut/item/file/dr", QDir( tmp.path()), Arn::Coding::Binary));
    QCOMPARE( ArnM::valueByteArray("/ut/item/file/dr"), QByteArray("dirroot"));
}


//// errorLog gives errorLogSig with text, code and reference
void  UtItem::testArnMErrorLog()
{
    UtErrCatch  err;
    int  ref = 0;
    void*  gotRef = nullptr;
    connect( &ArnM::instance(), &ArnM::errorLogSig, this,
             [&gotRef]( const QString&, uint, void* r) { gotRef = r; });
    ArnM::errorLog("ut test error", ArnError::NotFound, &ref);
    QCOMPARE( err.count( ArnError::NotFound), 1);
    QVERIFY( err.contains("ut test error"));
    QCOMPARE( gotRef, static_cast<void*>( &ref));
    disconnect( &ArnM::instance(), &ArnM::errorLogSig, this, nullptr);
}


//// Events still pending for an item in another thread when it is deleted or reopened.
/// The pending event chain must let these events go without touching the item or each other.
void  UtItem::testPendingEventsOfDeletedItem()
{
    const QString  path = "/ut/item/pend/v";
    QSemaphore  ready, go;
    QAtomicInt  got42;
    QThread*  worker = QThread::create( [&]() {
        auto  spin = []( int ms) {
            QElapsedTimer  t;
            t.start();
            while (t.elapsed() < ms)
                QCoreApplication::processEvents( QEventLoop::AllEvents, 10);
        };
        //// Part 1: delete the item with pending events (deleted by ~QObject after the item data)
        ArnItem*  it = new ArnItem( path);
        it->setIgnoreSameValue( false);
        QObject::connect( it, QOverload<int>::of( &ArnItem::changed), [](int) {});
        ready.release();
        go.acquire();  // Main has posted events to this item
        delete it;
        spin( 50);

        //// Part 2: reopen with pending events, then delete with a pending event
        ArnItem*  it2 = new ArnItem( path);
        it2->setIgnoreSameValue( false);
        QObject::connect( it2, QOverload<int>::of( &ArnItem::changed), [&got42]( int v) {
            if (v == 42)  got42 = 1;
        });
        ready.release();
        go.acquire();  // Main has posted events
        it2->open( path);  // Close (inhibit the pending events) and open again
        ready.release();
        go.acquire();  // Main has set 42
        QElapsedTimer  t;
        t.start();
        while (!got42.loadAcquire() && (t.elapsed() < 3000))
            spin( 10);
        ready.release();
        go.acquire();  // Main has posted one more event
        delete it2;
        spin( 50);
    });
    worker->start();

    bool  isReady = false;  // QTRY evaluates again at the end, keep the acquired state
    QTRY_VERIFY_WITH_TIMEOUT( isReady || (isReady = ready.tryAcquire()), 3000);  // Main loop runs (worker opens via main)
    for (int i = 1; i <= 3; ++i)  ArnM::setValue( path, i);
    go.release();

    isReady = false;
    QTRY_VERIFY_WITH_TIMEOUT( isReady || (isReady = ready.tryAcquire()), 3000);
    for (int i = 4; i <= 5; ++i)  ArnM::setValue( path, i);
    go.release();

    isReady = false;
    QTRY_VERIFY_WITH_TIMEOUT( isReady || (isReady = ready.tryAcquire()), 3000);
    ArnM::setValue( path, 42);
    go.release();

    isReady = false;
    QTRY_VERIFY_WITH_TIMEOUT( isReady || (isReady = ready.tryAcquire()), 5000);
    ArnM::setValue( path, 43);
    go.release();

    QTRY_VERIFY_WITH_TIMEOUT( worker->isFinished(), 5000);
    delete worker;
    QVERIFY( got42.loadAcquire());  // The reopened item still gets its events
}


//// M14: events posted before close (inhibited) don't emit changed(), also after a reopen
void  UtItem::testStaleEventsOfClosedItem()
{
    const QString  pathA = "/ut/item/stale/a";
    const QString  pathB = "/ut/item/stale/b";
    ArnM::setValue( pathB, 7);
    QSemaphore  ready, go;
    QAtomicInt  staleClosed, staleReopen, got8;
    QThread*  worker = QThread::create( [&]() {
        auto  spin = []( int ms) {
            QElapsedTimer  t;
            t.start();
            while (t.elapsed() < ms)
                QCoreApplication::processEvents( QEventLoop::AllEvents, 10);
        };
        QAtomicInt  stale;
        ArnItem*  it = new ArnItem( pathA);
        it->setIgnoreSameValue( false);
        QObject::connect( it, QOverload<int>::of( &ArnItem::changed), [&stale, &got8]( int v) {
            if (v == 8)  got8 = 1;
            else         stale.fetchAndAddRelaxed(1);
        });
        //// Part 1: close with pending events
        ready.release();
        go.acquire();  // Main has posted events
        it->close();
        spin( 50);
        staleClosed = stale.loadAcquire();

        //// Part 2: reopen on another path with a pending event
        stale = 0;
        it->open( pathA);
        ready.release();
        go.acquire();  // Main has posted an event
        it->open( pathB);  // Close (inhibit the pending event) and open other path
        spin( 50);
        staleReopen = stale.loadAcquire();
        ready.release();
        go.acquire();  // Main has set 8 on the new path
        QElapsedTimer  t;
        t.start();
        while (!got8.loadAcquire() && (t.elapsed() < 3000))
            spin( 10);
        delete it;
    });
    worker->start();

    bool  isReady = false;  // QTRY evaluates again at the end, keep the acquired state
    QTRY_VERIFY_WITH_TIMEOUT( isReady || (isReady = ready.tryAcquire()), 3000);
    ArnM::setValue( pathA, 1);
    ArnM::setValue( pathA, 2);
    go.release();

    isReady = false;
    QTRY_VERIFY_WITH_TIMEOUT( isReady || (isReady = ready.tryAcquire()), 3000);
    ArnM::setValue( pathA, 3);
    go.release();

    isReady = false;
    QTRY_VERIFY_WITH_TIMEOUT( isReady || (isReady = ready.tryAcquire()), 3000);
    ArnM::setValue( pathB, 8);
    go.release();

    QTRY_VERIFY_WITH_TIMEOUT( worker->isFinished(), 5000);
    delete worker;
    QCOMPARE( staleClosed.loadAcquire(), 0);  // No changed() after close
    QCOMPARE( staleReopen.loadAcquire(), 0);  // No changed() from the old link after reopen
    QVERIFY( got8.loadAcquire());  // The reopened item gets its own events
}


//// L10: changed(QVariant) counter starts at 0, also when the private data gets dirty memory
void  UtItem::testItemVariantSignalInit()
{
    //// The freed block is reused by the next same size allocation, new ArnItemPrivate.
    //// Another allocator may not reuse it, then this test can't catch the bug (no false fail).
    void*  mem = ::operator new( sizeof( ArnItemPrivate));
    memset( mem, 0xff, sizeof( ArnItemPrivate));  // quint16 counter 0xffff wraps to 0 at connect
    ::operator delete( mem);

    const QString  path = "/ut/item/varInit/v";
    ArnItem  item( path);
    QSignalSpy  spy( &item, SIGNAL(changed(QVariant)));
    ArnM::setValue( path, 7);
    QTRY_COMPARE_WITH_TIMEOUT( spy.count(), 1, 2000);
    QCOMPARE( spy.at(0).at(0).toInt(), 7);
}


//// L11: threaded pipe addValue(real) sends the value with full precision
void  UtItem::testPipeAddRealPrecision()
{
    const QString  path = "/ut/item/pipeReal/v";
    ArnM::setAtomicOpProvider( path + "!");  // addValue() on the plain side is done there
    ArnItem  a( path);
    a.setPipeMode();
    UtPeek::linkSetThreaded( &a);  // Threaded pipe sends the value data with the change
    ArnItem  b( path);
    QSignalSpy  spy( &b, SIGNAL(changed(QString)));

    a.addValue( ARNREAL( 1.0) / 3);  // Local update of this side, which is 0 from start
    QTRY_VERIFY_WITH_TIMEOUT( spy.count() >= 1, 2000);
    QString  last = spy.last().at(0).toString();
#if defined( ARNREAL_FLOAT)
    QVERIFY2( qAbs( last.toFloat() - 1.0f / 3) < 1e-6f, qPrintable( last));
#else
    QVERIFY2( qAbs( last.toDouble() - 1.0 / 3) < 1e-12, qPrintable( last));
#endif
}

//// L21: real text (e.g. from the net) to int is truncated as for a Real, also on a threaded pipe
void  UtItem::testTextRealToInt()
{
    ArnItem  a("/ut/item/textInt/v");
    ArnItem  rd("/ut/item/textInt/v");
    a.setIgnoreSameValue( false);

    a = QString("3.7");
    QCOMPARE( rd.toInt(), 3);
    QCOMPARE( rd.toBool(), true);
    a = QByteArray("-2.5");
    QCOMPARE( rd.toInt(), -2);
    a = QString("1e3");
    QCOMPARE( rd.toInt(), 1000);
    a = QString("1.5e-05");
    QCOMPARE( rd.toInt(), 0);
    a = QString("1e30");
    QCOMPARE( rd.toInt(), std::numeric_limits<int>::max());
    a = QString("42");
    QCOMPARE( rd.toInt(), 42);
    a = ARNREAL( 1e30);  // Real link, clamped (was an int cast out of range)
    QCOMPARE( rd.toInt(), std::numeric_limits<int>::max());
    bool  isOk = true;
    a = QString("abc");
    QCOMPARE( rd.toInt( &isOk), 0);
    QVERIFY( !isOk);

    //// Threaded pipe, the value text comes with the change signal
    const QString  path = "/ut/item/textInt/pipe";
    ArnItem  p( path);
    p.setPipeMode();
    UtPeek::linkSetThreaded( &p);
    ArnItem  prov( path + "!");  // Provider side gets the plain side writes
    UtPeek::linkSetThreaded( &prov);
    QSignalSpy  spyInt( &prov, SIGNAL(changed(int)));
    QSignalSpy  spyBool( &prov, SIGNAL(changed(bool)));
    p = ARNREAL( 3.7);
    QTRY_VERIFY_WITH_TIMEOUT( (spyInt.count() >= 1) && (spyBool.count() >= 1), 2000);
    QCOMPARE( spyInt.last().at(0).toInt(), 3);
    QCOMPARE( spyBool.last().at(0).toBool(), true);
}

//// L33: pipe and bidir mode need a twin, a folder gets neither (no twin leaf "a!")
void  UtItem::testFolderNoTwinMode()
{
    const QString  base = "/ut/item/fmode/";
    ArnItem  f;
    QVERIFY( f.openFolder( base + "a/"));
    f.setPipeMode();
    f.setBiDirMode();
    f.addMode( Arn::ObjectMode::Pipe);
    QVERIFY( !ArnM::exist( base + "a!"));
    QVERIFY( !f.isPipeMode());
    QVERIFY( !f.isBiDirMode());

    ArnItem  leaf( base + "leaf");  // A leaf still gets its twin
    leaf.setPipeMode();
    QVERIFY( ArnM::exist( base + "leaf!"));
    QVERIFY( leaf.isPipeMode());

    QStringList  items = ArnM::items( base);
    items.sort();
    QCOMPARE( items, QStringList() << "a/" << "leaf" << "leaf!");
    ArnM::destroyLink( base);
}


QObject*  newUtItem()  { return new UtItem; }

#include "UtItem.moc"
