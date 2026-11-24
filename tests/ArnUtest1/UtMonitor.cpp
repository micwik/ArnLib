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
    void  testClosed();
};


void  UtMonitor::cleanup()
{
    ArnM::destroyLink("/ut/mon/");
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


QObject*  newUtMonitor()  { return new UtMonitor; }

#include "UtMonitor.moc"
