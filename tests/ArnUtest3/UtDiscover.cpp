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
};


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


QObject*  newUtDiscover()  { return new UtDiscover; }

#include "UtDiscover.moc"
