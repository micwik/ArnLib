// ArnLib unit tests: ZeroConf (mDNS / DNS-SD) and ArnDiscover.
// Needs a running mDNS daemon (e.g. avahi with dns_sd compat), otherwise the tests are skipped.

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnZeroConf.hpp>
#include <ArnInc/ArnDiscover.hpp>
#include <ArnInc/ArnDiscoverConnect.hpp>
#include <ArnInc/ArnServer.hpp>
#include <ArnInc/ArnClient.hpp>
#include <ArnInc/XStringMap.hpp>
#include <QtTest>
#include <QSignalSpy>
#include <QCoreApplication>

using Arn::XStringMap;


//// Unique service name for this test run
static QString  utServiceName( const QString& tag)
{
    return QString("UtArn-%1-%2").arg( QCoreApplication::applicationPid()).arg( tag);
}


class UtDiscover : public QObject
{
    Q_OBJECT

private slots:
    void  testZeroConfRegisterBrowseResolve();
    void  testDiscoverAdvertiseBrowse();
    void  testDiscoverConnectorDirectHost();
};


//// Register a service, find it by browsing, resolve its port and TXT record, lookup the host
void  UtDiscover::testZeroConfRegisterBrowseResolve()
{
    const QString  type = "utarn";
    const QString  name = utServiceName("zc");

    ArnZeroConfRegister  reg;
    reg.setServiceName( name);
    reg.setServiceType( type);
    reg.setPort( 4321);
    XStringMap  txt;
    txt.add("k1", "v1").add("k2", "v2");
    reg.setTxtRecordMap( txt);
    QSignalSpy  spyReg( &reg, SIGNAL(registered(QString)));
    QSignalSpy  spyRegErr( &reg, SIGNAL(registrationError(int)));
    reg.registerService();
    QTRY_VERIFY_WITH_TIMEOUT( spyReg.count() + spyRegErr.count() > 0, 3000);
    if (spyReg.isEmpty())
        QSKIP("No mDNS daemon, service registration failed");
    QCOMPARE( reg.currentServiceName(), name);
    QVERIFY( reg.state().is( ArnZeroConf::State::Registered));

    //// Browse
    ArnZeroConfBrowser  br;
    br.setServiceType( type);
    QSignalSpy  spyAdd( &br, SIGNAL(serviceAdded(int,QString,QString)));
    QSignalSpy  spyRem( &br, SIGNAL(serviceRemoved(int,QString,QString)));
    br.browse();
    QVERIFY( br.isBrowsing());
    int  idx = -1;
    for (int t = 0; (t < 50) && (idx < 0); ++t) {
        for (int i = 0; i < spyAdd.count(); ++i)
            if (spyAdd.at(i).at(1).toString() == name)  idx = i;
        if (idx < 0)  QTest::qWait( 100);
    }
    QVERIFY2( idx >= 0, "Registered service not found by browsing");
    QString  domain = spyAdd.at( idx).at(2).toString();
    QVERIFY( br.activeServiceNames().contains( name));

    //// Resolve
    ArnZeroConfResolve  res;
    res.setServiceName( name);
    res.setServiceType( type);
    res.setDomain( domain);
    QSignalSpy  spyRes( &res, SIGNAL(resolved(int,QByteArray)));
    QSignalSpy  spyResErr( &res, SIGNAL(resolveError(int,int)));
    res.resolve();
    QTRY_VERIFY_WITH_TIMEOUT( spyRes.count() + spyResErr.count() > 0, 5000);
    QCOMPARE( spyRes.count(), 1);
    QCOMPARE( res.port(), quint16( 4321));
    QVERIFY( !res.host().isEmpty());
    XStringMap  txtGot;
    QVERIFY( res.getTxtRecordMap( txtGot));
    QCOMPARE( txtGot.valueString("k1"), QString("v1"));
    QCOMPARE( txtGot.valueString("k2"), QString("v2"));

    //// Lookup host address
    ArnZeroConfLookup  lk;
    lk.setHost( res.host());
    QSignalSpy  spyLk( &lk, SIGNAL(lookuped(int)));
    QSignalSpy  spyLkErr( &lk, SIGNAL(lookupError(int,int)));
    lk.lookup();
    QTRY_VERIFY_WITH_TIMEOUT( spyLk.count() + spyLkErr.count() > 0, 5000);
    QCOMPARE( spyLk.count(), 1);
    QVERIFY( !lk.hostAddr().isNull());

    //// Release gives serviceRemoved
    reg.releaseService();
    bool  removed = false;
    for (int t = 0; (t < 50) && !removed; ++t) {
        for (int i = 0; i < spyRem.count(); ++i)
            if (spyRem.at(i).at(1).toString() == name)  removed = true;
        if (!removed)  QTest::qWait( 100);
    }
    QVERIFY( removed);
}


//// ArnDiscoverAdvertise is found by ArnDiscoverBrowser with its properties resolved
void  UtDiscover::testDiscoverAdvertiseBrowse()
{
    const QString  name = utServiceName("adv");
    ArnDiscoverAdvertise  adv;
    adv.addGroup("utGroup");
    adv.addCustomProperty("utKey", "utVal");
    QSignalSpy  spyChg( &adv, SIGNAL(serviceChanged(QString)));
    QSignalSpy  spyErr( &adv, SIGNAL(serviceChangeError(int)));
    adv.advertiseService( ArnDiscover::Type::Server, name, 4322);
    QTRY_VERIFY_WITH_TIMEOUT( spyChg.count() + spyErr.count() > 0, 3000);
    if (spyChg.isEmpty())
        QSKIP("No mDNS daemon, advertise failed");
    QCOMPARE( adv.currentService(), name);

    ArnDiscoverBrowser  br;
    br.setDefaultStopState( ArnDiscoverInfo::State::HostInfo);
    br.setFilter("utGroup");
    QSignalSpy  spyInfo( &br, SIGNAL(infoUpdated(int,ArnDiscoverInfo::State)));
    br.browse();
    int  id = -1;
    for (int t = 0; (t < 80) && (id < 0); ++t) {
        int  i = br.serviceNameToId( name);
        if ((i >= 0) && (br.infoById( i).state() >= ArnDiscoverInfo::State::HostInfo))  id = i;
        if (id < 0)  QTest::qWait( 100);
    }
    QVERIFY2( id >= 0, "Advertised service not found and resolved");
    const ArnDiscoverInfo&  info = br.infoById( id);
    QCOMPARE( info.serviceName(), name);
    QCOMPARE( info.typeString(), QString("Server"));
    QCOMPARE( info.hostPort(), quint16( 4322));
    QVERIFY( info.groups().contains("utGroup"));
    QCOMPARE( info.properties().valueString("utKey"), QString("utVal"));
}


//// ArnDiscoverConnector connects the client to a direct host (no mDNS needed)
void  UtDiscover::testDiscoverConnectorDirectHost()
{
    ArnServer  server( ArnServer::Type::NetSync);
    server.setEncryptPolicy( Arn::EncryptPolicy::PreferNo);
    server.start( 0, QHostAddress::LocalHost);
    ArnClient  client;
    client.setEncryptPolicy( Arn::EncryptPolicy::PreferNo);
    QList<int>  stats;
    connect( &client, &ArnClient::connectionStatusChanged, this, [&stats]( int stat, int) { stats += stat; });

    ArnDiscoverConnector  conn( client, "utConn");
    QCOMPARE( conn.id(), QString("utConn"));
    conn.addToDirectHosts("127.0.0.1", quint16( server.port()));
    conn.start();
    QTRY_VERIFY_WITH_TIMEOUT( stats.contains( ArnClient::ConnectStat::Connected), 8000);
    client.close();
    QTest::qWait( 50);
}


QObject*  newUtDiscover()  { return new UtDiscover; }

#include "UtDiscover.moc"
