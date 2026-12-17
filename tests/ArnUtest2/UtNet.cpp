// ArnLib unit tests: ArnServer <-> ArnClient over loopback in this process.
// Client and server share the one ArnM tree, so a client mounts base/cli/ to base/srv/.

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnServer.hpp>
#include <ArnInc/ArnServerRemote.hpp>
#include <ArnInc/ArnClient.hpp>
#include <ArnInc/ArnItem.hpp>
#include <ArnInc/ArnPipe.hpp>
#include <ArnInc/ArnError.hpp>
#include <ArnInc/ArnCompat.hpp>
#include <ArnInc/ArnLib.hpp>
#include <QtTest>
#include <QTcpSocket>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslCertificate>

typedef ArnClient::ConnectStat  CS;

static const char*  utUser = "u";
static const char*  utPw   = "secret";


class UtNet : public QObject
{
    Q_OBJECT

    ArnServer*  server = nullptr;
    ArnClient*  client = nullptr;
    QList<int>  stats;        // Client connection status changes
    QList<int>  loginCodes;   // Client loginRequired codes
    QList<int>  loginResults; // Server login results
    bool  closeOnLoginFail = true;

    bool  isConnected()  const  { return !stats.isEmpty() && (stats.last() == CS::Connected); }

    ArnServer*  newServer( bool demandLogin, Arn::EncryptPolicy pol = Arn::EncryptPolicy::PreferNo,
                           Arn::Allow allow = Arn::Allow::All)
    {
        server = new ArnServer( ArnServer::Type::NetSync, this);
        server->setDemandLogin( demandLogin);
        server->setEncryptPolicy( pol);
        server->addAccess( utUser, utPw, allow);
        connect( server, &ArnServer::loginResult, this, [this]( const QString&, const QHostAddress&, int res) {
            loginResults += res;
        });
        return server;
    }

    void  startServer( const QHostAddress& addr = QHostAddress( QHostAddress::LocalHost))
    {
        server->start( 0, addr);
    }

    ArnClient*  newClient( const QString& base = QString(), const QString& password = utPw,
                           Arn::EncryptPolicy pol = Arn::EncryptPolicy::PreferNo)
    {
        client = new ArnClient( this);
        client->setEncryptPolicy( pol);
        if (!base.isEmpty())
            client->addMountPoint( base + "cli/", base + "srv/");
        connect( client, &ArnClient::connectionStatusChanged, this, [this]( int stat, int) { stats += stat; });
        connect( client, &ArnClient::loginRequired, this, [this, password]( int code) {
            loginCodes += code;
            if (code == 0)
                client->loginToArn( utUser, password);
            else if (closeOnLoginFail)
                client->close();
        });
        return client;
    }

    void  connectClient( const QString& host = "127.0.0.1")
    {
        client->connectToArn( host, quint16( server->port()));
    }

    //// Stop the server, the client keeps its send queue while it tries to reconnect
    void  dropServer()
    {
        delete server;  server = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT( !isConnected(), 3000);
        QTest::qWait( 100);
    }

private slots:
    void  init();
    void  cleanup();

    void  testSyncBothWays();
    void  testLogin_data();
    void  testLogin();
    void  testEncryptPolicy_data();
    void  testEncryptPolicy();
    void  testOwnCertVerified();
    void  testNoLoginNets_data();
    void  testNoLoginNets();
    void  testClientNoLocalKey();
    void  testReceiveLineMax();
    void  testGetNoCreate();
    void  testSyncNoCreate();
    void  testClearArnList();
    void  testMountPointsStable();
    void  testSendNextDeadItems();
    void  testQueueNumWrap_data();
    void  testQueueNumWrap();
    void  testPipeOverwriteSamePipe();
    void  testRemoteRegexRefused();
    void  testPipeQueueMax();
    void  testDeleteListClient();
    void  testCloseListClient();
    void  testReconnectAfterLoss();
    void  testServerRemoteSession();
};


void  UtNet::init()
{
    stats.clear();  loginCodes.clear();  loginResults.clear();
    closeOnLoginFail = true;
}


void  UtNet::cleanup()
{
    if (client) { client->close();  delete client;  client = nullptr; }
    QTest::qWait( 50);
    delete server;  server = nullptr;
    QTest::qWait( 50);
}


//// Values and pipes sync client -> server and server -> client
void  UtNet::testSyncBothWays()
{
    const QString  base = "/ut/net/sync/";
    newServer( false);
    startServer();
    ArnItem  srvV( base + "srv/v");
    ArnPipe  srvPipe;
    QVERIFY( srvPipe.open( base + "srv/p!"));  // Provider side
    QStringList  srvGot;
    connect( &srvPipe, QOverload<const QByteArray&>::of( &ArnPipe::changed), this,
             [&srvGot]( const QByteArray& v) { srvGot += QString::fromUtf8( v); });

    newClient( base);
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    ArnItem  cliV( base + "cli/v");
    ArnItem  cliW( base + "cli/w");
    ArnPipe  cliPipe;
    QVERIFY( cliPipe.open( base + "cli/p"));
    QStringList  cliGot;
    connect( &cliPipe, QOverload<const QByteArray&>::of( &ArnPipe::changed), this,
             [&cliGot]( const QByteArray& v) { cliGot += QString::fromUtf8( v); });
    QTest::qWait( 300);  // Sync done

    cliV = "c1";
    QTRY_COMPARE_WITH_TIMEOUT( srvV.toString(), QString("c1"), 3000);
    ArnItem  srvW( base + "srv/w");
    srvW = "s1";
    QTRY_COMPARE_WITH_TIMEOUT( cliW.toString(), QString("s1"), 3000);

    cliPipe = QByteArray("ping");
    QTRY_COMPARE_WITH_TIMEOUT( srvGot, QStringList() << "ping", 3000);
    srvPipe = QByteArray("pong");
    QTRY_COMPARE_WITH_TIMEOUT( cliGot, QStringList() << "pong", 3000);
}


void  UtNet::testLogin_data()
{
    QTest::addColumn<QString>("password");
    QTest::addColumn<bool>("expConnected");
    QTest::newRow("right") << QString( utPw) << true;
    QTest::newRow("wrong") << QString("bad")  << false;
}


//// Login with right / wrong password (both login salts end to end)
void  UtNet::testLogin()
{
    QFETCH( QString, password);  QFETCH( bool, expConnected);
    newServer( true);
    startServer();
    newClient( QString(), password);
    connectClient();
    if (expConnected) {
        QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
        QCOMPARE( loginResults, QList<int>() << ArnServer::LoginResult::Ok);
    }
    else {
        QTRY_VERIFY_WITH_TIMEOUT( !loginResults.isEmpty(), 8000);
        QTest::qWait( 300);
        QVERIFY( !stats.contains( CS::Connected));
        QVERIFY( !loginResults.contains( ArnServer::LoginResult::Ok));
    }
}


void  UtNet::testEncryptPolicy_data()
{
    typedef Arn::EncryptPolicy  P;
    QTest::addColumn<int>("srvPol");
    QTest::addColumn<int>("cliPol");
    QTest::addColumn<bool>("expConnected");
    QTest::addColumn<bool>("expEncrypted");
    QTest::newRow("srvMust-cliNo")   << int(P::MustHave)  << int(P::PreferNo)  << true  << true;
    QTest::newRow("srvNo-cliMust")   << int(P::PreferNo)  << int(P::MustHave)  << true  << true;
    QTest::newRow("bothPreferYes")   << int(P::PreferYes) << int(P::PreferYes) << true  << true;
    QTest::newRow("srvNo-cliYes")    << int(P::PreferNo)  << int(P::PreferYes) << true  << false;
    QTest::newRow("bothPreferNo")    << int(P::PreferNo)  << int(P::PreferNo)  << true  << false;
    QTest::newRow("srvRefuse-cliMust") << int(P::Refuse)  << int(P::MustHave)  << false << false;
    QTest::newRow("srvMust-cliRefuse") << int(P::MustHave)<< int(P::Refuse)    << false << false;
}


//// Encryption policy negotiation with the built-in certificate
void  UtNet::testEncryptPolicy()
{
    QFETCH( int, srvPol);  QFETCH( int, cliPol);  QFETCH( bool, expConnected);  QFETCH( bool, expEncrypted);
    newServer( true, Arn::EncryptPolicy::fromInt( srvPol));
    startServer();
    newClient( QString(), utPw, Arn::EncryptPolicy::fromInt( cliPol));
    connectClient();
    if (expConnected) {
        QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
        QCOMPARE( client->isEncrypted(), expEncrypted);
    }
    else {
        QTRY_VERIFY_WITH_TIMEOUT( !loginCodes.isEmpty() && (loginCodes.last() != 0), 8000);
        QCOMPARE( loginCodes.last(), 5);  // Denied, encryption policy not satisfied
        QVERIFY( !stats.contains( CS::Connected));
    }
}


//// H1: own server certificate gives a verified server and security version 2
void  UtNet::testOwnCertVerified()
{
    newServer( true, Arn::EncryptPolicy::MustHave);
    QVERIFY( server->loadSslCertificate( UT_CERTDIR "test.cert.pem", UT_CERTDIR "test.key.pem"));
    QVERIFY( server->hasOwnCertificate());
    startServer();
    newClient();
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QVERIFY( client->isEncrypted());
    QCOMPARE( client->securityVer(), 2);
    QVERIFY( client->isServerVerified());
}


void  UtNet::testNoLoginNets_data()
{
    QTest::addColumn<QStringList>("nets");
    QTest::addColumn<bool>("ipv6");
    QTest::addColumn<bool>("expLogin");
    QTest::addColumn<int>("expWarnings");
    QTest::newRow("localhostV4") << (QStringList() << "localhost")  << false << false << 0;
    QTest::newRow("localnetV4")  << (QStringList() << "localnet")   << false << false << 0;
    QTest::newRow("localhostV6") << (QStringList() << "localhost")  << true  << false << 0;
    QTest::newRow("otherNet")    << (QStringList() << "10.0.0.0/8") << false << true  << 0;
    QTest::newRow("invalid")     << (QStringList() << "locahost" << "192.168.1.300/24") << false << true << 2;
}


//// M11: noLoginNets, also IPv4 localhost
void  UtNet::testNoLoginNets()
{
    QFETCH( QStringList, nets);  QFETCH( bool, ipv6);  QFETCH( bool, expLogin);  QFETCH( int, expWarnings);
    UtErrCatch  err;
    newServer( true);
    server->setNoLoginNets( nets);
    QCOMPARE( err.count( ArnError::Warning), expWarnings);
    startServer( ipv6 ? QHostAddress( QHostAddress::LocalHostIPv6) : QHostAddress( QHostAddress::LocalHost));
    newClient();
    connectClient( ipv6 ? "::1" : "127.0.0.1");
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QCOMPARE( loginCodes.contains(0), expLogin);
}


//// M7: the client socket gets no certificate or private key
void  UtNet::testClientNoLocalKey()
{
    ArnClient  c;
    QSslConfiguration  conf = UtPeek::clientSslConf( &c);
    QVERIFY( conf.privateKey().isNull());
    QVERIFY( conf.localCertificate().isNull());
}


//// H5: a too long line before login closes the connection
void  UtNet::testReceiveLineMax()
{
    UtErrCatch  err;
    newServer( true);
    startServer();
    QTcpSocket  sock;
    sock.connectToHost( QHostAddress::LocalHost, quint16( server->port()));
    QVERIFY( sock.waitForConnected( 3000));
    sock.write( QByteArray( Arn::receiveLineMaxPreLogin + 1000, 'a'));  // No newline
    QTRY_COMPARE_WITH_TIMEOUT( sock.state(), QAbstractSocket::UnconnectedState, 5000);
    QVERIFY( err.count( ArnError::RecTooLong) >= 1);
}


//// H6: get does not create objects without the Create right
void  UtNet::testGetNoCreate()
{
    const QString  path = "/ut/net/getnc/notThere";
    newServer( true, Arn::EncryptPolicy::PreferNo, Arn::Allow::Read | Arn::Allow::Write);
    startServer();
    newClient();
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    bool  gotReply = false;
    connect( client, &ArnClient::replyGet, this, [&gotReply, path]( const QString&, const QString& p) {
        if (p == path)  gotReply = true;
    });
    client->commandGet( path);
    QTRY_VERIFY_WITH_TIMEOUT( gotReply, 3000);
    QVERIFY( !ArnM::exist( path));
}


//// H6: sync does not create objects without the Create right
void  UtNet::testSyncNoCreate()
{
    const QString  base = "/ut/net/syncnc/";
    ArnM::setValue( base + "srv/there", QString("server"));
    newServer( true, Arn::EncryptPolicy::PreferNo, Arn::Allow::Read | Arn::Allow::Write);
    startServer();
    newClient( base);
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);

    ArnItem  there( base + "cli/there");
    QTRY_COMPARE_WITH_TIMEOUT( there.toString(), QString("server"), 3000);  // Sync works
    ArnItem  notThere( base + "cli/notThere");
    notThere = "client";
    QTest::qWait( 300);
    QVERIFY( !ArnM::exist( base + "srv/notThere"));
    ArnM::destroyLinkLocal( base);
}


//// M1: clearArnList removes all entries of a priority, also when next to each other
void  UtNet::testClearArnList()
{
    ArnClient  c;
    c.addToArnList("h1", 1, 1);
    c.addToArnList("h2", 2, 1);
    c.addToArnList("h3", 3, 2);
    c.addToArnList("h4", 4, 1);
    c.addToArnList("h5", 5, 1);
    c.clearArnList( 1);
    ArnClient::HostList  list = c.arnList();
    QCOMPARE( list.size(), 1);
    QCOMPARE( list.at(0).addr, QString("h3"));
    c.clearArnList();
    QVERIFY( c.arnList().isEmpty());
}


//// M2: many mount points, add and remove, the rest still sync
void  UtNet::testMountPointsStable()
{
    const QString  base = "/ut/net/mounts/";
    newServer( false);
    startServer();
    newClient();
    for (int i = 0; i < 12; ++i)
        QVERIFY( client->addMountPoint( base + QString("cli%1/").arg(i), base + QString("srv%1/").arg(i)));
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    for (int i = 0; i < 12; i += 3)
        QVERIFY( client->removeMountPoint( base + QString("cli%1/").arg(i)));
    QList<ArnItem*>  items;
    for (int i = 1; i < 12; i += 3)
        items += new ArnItem( base + QString("cli%1/v").arg(i), this);
    QTest::qWait( 300);
    for (int k = 0; k < items.size(); ++k)
        *items.at(k) = QString("m%1").arg(k);
    for (int k = 0; k < items.size(); ++k) {
        ArnItem  srv( base + QString("srv%1/v").arg( 1 + 3 * k));
        QTRY_COMPARE_WITH_TIMEOUT( srv.toString(), QString("m%1").arg(k), 3000);
    }
    qDeleteAll( items);
}


//// M4: many queued but closed items don't stall or recurse, a later value arrives
void  UtNet::testSendNextDeadItems()
{
    const QString  base = "/ut/net/dead/";
    newServer( false);
    startServer();
    newClient( base);
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    ArnItem  last( base + "cli/last");
    QTest::qWait( 200);
    QList<ArnItem*>  items;
    for (int i = 0; i < 2000; ++i) {
        ArnItem*  it = new ArnItem( base + QString("cli/d%1").arg(i), this);
        *it = i;  // Queued
        items += it;
    }
    qDeleteAll( items);  // Closed while queued
    last = "done";
    ArnItem  srvLast( base + "srv/last");
    QTRY_COMPARE_WITH_TIMEOUT( srvLast.toString(), QString("done"), 10000);
}


void  UtNet::testQueueNumWrap_data()
{
    QTest::addColumn<bool>("nearMax");
    QTest::newRow("normal") << false;
    QTest::newRow("wrap")   << true;
}


//// M5: item and pipe flux keep their order, also when the queue number wraps
void  UtNet::testQueueNumWrap()
{
    QFETCH( bool, nearMax);
    const QString  base = QString("/ut/net/qn%1/").arg( nearMax ? "w" : "n");
    newServer( false);
    startServer();
    QStringList  got;
    QList<ArnItem*>  srvItems;
    for (int i = 1; i <= 5; ++i) {
        ArnItem*  it = new ArnItem( QString( base + "srv/v%1").arg(i), this);
        connect( it, QOverload<>::of( &ArnItem::changed), this, [&got, it]() { got += it->toString(); });
        srvItems += it;
    }
    ArnItem*  srvPipe = new ArnItem( this);
    srvPipe->setPipeMode().open( base + "srv/pipe!");
    connect( srvPipe, QOverload<>::of( &ArnItem::changed), this, [&got, srvPipe]() { got += srvPipe->toString(); });
    srvItems += srvPipe;

    newClient( base);
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QList<ArnItem*>  cliItems;
    for (int i = 1; i <= 5; ++i)  cliItems += new ArnItem( QString( base + "cli/v%1").arg(i), this);
    ArnItem*  cliPipe = new ArnItem( this);
    cliPipe->setPipeMode().open( base + "cli/pipe");
    QTest::qWait( 300);  // Sync done
    got.clear();

    if (nearMax)  UtPeek::clientQueueNumNearMax( client);
    QStringList  expect;
    for (int k = 1; k <= 10; ++k) {  // One event-loop turn, item and pipe flux interleaved
        QString  v = QString( nearMax ? "w" : "n") + QString::number( k);
        if (k & 1)  *cliItems.at( k / 2) = "v" + v;
        else        *cliPipe = "p" + v;
        expect += ((k & 1) ? "v" : "p") + v;
    }
    QTRY_COMPARE_WITH_TIMEOUT( got.size(), 10, 3000);
    QCOMPARE( got, expect);
    qDeleteAll( cliItems);  delete cliPipe;
    qDeleteAll( srvItems);
}


//// M8: anti congest overwrite only replaces messages of the same pipe (client send queue)
void  UtNet::testPipeOverwriteSamePipe()
{
    const QString  base = "/ut/net/ow/";
    newServer( false);
    startServer();
    newClient( base);
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    ArnPipe  pipeA( base + "cli/a");
    ArnPipe  pipeB( base + "cli/b");
    QTest::qWait( 300);  // Sync done
    dropServer();

    ARN_RegExp  rx("^ping\\b");
    pipeB = QByteArray("ping b");
    pipeA.setValueOverwrite( "ping a1", rx);
    pipeA.setValueOverwrite( "ping a2", rx);
    pipeA = QByteArray("data a");
    pipeA.setValueOverwrite( "ping a3", rx);
    QTest::qWait( 50);
    QCOMPARE( UtPeek::clientPipeQueueData( client), QStringList() << "ping b" << "ping a3" << "data a");

    ARN_RegExp  rx2("req-4711");  // Unanchored, must not replace pipe B either
    pipeB = QByteArray("req-4711 b");
    pipeA.setValueOverwrite( "req-4711 a1", rx2);
    pipeA.setValueOverwrite( "req-4711 a2", rx2);
    QTest::qWait( 50);
    QStringList  q = UtPeek::clientPipeQueueData( client);
    QVERIFY( q.contains("req-4711 b"));
    QVERIFY( q.contains("req-4711 a2"));
    QVERIFY( !q.contains("req-4711 a1"));
}


//// M8: a complex remote anti congest regexp is not used, the value is still delivered
void  UtNet::testRemoteRegexRefused()
{
    const QString  base = "/ut/net/rr/";
    UtErrCatch  err;
    newServer( false);
    startServer();
    QStringList  got;
    ArnItem  srvPipe;
    srvPipe.setPipeMode().open( base + "srv/p!");
    connect( &srvPipe, QOverload<>::of( &ArnItem::changed), this, [&got, &srvPipe]() { got += srvPipe.toString(); });
    newClient( base);
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    ArnPipe  pipe( base + "cli/p");
    QTest::qWait( 300);

    pipe.setValueOverwrite( "ping 1", ARN_RegExp("^ping\\b"));  // Safe, used
    QTRY_COMPARE_WITH_TIMEOUT( got.size(), 1, 3000);
    pipe.setValueOverwrite( "aaaa 2", ARN_RegExp("(a+)+$"));    // Unsafe at the server
    QTRY_COMPARE_WITH_TIMEOUT( got.size(), 2, 3000);
    pipe.setValueOverwrite( "aaaa 3", ARN_RegExp("(a|aa)*$"));  // Unsafe, logged once
    QTRY_COMPARE_WITH_TIMEOUT( got.size(), 3, 3000);
    QCOMPARE( got, QStringList() << "ping 1" << "aaaa 2" << "aaaa 3");
    QCOMPARE( err.count( ArnError::RemoteRegexRefused), 1);
}


//// M8: the pipe send queue is limited, the oldest records are dropped
void  UtNet::testPipeQueueMax()
{
    const QString  base = "/ut/net/pq/";
    UtErrCatch  err;
    newServer( false);
    startServer();
    newClient( base);
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QCOMPARE( client->pipeQueueMax(), Arn::pipeQueueMaxDefault);
    client->setPipeQueueMax( 10);
    ArnPipe  pipe( base + "cli/p");
    QTest::qWait( 300);
    dropServer();

    QStringList  expect;
    for (int i = 1; i <= 25; ++i) {
        pipe = QByteArray::number( i);
        if (i > 15)  expect += QString::number( i);
    }
    QTest::qWait( 50);
    QCOMPARE( UtPeek::clientPipeQueueData( client), expect);
    QCOMPARE( err.count( ArnError::PipeQueueOverflow), 1);  // Once per overflow episode
}


//// L9: deleting a connected list client must not start a reconnect
void  UtNet::testDeleteListClient()
{
    newServer( false);
    startServer();
    ArnClient*  c = new ArnClient;
    connect( c, &ArnClient::connectionStatusChanged, this, [this]( int stat, int) { stats += stat; });
    c->addToArnList("127.0.0.1", quint16( server->port()));
    c->addToArnList("127.0.0.1", quint16( server->port()));  // Second entry, next to try
    c->connectToArnList();
    QTRY_VERIFY_WITH_TIMEOUT( stats.contains( CS::Connected), 8000);
    stats.clear();
    delete c;
    QTest::qWait( 200);
    QVERIFY( !stats.contains( CS::Connecting));   // No reconnect
    QVERIFY( stats.isEmpty());  // L28: no status signals at all from the destructor
}


//// L9: close() on a list client must not start a reconnect
void  UtNet::testCloseListClient()
{
    newServer( false);
    startServer();
    newClient();
    client->addToArnList("127.0.0.1", quint16( server->port()));
    client->addToArnList("127.0.0.1", quint16( server->port()));
    client->connectToArnList();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    stats.clear();
    client->close();
    QTest::qWait( 500);
    QVERIFY( !stats.contains( CS::Connecting));
}


//// L9: after a lost connection the client reconnects
void  UtNet::testReconnectAfterLoss()
{
    newServer( false);
    startServer();
    quint16  port = quint16( server->port());
    newClient();
    client->setAutoConnect( true, 1);
    client->addToArnList("127.0.0.1", port);
    client->connectToArnList();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    dropServer();
    stats.clear();
    newServer( false);
    server->start( port, QHostAddress::LocalHost);
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 10000);
}


//// M13: ArnServerRemote counts sessions, and no crash when run outside newSession()
void  UtNet::testServerRemoteSession()
{
    UtErrCatch  err;
    newServer( false);
    startServer();
    ArnServerRemote  remote;
    remote.startUseServer( server);
    ArnItem  num( Arn::pathServer + "SessionNum/value");
    int  before = num.toInt();
    newClient();
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QTRY_COMPARE_WITH_TIMEOUT( num.toInt(), before + 1, 2000);

    int  nErr = err.texts.size();
    QVERIFY( QMetaObject::invokeMethod( &remote, "onNewSession"));  // getSession() is null now
    QCOMPARE( num.toInt(), before + 1);  // Not counted
    QCOMPARE( err.texts.size(), nErr + 1);
    client->close();
    QTest::qWait( 100);
}


QObject*  newUtNet()  { return new UtNet; }

#include "UtNet.moc"
