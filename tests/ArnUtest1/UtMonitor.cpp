// ArnLib unit tests: ArnMonitor on the local tree

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnItem.hpp>
#include <ArnInc/ArnMonitor.hpp>
#include <QtTest>
#include <QSignalSpy>


static QStringList  spyPaths( const QSignalSpy& spy)
{
    QStringList  ret;
    for (int i = 0; i < spy.count(); ++i)
        ret += spy.at(i).at(0).toString();
    return ret;
}


//// ArnMonitor living in its own thread, records found and deleted children
class UtMonWorker : public QThread
{
public:
    QString  monPath;

    QStringList  found()    const  { QMutexLocker  l( &_mtx);  return _found; }
    QStringList  deleted()  const  { QMutexLocker  l( &_mtx);  return _deleted; }

protected:
    void  run() override
    {
        ArnMonitor  mon;
        QObject::connect( &mon, &ArnMonitor::arnChildFound, [this]( const QString& p) {
            QMutexLocker  l( &_mtx);  _found += p;
        });
        QObject::connect( &mon, &ArnMonitor::arnChildDeleted, [this]( const QString& p) {
            QMutexLocker  l( &_mtx);  _deleted += p;
        });
        mon.start( monPath);
        exec();
    }

private:
    mutable QMutex  _mtx;
    QStringList  _found;
    QStringList  _deleted;
};


class UtMonitor : public QObject
{
    Q_OBJECT

private slots:
    void  cleanup();
    void  testFoundExisting();
    void  testCreated();
    void  testDeleted();
    void  testModeChanged();
    void  testReStart();
    void  testStartAgain();
    void  testClosed();
    void  testDeleteSeenInWorkerThread();
    void  testTwoMonitorsSamePath();
};


void  UtMonitor::cleanup()
{
    ArnM::destroyLink("/ut/mon/");
    //// Zero ref events posted by another thread (worker test) delete the retired links, else the
    //// next test can't use the path ("Access to retired")
    QCoreApplication::sendPostedEvents( &ArnM::instance());
}


//// Present children give arnChildFound plus the Folder or Leaf variant
void  UtMonitor::testFoundExisting()
{
    ArnM::setValue("/ut/mon/ex/sub/deep", 1);
    ArnM::setValue("/ut/mon/ex/leaf", 2);

    ArnMonitor  mon;
    QSignalSpy  spyFound( &mon, SIGNAL(arnChildFound(QString)));
    QSignalSpy  spyFolder( &mon, SIGNAL(arnChildFoundFolder(QString)));
    QSignalSpy  spyLeaf( &mon, SIGNAL(arnChildFoundLeaf(QString)));
    int  ref = 0;
    mon.setReference( &ref);
    QVERIFY( mon.start("/ut/mon/ex/"));
    QCOMPARE( mon.monitorPath(), QString("/ut/mon/ex/"));
    QCOMPARE( mon.reference(), static_cast<void*>( &ref));
    QVERIFY( !mon.client());

    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 2, 2000);
    QStringList  found = spyPaths( spyFound);
    found.sort();
    QCOMPARE( found, QStringList() << "/ut/mon/ex/leaf" << "/ut/mon/ex/sub/");
    QCOMPARE( spyPaths( spyFolder), QStringList() << "/ut/mon/ex/sub/");
    QCOMPARE( spyPaths( spyLeaf), QStringList() << "/ut/mon/ex/leaf");
}


//// New objects give arnItemCreated, and arnChildFound once per new child
void  UtMonitor::testCreated()
{
    ArnM::setValue("/ut/mon/cr/old", 1);
    ArnMonitor  mon;
    QSignalSpy  spyFound( &mon, SIGNAL(arnChildFound(QString)));
    QSignalSpy  spyCreated( &mon, SIGNAL(arnItemCreated(QString)));
    QVERIFY( mon.start("/ut/mon/cr/"));
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 1, 2000);

    ArnM::setValue("/ut/mon/cr/x/deep1", 1);
    ArnM::setValue("/ut/mon/cr/x/deep2", 2);
    ArnM::setValue("/ut/mon/cr/new", 3);
    QTRY_VERIFY_WITH_TIMEOUT( spyCreated.count() >= 3, 2000);
    QVERIFY( spyPaths( spyCreated).contains("/ut/mon/cr/x/deep1"));
    QVERIFY( spyPaths( spyCreated).contains("/ut/mon/cr/x/deep2"));
    QVERIFY( spyPaths( spyCreated).contains("/ut/mon/cr/new"));

    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 3, 2000);
    QTest::qWait( 50);
    QCOMPARE( spyFound.count(), 3);  // "x/" only once
    QStringList  found = spyPaths( spyFound);
    found.sort();
    QCOMPARE( found, QStringList() << "/ut/mon/cr/new" << "/ut/mon/cr/old" << "/ut/mon/cr/x/");
}


//// Deleted objects give arnItemDeleted, children of the monitor folder also arnChildDeleted
void  UtMonitor::testDeleted()
{
    ArnM::setValue("/ut/mon/del/a", 1);
    ArnM::setValue("/ut/mon/del/sub/b", 2);
    ArnMonitor  mon;
    QSignalSpy  spyFound( &mon, SIGNAL(arnChildFound(QString)));
    QSignalSpy  spyItemDel( &mon, SIGNAL(arnItemDeleted(QString)));
    QSignalSpy  spyChildDel( &mon, SIGNAL(arnChildDeleted(QString)));
    QVERIFY( mon.start("/ut/mon/del/"));
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 2, 2000);

    ArnM::destroyLink("/ut/mon/del/a");
    QTRY_VERIFY_WITH_TIMEOUT( spyPaths( spyChildDel).contains("/ut/mon/del/a"), 2000);
    QVERIFY( spyPaths( spyItemDel).contains("/ut/mon/del/a"));

    ArnM::destroyLink("/ut/mon/del/sub/b");
    QTRY_VERIFY_WITH_TIMEOUT( spyPaths( spyItemDel).contains("/ut/mon/del/sub/b"), 2000);
    QVERIFY( !spyPaths( spyChildDel).contains("/ut/mon/del/sub/b"));  // Not a direct child

    ArnM::destroyLink("/ut/mon/del/sub/");
    QTRY_VERIFY_WITH_TIMEOUT( spyPaths( spyChildDel).contains("/ut/mon/del/sub/"), 2000);
}


//// Mode change of an object below gives arnItemModeChanged, direct child also arnChildModeChanged
void  UtMonitor::testModeChanged()
{
    ArnM::setValue("/ut/mon/mode/v", 1);
    ArnM::setValue("/ut/mon/mode/sub/w", 1);
    ArnMonitor  mon;
    QSignalSpy  spyFound( &mon, SIGNAL(arnChildFound(QString)));
    QSignalSpy  spyItemMode( &mon, SIGNAL(arnItemModeChanged(QString,int)));
    QSignalSpy  spyChildMode( &mon, SIGNAL(arnChildModeChanged(QString,int)));
    QVERIFY( mon.start("/ut/mon/mode/"));
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 2, 2000);

    ArnItem  v("/ut/mon/mode/v");
    v.setSaveMode();
    QTRY_VERIFY_WITH_TIMEOUT( spyPaths( spyChildMode).contains("/ut/mon/mode/v"), 2000);
    int  i = spyPaths( spyChildMode).indexOf("/ut/mon/mode/v");
    QVERIFY( Arn::ObjectMode::fromInt( spyChildMode.at(i).at(1).toInt()).is( Arn::ObjectMode::Save));
    QVERIFY( spyPaths( spyItemMode).contains("/ut/mon/mode/v"));

    ArnItem  w("/ut/mon/mode/sub/w");
    w.setSaveMode();
    QTRY_VERIFY_WITH_TIMEOUT( spyPaths( spyItemMode).contains("/ut/mon/mode/sub/w"), 2000);
    QVERIFY( !spyPaths( spyChildMode).contains("/ut/mon/mode/sub/w"));
}


//// reStart gives arnChildFound again for present children
void  UtMonitor::testReStart()
{
    ArnM::setValue("/ut/mon/rs/a", 1);
    ArnM::setValue("/ut/mon/rs/b", 2);
    ArnMonitor  mon;
    QSignalSpy  spyFound( &mon, SIGNAL(arnChildFound(QString)));
    QVERIFY( mon.start("/ut/mon/rs/"));
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 2, 2000);

    mon.reStart();
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 4, 2000);
    QStringList  found = spyPaths( spyFound).mid( 2);
    found.sort();
    QCOMPARE( found, QStringList() << "/ut/mon/rs/a" << "/ut/mon/rs/b");
}


//// L12: start() again reports present children again and gives one monitorClosed
void  UtMonitor::testStartAgain()
{
    ArnM::setValue("/ut/mon/sa/a", 1);
    ArnM::setValue("/ut/mon/sa/b", 2);
    ArnMonitor  mon;
    QSignalSpy  spyFound( &mon, SIGNAL(arnChildFound(QString)));
    QSignalSpy  spyClosed( &mon, SIGNAL(monitorClosed()));
    QVERIFY( mon.start("/ut/mon/sa/"));
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 2, 2000);

    QVERIFY( mon.start("/ut/mon/sa/"));
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 4, 2000);
    QStringList  found = spyPaths( spyFound).mid( 2);
    found.sort();
    QCOMPARE( found, QStringList() << "/ut/mon/sa/a" << "/ut/mon/sa/b");

    ArnM::destroyLink("/ut/mon/sa/");
    QTRY_COMPARE_WITH_TIMEOUT( spyClosed.count(), 1, 2000);
    QTest::qWait( 200);
    QCOMPARE( spyClosed.count(), 1);
}


//// Destroying the monitored folder closes the monitor
void  UtMonitor::testClosed()
{
    ArnM::setValue("/ut/mon/cl/a", 1);
    ArnMonitor  mon;
    QSignalSpy  spyClosed( &mon, SIGNAL(monitorClosed()));
    QSignalSpy  spyFound( &mon, SIGNAL(arnChildFound(QString)));
    QVERIFY( mon.start("/ut/mon/cl/"));
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 1, 2000);

    ArnM::destroyLink("/ut/mon/cl/");
    QTRY_COMPARE_WITH_TIMEOUT( spyClosed.count(), 1, 2000);
}


//// A monitor in another thread gets the right path when a child without items is destroyed.
/// The posted Retired event must not refer to the (by then deleted) link.
void  UtMonitor::testDeleteSeenInWorkerThread()
{
    ArnM::setValue("/ut/mon/thr/keep", 1);
    UtMonWorker  worker;
    worker.monPath = "/ut/mon/thr/";
    worker.start();
    QTRY_VERIFY_WITH_TIMEOUT( worker.found().contains("/ut/mon/thr/keep"), 3000);

    ArnM::setValue("/ut/mon/thr/x", 2);  // No item kept, the link is deleted at once by destroy
    QTRY_VERIFY_WITH_TIMEOUT( worker.found().contains("/ut/mon/thr/x"), 3000);
    ArnM::destroyLink("/ut/mon/thr/x");
    QVERIFY( !ArnM::exist("/ut/mon/thr/x"));
    QTRY_VERIFY_WITH_TIMEOUT( !worker.deleted().isEmpty(), 3000);
    QCOMPARE( worker.deleted(), QStringList() << "/ut/mon/thr/x");

    worker.quit();
    QVERIFY( worker.wait( 3000));
}


//// L31: two local monitors on the same path each get their own events once
void  UtMonitor::testTwoMonitorsSamePath()
{
    const QString  base = "/ut/mon/two/";
    ArnM::setValue( base + "old", 1);
    ArnMonitor  monA;
    ArnMonitor  monB;
    QSignalSpy  spyFoundA( &monA, SIGNAL(arnChildFound(QString)));
    QSignalSpy  spyFoundB( &monB, SIGNAL(arnChildFound(QString)));
    QSignalSpy  spyCreatedA( &monA, SIGNAL(arnItemCreated(QString)));
    QSignalSpy  spyCreatedB( &monB, SIGNAL(arnItemCreated(QString)));
    QSignalSpy  spyChildModeA( &monA, SIGNAL(arnChildModeChanged(QString,int)));
    QSignalSpy  spyChildModeB( &monB, SIGNAL(arnChildModeChanged(QString,int)));
    QSignalSpy  spyItemModeA( &monA, SIGNAL(arnItemModeChanged(QString,int)));
    QSignalSpy  spyItemModeB( &monB, SIGNAL(arnItemModeChanged(QString,int)));
    QVERIFY( monA.start( base));
    QVERIFY( monB.start( base));
    QTRY_COMPARE_WITH_TIMEOUT( spyFoundA.count(), 1, 2000);
    QTRY_COMPARE_WITH_TIMEOUT( spyFoundB.count(), 1, 2000);

    ArnM::setValue( base + "new", 1);
    QTRY_VERIFY_WITH_TIMEOUT( spyPaths( spyCreatedA).contains( base + "new"), 2000);
    QTRY_VERIFY_WITH_TIMEOUT( spyPaths( spyCreatedB).contains( base + "new"), 2000);
    QTest::qWait( 50);
    QCOMPARE( spyPaths( spyCreatedA).count( base + "new"), 1);
    QCOMPARE( spyPaths( spyCreatedB).count( base + "new"), 1);

    ArnItem  item( base + "new");
    item.setSaveMode();
    QTRY_VERIFY_WITH_TIMEOUT( spyPaths( spyChildModeA).contains( base + "new"), 2000);
    QTRY_VERIFY_WITH_TIMEOUT( spyPaths( spyChildModeB).contains( base + "new"), 2000);
    QTest::qWait( 50);
    QCOMPARE( spyPaths( spyChildModeA).count( base + "new"), 1);
    QCOMPARE( spyPaths( spyChildModeB).count( base + "new"), 1);
    QCOMPARE( spyPaths( spyItemModeA).count( base + "new"), 1);
    QCOMPARE( spyPaths( spyItemModeB).count( base + "new"), 1);

    int  nFoundB = spyFoundB.count();
    monA.reStart();
    QTRY_COMPARE_WITH_TIMEOUT( spyFoundA.count(), 2 + 2, 2000);  // old, new and again both
    QTest::qWait( 50);
    QCOMPARE( spyFoundB.count(), nFoundB);  // Not restarted
}


QObject*  newUtMonitor()  { return new UtMonitor; }

#include "UtMonitor.moc"
