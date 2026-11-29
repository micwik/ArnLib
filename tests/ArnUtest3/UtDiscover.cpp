// ArnLib unit tests: ZeroConf (mDNS / DNS-SD) and ArnDiscover.
// Needs the dns_sd lib (e.g. avahi compat). Tests using the network are skipped when no mDNS
// daemon answers.

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnZeroConf.hpp>
#include <ArnInc/ArnDiscover.hpp>
#include <ArnInc/ArnDiscoverConnect.hpp>
#include <ArnInc/ArnDiscoverRemote.hpp>
#include <ArnInc/ArnLib.hpp>
#include <ArnInc/ArnServer.hpp>
#include <ArnInc/ArnClient.hpp>
#include <ArnInc/XStringMap.hpp>
#include <QtTest>
#include <QSignalSpy>
#include <QCoreApplication>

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


//// Unique service name for this test run
static QString  utServiceName( const QString& tag)
{
    return QString("UtArn-%1-%2").arg( QCoreApplication::applicationPid()).arg( tag);
}


class UtDiscover : public QObject
{
    Q_OBJECT

private slots:
    void  testZeroConfTxt();
    void  testZeroConfRegisterBrowseResolve();
    void  testZeroConfBrowseMultiIface();
    void  testZeroConfRegisterErrorAfterStart();
    void  testDiscoverAdvertiseBrowse();
    void  testDiscoverRemoteRestart();
    void  testDiscoverConnectorDirectHost();
    void  testDiscoverInfoNull();
    void  testDiscoverResolverResolve();
    void  testDiscoverResolverUnknown();
    void  testDiscoverBrowserTowardStateAndRemove();
    void  testDiscoverBrowserTypeFilter();
    void  testDiscoverConnectorResolver();
    void  testDiscoverConnectorExternalConnect();
    void  testZeroConfAccessors();
    void  testZeroConfTimeouts();
    void  testZeroConfQtDnsLookup();
};


//// Advertise a service, false if there is no mDNS daemon (registration failed or timed out)
static bool  utAdvertise( ArnDiscoverAdvertise& adv, const QString& name, int port,
                          ArnDiscover::Type type = ArnDiscover::Type::Server)
{
    QSignalSpy  spyChg( &adv, SIGNAL(serviceChanged(QString)));
    QSignalSpy  spyErr( &adv, SIGNAL(serviceChangeError(int)));
    adv.advertiseService( type, name, port);
    for (int t = 0; (t < 30) && (spyChg.count() + spyErr.count() == 0); ++t)
        QTest::qWait( 100);
    return !spyChg.isEmpty();
}


//// L7: ZeroConf TXT record encode / decode
void  UtDiscover::testZeroConfTxt()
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


//// L26: a service seen on 2 interfaces is removed only when gone from both
void  UtDiscover::testZeroConfBrowseMultiIface()
{
    ArnZeroConfBrowser  browser;  // Not browsing, updates as from the dns_sd callback
    QSignalSpy  spyAdd( &browser, SIGNAL(serviceAdded(int,QString,QString)));
    QSignalSpy  spyRem( &browser, SIGNAL(serviceRemoved(int,QString,QString)));
    const QString  name = "UtMultiIface";

    UtPeek::zeroConfBrowseUpdate( &browser, true, name, "local.");  // Interface 1
    UtPeek::zeroConfBrowseUpdate( &browser, true, name, "local.");  // Interface 2
    QCOMPARE( spyAdd.count(), 1);
    QVERIFY( browser.activeServiceNames().contains( name));
    int  id = spyAdd.at(0).at(0).toInt();

    UtPeek::zeroConfBrowseUpdate( &browser, false, name, "local.");  // Gone from interface 1
    QCOMPARE( spyRem.count(), 0);
    QVERIFY( browser.activeServiceNames().contains( name));

    UtPeek::zeroConfBrowseUpdate( &browser, false, name, "local.");  // Gone from interface 2
    QCOMPARE( spyRem.count(), 1);
    QCOMPARE( spyRem.at(0).at(0).toInt(), id);
    QVERIFY( !browser.activeServiceNames().contains( name));

    UtPeek::zeroConfBrowseUpdate( &browser, false, name, "local.");  // Extra remove, ignored
    QCOMPARE( spyRem.count(), 1);
}


//// L29: a register error after start frees the service ref, a new register works
//// (avahi refuses e.g. no auto rename already at start, so the error comes as from the callback)
void  UtDiscover::testZeroConfRegisterErrorAfterStart()
{
    const QString  type = "utarn";
    const QString  name = utServiceName("regerr");

    ArnZeroConfRegister  reg( name, type, 5001);
    QSignalSpy  spyReg( &reg, SIGNAL(registered(QString)));
    QSignalSpy  spyErr( &reg, SIGNAL(registrationError(int)));
    reg.registerService();
    QVERIFY( UtPeek::zeroConfHasRef( &reg));  // Started, has service ref and notifier

    UtPeek::zeroConfRegisterFailed( &reg, -65548);  // E.g. name conflict reported by the callback
    QCOMPARE( spyErr.count(), 1);
    QVERIFY( reg.state().is( ArnZeroConf::State::None));
    QVERIFY( !UtPeek::zeroConfHasRef( &reg));  // Service ref and notifier released

    reg.setServiceName( name + "-2");
    reg.registerService();
    QTRY_VERIFY_WITH_TIMEOUT( spyReg.count() + spyErr.count() > 1, 3000);
    if (spyReg.isEmpty())
        QSKIP("No mDNS daemon, service registration failed");
    QVERIFY( reg.state().is( ArnZeroConf::State::Registered));
    reg.releaseService();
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


//// L37: startUseNewServer() again replaces the internal server and advertises its new port
void  UtDiscover::testDiscoverRemoteRestart()
{
    const QString  name = utServiceName("remote");
    ArnDiscoverRemote  remote;
    remote.setDefaultService( name);
    QSignalSpy  spyChg( &remote, SIGNAL(serviceChanged(QString)));
    QSignalSpy  spyErr( &remote, SIGNAL(serviceChangeError(int)));
    remote.startUseNewServer( ArnDiscover::Type::Server, 0);
    QTRY_VERIFY_WITH_TIMEOUT( spyChg.count() + spyErr.count() > 0, 3000);
    if (spyChg.isEmpty())
        QSKIP("No mDNS daemon, advertise failed");
    QCOMPARE( remote.findChildren<ArnServer*>().size(), 1);

    remote.startUseNewServer( ArnDiscover::Type::Server, 0);  // Restart with a new server
    QTRY_VERIFY_WITH_TIMEOUT( spyChg.count() >= 2, 5000);
    QTest::qWait( 500);
    QCOMPARE( spyChg.count(), 2);  // Registered once more, not once per start
    QList<ArnServer*>  servers = remote.findChildren<ArnServer*>();
    QCOMPARE( servers.size(), 1);  // Old internal server deleted
    int  port = servers.at(0)->port();
    QCOMPARE( ArnM::valueInt( Arn::pathDiscoverThis + "Host/Port/value"), port);

    //// The service is advertised with the new port
    ArnDiscoverBrowser  br;
    br.setDefaultStopState( ArnDiscoverInfo::State::HostInfo);
    br.browse();
    int  resolvedPort = -1;
    for (int t = 0; (t < 80) && (resolvedPort != port); ++t) {
        int  id = br.serviceNameToId( name);
        if ((id >= 0) && (br.infoById( id).state() >= ArnDiscoverInfo::State::HostInfo))
            resolvedPort = br.infoById( id).hostPort();
        if (resolvedPort != port)  QTest::qWait( 100);
    }
    QCOMPARE( resolvedPort, port);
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


//// A null info (index out of range) and a copy give empty, consistent values
void  UtDiscover::testDiscoverInfoNull()
{
    ArnDiscoverResolver  res;
    const ArnDiscoverInfo&  null = res.infoByIndex( -1);
    QCOMPARE( res.serviceCount(), 0);
    QCOMPARE( res.infoById( 12345).serviceName(), QString());
    QCOMPARE( res.infoByName("nothing").serviceName(), QString());
    QCOMPARE( res.indexToId( 0), -1);
    QCOMPARE( res.IdToIndex( 12345), -1);
    QCOMPARE( null.state(), ArnDiscoverInfo::State( ArnDiscoverInfo::State::Init));
    QVERIFY( !null.isError());
    QCOMPARE( null.type(), ArnDiscover::Type( ArnDiscover::Type::None));
    QVERIFY( null.groups().isEmpty());
    QVERIFY( null.domain().isEmpty());
    QVERIFY( null.hostName().isEmpty());
    QCOMPARE( null.hostPort(), quint16( 0));
    QVERIFY( null.hostIp().isNull());
    QCOMPARE( null.properties().size(), 0);
    null.typeString();  // No crash for a null info
    QVERIFY( null.hostPortString().isEmpty());
    QCOMPARE( null.resolvCode(), 0);

    ArnDiscoverInfo  copy( null);
    ArnDiscoverInfo  assigned;
    assigned = copy;
    QCOMPARE( assigned.state(), null.state());
    QCOMPARE( assigned.stopState(), null.stopState());

    QVERIFY( !res.goTowardState( 0, ArnDiscoverInfo::State::HostIp));  // No service
    res.setDefaultService("utDefault");
    QCOMPARE( res.defaultService(), QString("utDefault"));
    res.setDefaultService("");  // Empty is ignored
    QCOMPARE( res.defaultService(), QString("utDefault"));
}


//// ArnDiscoverResolver resolves an advertised local service to host, port, properties and ip
void  UtDiscover::testDiscoverResolverResolve()
{
    const QString  name = utServiceName("res");
    ArnDiscoverAdvertise  adv;
    adv.addGroup("utResGroup");
    adv.addCustomProperty("utKey", "utVal");
    if (!utAdvertise( adv, name, 4331))
        QSKIP("No mDNS daemon, advertise failed");

    ArnDiscoverResolver  res;
    res.setDefaultStopState( ArnDiscoverInfo::State::HostIp);
    QCOMPARE( res.defaultStopState(), ArnDiscoverInfo::State( ArnDiscoverInfo::State::HostIp));
    QSignalSpy  spyInfo( &res, SIGNAL(infoUpdated(int,ArnDiscoverInfo::State)));
    int  index = res.resolve( name);
    QVERIFY( index >= 0);
    QTRY_VERIFY_WITH_TIMEOUT( res.infoByName( name).state() >= ArnDiscoverInfo::State::HostIp, 8000);

    const ArnDiscoverInfo&  info = res.infoByName( name);
    QVERIFY2( !info.isError(), qPrintable( QString::number( info.resolvCode())));
    QVERIFY( !info.inProgress());
    QCOMPARE( info.serviceName(), name);
    QCOMPARE( info.hostPort(), quint16( 4331));
    QCOMPARE( info.hostPortString(), QString("4331"));
    QCOMPARE( info.type(), ArnDiscover::Type( ArnDiscover::Type::Server));
    QCOMPARE( info.typeString(), QString("Server"));
    QVERIFY( info.groups().contains("utResGroup"));
    QCOMPARE( info.properties().valueString("utKey"), QString("utVal"));
    QVERIFY( !info.hostName().isEmpty());
    QVERIFY( !info.hostIp().isNull());
    QVERIFY( !info.hostIpString().isEmpty());
    QVERIFY( info.hostWithInfo().contains( info.hostName()) || info.hostWithInfo().contains( info.hostIpString()));
    QVERIFY( spyInfo.count() >= 2);  // HostInfo, HostIp

    int  id = res.serviceNameToId( name);
    QCOMPARE( res.indexToId( res.IdToIndex( id)), id);

    //// Resolve again without force: already resolved, the same entry
    int  n = spyInfo.count();
    QCOMPARE( res.resolve( name, false), res.IdToIndex( id));
    QVERIFY( spyInfo.count() > n);  // Reported again
    QCOMPARE( res.serviceCount(), 1);
}


//// Resolving a service that doesn't exist ends with an error, a retry is done again
void  UtDiscover::testDiscoverResolverUnknown()
{
    ArnDiscoverResolver  res;
    res.setDefaultStopState( ArnDiscoverInfo::State::HostIp);
    const QString  name = utServiceName("missing");
    res.resolve( name);
    QTRY_VERIFY_WITH_TIMEOUT( res.infoByName( name).isError(), 8000);
    const ArnDiscoverInfo&  info = res.infoByName( name);
    QCOMPARE( info.state(), ArnDiscoverInfo::State( ArnDiscoverInfo::State::HostInfoErr));
    QVERIFY( info.resolvCode() != 0);

    //// Retry the failed resolve without force: a new resolve is started for the same entry
    QSignalSpy  spyInfo( &res, SIGNAL(infoUpdated(int,ArnDiscoverInfo::State)));
    res.resolve( name, false);
    QVERIFY( spyInfo.count() >= 1);
    QTRY_VERIFY_WITH_TIMEOUT( res.infoByName( name).isError(), 8000);
}


//// Browser: a found service is taken to HostIp on request, and removed when no longer advertised
void  UtDiscover::testDiscoverBrowserTowardStateAndRemove()
{
    const QString  name = utServiceName("toward");
    QScopedPointer<ArnDiscoverAdvertise>  adv( new ArnDiscoverAdvertise);
    adv->addGroup("utTowardGroup");
    if (!utAdvertise( *adv, name, 4332))
        QSKIP("No mDNS daemon, advertise failed");

    ArnDiscoverBrowser  br;
    br.setDefaultStopState( ArnDiscoverInfo::State::ServiceName);  // Only names at first
    br.setFilter("utTowardGroup");
    QSignalSpy  spyAdded( &br, SIGNAL(serviceAdded(int,QString)));
    QSignalSpy  spyRemoved( &br, SIGNAL(serviceRemoved(int)));
    br.browse();
    QVERIFY( br.isBrowsing());
    QTRY_VERIFY_WITH_TIMEOUT( br.serviceNameToId( name) >= 0, 8000);
    int  index = br.IdToIndex( br.serviceNameToId( name));
    QCOMPARE( br.infoByIndex( index).state(), ArnDiscoverInfo::State( ArnDiscoverInfo::State::ServiceName));

    QVERIFY( br.goTowardState( index, ArnDiscoverInfo::State::HostIp));
    QTRY_VERIFY_WITH_TIMEOUT( br.infoByName( name).state() >= ArnDiscoverInfo::State::HostIp, 8000);
    QVERIFY( !br.goTowardState( br.IdToIndex( br.serviceNameToId( name)), ArnDiscoverInfo::State::HostInfo));  // Only forward

    adv.reset();  // Service released
    QTRY_VERIFY_WITH_TIMEOUT( br.serviceNameToId( name) < 0, 8000);
    QVERIFY( spyRemoved.count() >= 1);
    br.stopBrowse();
    QVERIFY( !br.isBrowsing());
}


//// Browser type filter: a client advertise is found with the Client filter, not with Server
void  UtDiscover::testDiscoverBrowserTypeFilter()
{
    const QString  name = utServiceName("cli");
    ArnDiscoverAdvertise  adv;
    if (!utAdvertise( adv, name, 4333, ArnDiscover::Type::Client))
        QSKIP("No mDNS daemon, advertise failed");

    ArnDiscoverBrowser  brCli;
    brCli.setFilter( ArnDiscover::Type::Client);
    brCli.browse();
    ArnDiscoverBrowser  brSrv;
    brSrv.setFilter( ArnDiscover::Type::Server);
    brSrv.browse();
    ArnDiscoverBrowser  brAll;
    brAll.setFilter( ArnDiscover::Type::None);
    brAll.setDefaultStopState( ArnDiscoverInfo::State::HostInfo);
    brAll.browse();
    QTRY_VERIFY_WITH_TIMEOUT( brCli.serviceNameToId( name) >= 0, 8000);
    QTRY_VERIFY_WITH_TIMEOUT( brAll.infoByName( name).state() >= ArnDiscoverInfo::State::HostInfo, 8000);
    QCOMPARE( brAll.infoByName( name).type(), ArnDiscover::Type( ArnDiscover::Type::Client));
    QTest::qWait( 300);
    QVERIFY( brSrv.serviceNameToId( name) < 0);
}


//// ArnDiscoverConnector with a resolver: the client connects to the advertised server
void  UtDiscover::testDiscoverConnectorResolver()
{
    ArnServer  server( ArnServer::Type::NetSync);
    server.setEncryptPolicy( Arn::EncryptPolicy::PreferNo);
    server.start( 0);
    const QString  name = utServiceName("conn");
    ArnDiscoverAdvertise  adv;
    if (!utAdvertise( adv, name, server.port()))
        QSKIP("No mDNS daemon, advertise failed");

    ArnClient  client;
    client.setEncryptPolicy( Arn::EncryptPolicy::PreferNo);
    QList<int>  stats;
    connect( &client, &ArnClient::connectionStatusChanged, this, [&stats]( int stat, int) { stats += stat; });
    ArnDiscoverConnector  conn( client, "utConnRes");
    conn.setDiscoverHostPrio( 1);
    conn.setDirectHostPrio( 2);
    conn.setResolveRefreshTimeout( 1);
    QCOMPARE( conn.discoverHostPrio(), 1);
    QCOMPARE( conn.directHostPrio(), 2);
    QCOMPARE( conn.resolveRefreshTimeout(), 1);
    QVERIFY( !conn.externalClientConnect());
    ArnDiscoverResolver*  res = new ArnDiscoverResolver;
    res->setDefaultService( name);
    conn.setResolver( res);
    conn.setService( name);
    QCOMPARE( conn.service(), name);
    conn.start();
    QTRY_VERIFY_WITH_TIMEOUT( stats.contains( ArnClient::ConnectStat::Connected), 10000);

    const QString  base = Arn::pathDiscoverConnect + "utConnRes/";
    QCOMPARE( ArnM::valueString( base + "DiscoverHost/Service/value"), name);
    QCOMPARE( ArnM::valueInt( base + "DiscoverHost/Host/Port/value"), server.port());
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt( base + "UsingHost/Port/value"), server.port(), 3000);

    //// A connect request (e.g. from a remote browser) reconnects
    stats.clear();
    ArnM::setValue( base + "Request/value", 1);
    QTRY_VERIFY_WITH_TIMEOUT( stats.contains( ArnClient::ConnectStat::Connected), 10000);

    //// A service change by value resolves the new service (here unknown, ends as error)
    ArnM::setValue( base + "DiscoverHost/Service/value", utServiceName("connNone"));
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString( base + "DiscoverHost/Service/value"), utServiceName("connNone"), 3000);
    QTRY_VERIFY_WITH_TIMEOUT( res->infoByName( utServiceName("connNone")).isError(), 8000);
    client.close();
    QTest::qWait( 50);
}


//// ArnDiscoverConnector with external connect: clientReadyToConnect is emitted, no own connect
void  UtDiscover::testDiscoverConnectorExternalConnect()
{
    const QString  name = utServiceName("connExt");
    ArnDiscoverAdvertise  adv;
    if (!utAdvertise( adv, name, 4334))
        QSKIP("No mDNS daemon, advertise failed");

    ArnClient  client;
    ArnDiscoverConnector  conn( client, "utConnExt");
    conn.setExternalClientConnect( true);
    QVERIFY( conn.externalClientConnect());
    QSignalSpy  spyReady( &conn, SIGNAL(clientReadyToConnect(ArnClient*,QString)));
    conn.start();
    QTest::qWait( 100);  // Setup is done queued, the resolver is added after it
    ArnDiscoverResolver*  res = new ArnDiscoverResolver;
    conn.setResolver( res);  // After setup: the resolver setup is done at once
    conn.setService( name);  // Requested by value, as after setup
    QTRY_VERIFY_WITH_TIMEOUT( spyReady.count() >= 1, 10000);
    QCOMPARE( spyReady.at(0).at(1).toString(), QString("utConnExt"));
    QCOMPARE( client.connectStatus(), ArnClient::ConnectStat( ArnClient::ConnectStat::Init));
}


//// ArnZeroConf constructors and accessors, escaped full domain and the browser subtype
void  UtDiscover::testZeroConfAccessors()
{
    ArnZeroConfRegister  reg("Ut Svc.dot", "utzc", 4335);
    QCOMPARE( reg.serviceName(), QString("Ut Svc.dot"));
    QCOMPARE( reg.serviceType(), QString("utzc"));
    QCOMPARE( reg.port(), quint16( 4335));
    QCOMPARE( reg.fullServiceType(), QString("_utzc._tcp"));
    reg.setSocketType( QAbstractSocket::UdpSocket);
    QCOMPARE( reg.socketType(), QAbstractSocket::UdpSocket);
    QCOMPARE( reg.fullServiceType(), QString("_utzc._udp"));
    reg.setDomain("local.");
    QCOMPARE( reg.domain(), QString("local."));
    QVERIFY2( reg.escapedFullDomain().startsWith("Ut\\032Svc\\.dot._utzc._udp.local"),  // avahi: no end dot
              reg.escapedFullDomain().constData());
    reg.setServiceType("_raw._tcp");  // Non standard type, used as is
    QCOMPARE( reg.fullServiceType(), QString("_raw._tcp"));

    ArnZeroConfResolve  res("Ut Res", "utzc");
    QCOMPARE( res.serviceName(), QString("Ut Res"));
    QCOMPARE( res.serviceType(), QString("utzc"));
    res.setId( 66);
    QCOMPARE( res.id(), 66);

    ArnZeroConfLookup  lk("uthost.local");
    QCOMPARE( lk.host(), QString("uthost.local"));
    lk.setId( 55);
    QCOMPARE( lk.id(), 55);
    QVERIFY( lk.hostAddr().isNull());

    ArnZeroConfBrowser  br("utzc");
    QCOMPARE( br.serviceType(), QString("utzc"));
    QCOMPARE( br.subType(), QString());
    br.setSubType("utSub");
    QCOMPARE( br.subType(), QString("utSub"));
    br.setSubType("");  // Filter off
    QCOMPARE( br.subType(), QString());
    QCOMPARE( br.serviceNameToId("none"), -1);
    QVERIFY( !br.isBrowsing());
    QVERIFY( ArnZeroConfBrowser::getNextId() < ArnZeroConfBrowser::getNextId());
}


//// Resolve of a missing service and mDNS lookup of a missing host end by the operation timeout,
//// a new request while one is in progress is refused
void  UtDiscover::testZeroConfTimeouts()
{
    ArnZeroConfResolve  res( utServiceName("zcNone"), "arn");
    res.setId( 77);
    QSignalSpy  spyResErr( &res, SIGNAL(resolveError(int,int)));
    res.resolve();
    if (!spyResErr.isEmpty())
        QSKIP("No mDNS daemon, resolve failed at once");
    QVERIFY( res.state().isAny( ArnZeroConf::State::InProgress));
    res.resolve();  // Still in progress
    QCOMPARE( spyResErr.count(), 1);
    QCOMPARE( spyResErr.at(0).at(0).toInt(), 77);
    QCOMPARE( spyResErr.at(0).at(1).toInt(), int( ArnZeroConf::Error::BadReqSeq));
    QTRY_COMPARE_WITH_TIMEOUT( spyResErr.count(), 2, 4000);
    QCOMPARE( spyResErr.at(1).at(1).toInt(), int( ArnZeroConf::Error::Timeout));
    QVERIFY( !res.state().isAny( ArnZeroConf::State::InProgress));

    bool  wasForceQt = ArnZeroConfLookup::isForceQtDnsLookup();
    ArnZeroConfLookup::setForceQtDnsLookup( false);
    QVERIFY( !ArnZeroConfLookup::isForceQtDnsLookup());
    ArnZeroConfLookup  lk( utServiceName("zchost").replace(' ', '-') + ".local");
    lk.setId( 78);
    QSignalSpy  spyLkErr( &lk, SIGNAL(lookupError(int,int)));
    lk.lookup();
    lk.lookup();  // Still in progress
    QCOMPARE( spyLkErr.count(), 1);
    QCOMPARE( spyLkErr.at(0).at(0).toInt(), 78);
    QCOMPARE( spyLkErr.at(0).at(1).toInt(), int( ArnZeroConf::Error::BadReqSeq));
#ifdef MDNS_HAVE_LOOKUP
    QTRY_COMPARE_WITH_TIMEOUT( spyLkErr.count(), 2, 4000);  // mDNS lookup has the operation timeout
    QCOMPARE( spyLkErr.at(1).at(1).toInt(), int( ArnZeroConf::Error::Timeout));
#endif  // Else (avahi) Qt DNS is used, it has no operation timeout
    lk.releaseLookup();
    ArnZeroConfLookup::setForceQtDnsLookup( wasForceQt);
}


//// Lookup by Qt DNS (forced, or a host not in .local): localhost is found, a bad host fails
void  UtDiscover::testZeroConfQtDnsLookup()
{
    bool  wasForceQt = ArnZeroConfLookup::isForceQtDnsLookup();
    ArnZeroConfLookup::setForceQtDnsLookup( true);
    ArnZeroConfLookup  lk("localhost");
    QSignalSpy  spyOk( &lk, SIGNAL(lookuped(int)));
    QSignalSpy  spyErr( &lk, SIGNAL(lookupError(int,int)));
    lk.lookup();
    QTRY_COMPARE_WITH_TIMEOUT( spyOk.count() + spyErr.count(), 1, 5000);
    QCOMPARE( spyOk.count(), 1);
    QVERIFY( lk.hostAddr().isLoopback());
    ArnZeroConfLookup::setForceQtDnsLookup( wasForceQt);

    ArnZeroConfLookup  bad("no-such-host.invalid");  // Not .local: Qt DNS
    QSignalSpy  spyBad( &bad, SIGNAL(lookupError(int,int)));
    bad.lookup();
    QTRY_COMPARE_WITH_TIMEOUT( spyBad.count(), 1, 8000);
    QCOMPARE( spyBad.at(0).at(1).toInt(), int( ArnZeroConf::Error::UDnsFail));
}


QObject*  newUtDiscover()  { return new UtDiscover; }

#include "UtDiscover.moc"
