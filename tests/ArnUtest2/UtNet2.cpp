// ArnLib unit tests: more ArnServer <-> ArnClient over loopback in this process.
// Client and server share the one ArnM tree, so a client mounts base/cli/ to base/srv/.

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnServer.hpp>
#include <ArnInc/ArnServerRemote.hpp>
#include <ArnInc/ArnClient.hpp>
#include <ArnInc/ArnItem.hpp>
#include <ArnInc/ArnPipe.hpp>
#include <ArnInc/ArnMonitor.hpp>
#include <ArnInc/ArnError.hpp>
#include <ArnInc/XStringMap.hpp>
#include <ArnInc/ArnLib.hpp>
#include "ArnSync.hpp"
#include <QtTest>
#include <QSignalSpy>
#include <QPointer>

using Arn::XStringMap;
typedef ArnClient::ConnectStat  CS;
typedef ArnSync::MessageType  MT;


class UtNet2 : public QObject
{
    Q_OBJECT

    ArnServer*  server = nullptr;
    ArnClient*  client = nullptr;
    QPointer<ArnServerSession>  session;  // Latest server session
    QList<int>  stats;
    QList<int>  loginCodes;
    QString  loginUser;
    QString  loginPw;

    bool  isConnected()  const  { return !stats.isEmpty() && (stats.last() == CS::Connected); }

    void  newServer( bool demandLogin = false)
    {
        server = new ArnServer( ArnServer::Type::NetSync, this);
        server->setDemandLogin( demandLogin);
        server->setEncryptPolicy( Arn::EncryptPolicy::PreferNo);
        server->addAccess("rw", "pw", Arn::Allow::All);
        server->addAccess("ro", "pw", Arn::Allow::Read);
        server->addAccess("none", "pw", Arn::Allow::None);
        connect( server, &ArnServer::newSession, this, [this]() { session = server->getSession(); });
    }

    void  newClient( const QString& base = QString(), const QString& user = "rw")
    {
        loginUser = user;
        loginPw   = "pw";
        client = new ArnClient( this);
        client->setEncryptPolicy( Arn::EncryptPolicy::PreferNo);
        if (!base.isEmpty())
            client->addMountPoint( base + "cli/", base + "srv/");
        connect( client, &ArnClient::connectionStatusChanged, this, [this]( int stat, int) { stats += stat; });
        connect( client, &ArnClient::loginRequired, this, [this]( int code) {
            loginCodes += code;
            if ((code == 0) && !loginUser.isEmpty())
                client->loginToArn( loginUser, loginPw);
        });
    }

    void  connectClient()
    {
        client->connectToArn("127.0.0.1", quint16( server->port()));
    }

    //// Server, client with base mount, connected
    void  setupConnected( const QString& base, bool demandLogin = false, const QString& user = "rw")
    {
        newServer( demandLogin);
        server->start( 0, QHostAddress::LocalHost);
        newClient( base, user);
        connectClient();
        QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    }

    //// The session path for the only session of ArnServerRemote
    static QString  sessionPath()
    {
        QStringList  sessions = ArnM::items( Arn::pathServerSessions);
        return sessions.size() == 1 ? Arn::pathServerSessions + sessions.at(0) : QString();
    }

private slots:
    void  init();
    void  cleanup();

    void  testCommands();
    void  testCommandReply2();
    void  testCommandReply2Err();
    void  testWhoIAm();
    void  testWhoIAmAfterLogin();
    void  testChatAndKill();
    void  testTraffic();
    void  testReadOnlyUser();
    void  testFreePath();
    void  testFreePathSync();
    void  testLoginKeyRounds();
    void  testSyncMode_data();
    void  testSyncMode();
    void  testNullNotSynced();
    void  testAutoDestroy();
    void  testAtomicOpOverNet();
    void  testRemoteKillDone();
    void  testServerSettings();
    void  testRemoteDeletedSessionFolder();
    void  testDestroyGlobalLocal();
    void  testAtomicOpNet();
    void  testBiDirNet();
    void  testMonitorNet();
    void  testMonitorNoAccess();
    void  testRealOverNetToInt();
    void  testClientDeleteNoSignals();
    void  testServerStartTwice();
    void  testServerDeleteNoDeadlock();
    void  testRegisterClient();
    void  testMountPointAfterDestroy();
    void  testMountPointPrefix();
    void  testReconnectWhileConnected_data();
    void  testReconnectWhileConnected();
    void  testHostListServerClose();
};


void  UtNet2::init()
{
    stats.clear();  loginCodes.clear();
}


void  UtNet2::cleanup()
{
    if (client) { client->close();  delete client;  client = nullptr; }
    QTest::qWait( 50);
    delete server;  server = nullptr;
    QTest::qWait( 50);
    ArnM::destroyLink("/ut/net2/");
}


//// ls, get, set and version commands
void  UtNet2::testCommands()
{
    const QString  base = "/ut/net2/cmd/";
    ArnM::setValue( base + "srv/a", 1);
    ArnM::setValue( base + "srv/sub/b", 2);
    setupConnected( QString());

    QSignalSpy  spyLs( client, SIGNAL(replyLs(QStringList,QString)));
    QSignalSpy  spyGet( client, SIGNAL(replyGet(QString,QString)));
    QSignalSpy  spyVer( client, SIGNAL(replyVer(QString)));

    client->commandLs( base + "srv/");
    QTRY_COMPARE_WITH_TIMEOUT( spyLs.count(), 1, 3000);
    QStringList  items = spyLs.at(0).at(0).toStringList();
    items.sort();
    QCOMPARE( items, QStringList() << "a" << "sub/");
    QCOMPARE( spyLs.at(0).at(1).toString(), QString( base + "srv/"));

    client->commandSet( base + "srv/a", "set by cmd");
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString( base + "srv/a"), QString("set by cmd"), 3000);

    client->commandGet( base + "srv/sub/b");
    QTRY_COMPARE_WITH_TIMEOUT( spyGet.count(), 1, 3000);
    QCOMPARE( spyGet.at(0).at(0).toString(), QString("2"));
    QCOMPARE( spyGet.at(0).at(1).toString(), QString( base + "srv/sub/b"));

    client->commandVersion();
    QTRY_COMPARE_WITH_TIMEOUT( spyVer.count(), 1, 3000);
    QVERIFY( !spyVer.at(0).at(0).toString().isEmpty());
}


//// reply2Get, reply2Set and reply2Ls with decoded value and stat
void  UtNet2::testCommandReply2()
{
    const QString  base = "/ut/net2/cmd2/";
    ArnM::setValue( base + "srv/int", 42);
    ArnM::setValue( base + "srv/ba", QByteArray("\x01\x02" "bytes"));
    ArnM::setValue( base + "srv/date", QVariant( QDate( 2026, 12, 3)));
    ArnM::setValue( base + "srv/point", QVariant( QPoint( 3, 4)));
    ArnM::setValue( base + "srv/sub/b", 2);
    ArnItem  nullItem( base + "srv/null");  // Exists, but no value
    setupConnected( QString());

    QSignalSpy  spyGet( client, SIGNAL(reply2Get(QVariant,QString,int)));
    QSignalSpy  spySet( client, SIGNAL(reply2Set(QString,int)));
    QSignalSpy  spyLs( client, SIGNAL(reply2Ls(QStringList,QString,int)));

    //// ls
    client->commandLs( base + "srv/sub/");
    QTRY_COMPARE_WITH_TIMEOUT( spyLs.count(), 1, 3000);
    QCOMPARE( spyLs.at(0).at(0).toStringList(), QStringList() << "b");
    QCOMPARE( spyLs.at(0).at(1).toString(), QString( base + "srv/sub/"));
    QCOMPARE( spyLs.at(0).at(2).toInt(), int( ArnError::Ok));

    client->commandLs( base + "srv/nofolder/");
    QTRY_COMPARE_WITH_TIMEOUT( spyLs.count(), 2, 3000);
    QVERIFY( spyLs.at(1).at(0).toStringList().isEmpty());
    QCOMPARE( spyLs.at(1).at(1).toString(), QString( base + "srv/nofolder/"));
    QCOMPARE( spyLs.at(1).at(2).toInt(), int( ArnError::NotFound));

    //// set, also strings conflicting with export code
    const QStringList  setValues = QStringList() << "plain" << "\tTab first" << QString::fromUtf8("\xc3\xa5\xc3\xa4\xc3\xb6");
    for (int i = 0; i < setValues.size(); ++i) {
        client->commandSet( base + "srv/str", setValues.at(i));
        QTRY_COMPARE_WITH_TIMEOUT( spySet.count(), i + 1, 3000);
        QCOMPARE( spySet.at(i).at(0).toString(), QString( base + "srv/str"));
        QCOMPARE( spySet.at(i).at(1).toInt(), int( ArnError::Ok));
        QCOMPARE( ArnM::valueString( base + "srv/str"), setValues.at(i));

        client->commandGet( base + "srv/str");
        QTRY_COMPARE_WITH_TIMEOUT( spyGet.count(), i + 1, 3000);
        QCOMPARE( spyGet.at(i).at(0).value<QVariant>(), QVariant( setValues.at(i)));
        QCOMPARE( spyGet.at(i).at(1).toString(), QString( base + "srv/str"));
        QCOMPARE( spyGet.at(i).at(2).toInt(), int( ArnError::Ok));
    }
    spyGet.clear();

    //// get of different types
    QList<QPair<QString,QVariant>>  gets;
    gets << qMakePair( QString("int"),   QVariant( QString("42")))  // Int is exported as text
         << qMakePair( QString("ba"),    QVariant( QByteArray("\x01\x02" "bytes")))
         << qMakePair( QString("date"),  QVariant( QDate( 2026, 12, 3)))
         << qMakePair( QString("point"), QVariant( QPoint( 3, 4)))
         << qMakePair( QString("null"),  QVariant());
    for (int i = 0; i < gets.size(); ++i) {
        client->commandGet( base + "srv/" + gets.at(i).first);
        QTRY_COMPARE_WITH_TIMEOUT( spyGet.count(), i + 1, 3000);
        QVariant  value = spyGet.at(i).at(0).value<QVariant>();
        QCOMPARE( value, gets.at(i).second);
        QCOMPARE( value.isValid(), gets.at(i).second.isValid());
        QCOMPARE( spyGet.at(i).at(1).toString(), QString( base + "srv/" + gets.at(i).first));
        QCOMPARE( spyGet.at(i).at(2).toInt(), int( ArnError::Ok));
    }

    //// get of missing path, not created although client has Create right
    spyGet.clear();
    const QString  missing = base + "srv/notThere";
    client->commandGet( missing);
    QTRY_COMPARE_WITH_TIMEOUT( spyGet.count(), 1, 3000);
    QVERIFY( !spyGet.at(0).at(0).value<QVariant>().isValid());
    QCOMPARE( spyGet.at(0).at(1).toString(), missing);
    QCOMPARE( spyGet.at(0).at(2).toInt(), int( ArnError::NotFound));
    QVERIFY( !ArnM::exist( missing));
}


//// Server error record (no Write right) gives reply2Set with stat and last path
void  UtNet2::testCommandReply2Err()
{
    const QString  base = "/ut/net2/cmd2err/";
    ArnM::setValue( base + "srv/v", QString("server"));
    setupConnected( QString(), true, "ro");

    QSignalSpy  spyGet( client, SIGNAL(reply2Get(QVariant,QString,int)));
    QSignalSpy  spySet( client, SIGNAL(reply2Set(QString,int)));

    client->commandSet( base + "srv/v", "client");
    QTRY_COMPARE_WITH_TIMEOUT( spySet.count(), 1, 3000);
    QCOMPARE( spySet.at(0).at(0).toString(), QString( base + "srv/v"));
    QCOMPARE( spySet.at(0).at(1).toInt(), int( ArnError::OpNotAllowed));
    QCOMPARE( ArnM::valueString( base + "srv/v"), QString("server"));

    //// Next command is still ok
    client->commandGet( base + "srv/v");
    QTRY_COMPARE_WITH_TIMEOUT( spyGet.count(), 1, 3000);
    QCOMPARE( spyGet.at(0).at(0).value<QVariant>(), QVariant( QString("server")));
    QCOMPARE( spyGet.at(0).at(2).toInt(), int( ArnError::Ok));
    QCOMPARE( spySet.count(), 1);
}


//// WhoIAm is exchanged both ways at connect
void  UtNet2::testWhoIAm()
{
    newServer();
    XStringMap  srvWho;
    srvWho.add("Name", "UtServer");
    server->setWhoIAm( srvWho);
    server->start( 0, QHostAddress::LocalHost);
    newClient();
    XStringMap  cliWho;
    cliWho.add("Name", "UtClient");
    client->setWhoIAm( cliWho);
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);

    QTRY_COMPARE_WITH_TIMEOUT( client->remoteWhoIAm().valueString("Name"), QString("UtServer"), 3000);
    QVERIFY( session);
    QTRY_COMPARE_WITH_TIMEOUT( session->remoteWhoIAm().valueString("Name"), QString("UtClient"), 3000);
}


//// H8: ArnServerRemote creates the WhoIAm paths only for an authorized session
void  UtNet2::testWhoIAmAfterLogin()
{
    XStringMap  cliWho;
    cliWho.add("Agent", "UtClient");

    for (int run = 0; run < 3; ++run) {  // 0: no login demanded, 1: not logged in, 2: logged in
        newServer( run > 0);
        server->start( 0, QHostAddress::LocalHost);
        ArnServerRemote  remote;
        remote.startUseServer( server);
        newClient( QString(), (run == 1) ? QString() : QString("rw"));
        client->setWhoIAm( cliWho);
        connectClient();
        if (run == 1)
            QTRY_VERIFY_WITH_TIMEOUT( loginCodes.contains( 0), 8000);
        else
            QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
        QTRY_VERIFY_WITH_TIMEOUT( !sessionPath().isEmpty(), 3000);
        QString  sPath = sessionPath();
        QTRY_VERIFY_WITH_TIMEOUT( ArnM::valueString( sPath + "name").contains("UtClient"), 3000);

        if (run == 1) {
            QTest::qWait( 200);
            QVERIFY( !ArnM::exist( sPath + "Agent/value"));
            QVERIFY( !ArnM::exist( sPath + "LoginName/value"));
        }
        else {
            QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString( sPath + "Agent/value"), QString("UtClient"), 3000);
        }
        if (run == 2)
            QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString( sPath + "LoginName/value"), QString("rw"), 3000);

        cleanup();
        init();
        QTRY_VERIFY_WITH_TIMEOUT( sessionPath().isEmpty(), 3000);
    }
}


//// Chat both ways and kill countdown with abort, via ArnServerRemote
void  UtNet2::testChatAndKill()
{
    newServer();
    server->start( 0, QHostAddress::LocalHost);
    ArnServerRemote  remote;
    remote.startUseServer( server);
    newClient();
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QTRY_VERIFY_WITH_TIMEOUT( !sessionPath().isEmpty(), 3000);
    QString  sPath = sessionPath();
    QVERIFY( session);

    //// Client -> server
    QSignalSpy  spyMsg( session.data(), SIGNAL(messageReceived(int,QByteArray)));
    ArnPipe  chatReq;
    QVERIFY( chatReq.open( sPath + "Chat"));
    QStringList  chatLog;
    connect( &chatReq, &ArnPipe::changed, this,
             [&chatLog]( const QByteArray& t) { chatLog += QString::fromUtf8( t); });
    client->chatSend("hello server", 2);  // prioType: 1 = prio, 2 = normal
    QTRY_COMPARE_WITH_TIMEOUT( spyMsg.count(), 1, 3000);
    QCOMPARE( spyMsg.at(0).at(0).toInt(), int( MT::ChatNormal));
    QCOMPARE( spyMsg.at(0).at(1).toByteArray(), QByteArray("hello server"));
    QTRY_VERIFY_WITH_TIMEOUT( chatLog.contains("Client ==>hello server"), 3000);

    //// Server -> client
    QSignalSpy  spyChat( client, SIGNAL(chatReceived(QString,int)));
    chatReq = QByteArray("hello client");
    QTRY_COMPARE_WITH_TIMEOUT( spyChat.count(), 1, 3000);
    QCOMPARE( spyChat.at(0).at(0).toString(), QString("hello client"));
    QCOMPARE( spyChat.at(0).at(1).toInt(), 2);  // Normal

    //// Kill countdown, then abort from client
    ArnItem  kill( sPath + "Kill/value");
    kill = int( ArnServerRemoteSessionKillMode::Delay60Sec);
    QTRY_VERIFY_WITH_TIMEOUT( spyChat.count() >= 2, 3000);
    QVERIFY2( spyChat.last().at(0).toString().contains("countdown started"),
              qPrintable( spyChat.last().at(0).toString()));
    QCOMPARE( spyChat.last().at(1).toInt(), 1);  // Prio
    client->abortKillRequest();
    QTRY_COMPARE_WITH_TIMEOUT( kill.toInt(), int( ArnServerRemoteSessionKillMode::Off), 3000);
    QTRY_VERIFY_WITH_TIMEOUT( chatLog.join(" ").contains("Abort request from client"), 3000);
}


//// Traffic counters grow at both ends
void  UtNet2::testTraffic()
{
    const QString  base = "/ut/net2/traffic/";
    setupConnected( base);
    quint64  in0 = 0, out0 = 0;
    QVERIFY( client->getTraffic( in0, out0));
    QString  data;  // Varied, repeats are compressed by the XStringMap coding
    for (int i = 0; data.size() < 1000; ++i)
        data += QString::number( i * 7919);
    ArnItem  v( base + "cli/v");
    v = data;
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString( base + "srv/v"), data, 3000);
    quint64  in1 = 0, out1 = 0;
    QVERIFY( client->getTraffic( in1, out1));
    QVERIFY( out1 >= out0 + 1000);
    QVERIFY( in1 > 0);
    QVERIFY( session);
    quint64  sIn = 0, sOut = 0;
    QVERIFY( session->getTraffic( sIn, sOut));
    QVERIFY( sIn >= 1000);
}


//// A Read only user gets server values but can't write
void  UtNet2::testReadOnlyUser()
{
    const QString  base = "/ut/net2/ro/";
    ArnM::setValue( base + "srv/v", QString("server"));
    setupConnected( base, true, "ro");
    QVERIFY( session);
    QCOMPARE( session->loginUserName(), QString("ro"));
    QVERIFY( session->getAllow().is( Arn::Allow::Read));
    QVERIFY( !session->getAllow().is( Arn::Allow::Write));

    ArnItem  cli( base + "cli/v");
    QTRY_COMPARE_WITH_TIMEOUT( cli.toString(), QString("server"), 3000);
    cli = "client";
    QTest::qWait( 300);
    QCOMPARE( ArnM::valueString( base + "srv/v"), QString("server"));

    ArnM::setValue( base + "srv/v", QString("server2"));
    QTRY_COMPARE_WITH_TIMEOUT( cli.toString(), QString("server2"), 3000);
}


//// A free path can be read (get, ls) before login, other paths can't
void  UtNet2::testFreePath()
{
    const QString  base = "/ut/net2/free/";
    ArnM::setValue( base + "srv/pub/v", QString("public"));
    ArnM::setValue( base + "srv/secret", QString("secret"));
    newServer( true);
    server->addFreePath( base + "srv/pub/");
    QVERIFY( server->freePaths().contains( base + "srv/pub/"));  // Also the default Legal path
    server->start( 0, QHostAddress::LocalHost);
    newClient( QString(), QString());  // No login
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( loginCodes.contains( 0), 8000);
    QTRY_VERIFY_WITH_TIMEOUT( client->freePaths().contains( base + "srv/pub/"), 3000);

    QSignalSpy  spyGet( client, SIGNAL(replyGet(QString,QString)));
    QSignalSpy  spyLs( client, SIGNAL(replyLs(QStringList,QString)));
    client->commandGet( base + "srv/pub/v");
    QTRY_COMPARE_WITH_TIMEOUT( spyGet.count(), 1, 3000);
    QCOMPARE( spyGet.at(0).at(0).toString(), QString("public"));
    client->commandLs( base + "srv/pub/");
    QTRY_COMPARE_WITH_TIMEOUT( spyLs.count(), 1, 3000);
    QCOMPARE( spyLs.at(0).at(0).toStringList(), QStringList() << "v");

    client->commandGet( base + "srv/secret");
    QTest::qWait( 300);
    for (int i = 0; i < spyGet.count(); ++i)
        QVERIFY( spyGet.at(i).at(0).toString() != "secret");
    QVERIFY( !isConnected());
}


//// An empty login (cancel) syncs the free paths only, a later login syncs everything
void  UtNet2::testFreePathSync()
{
    const QString  base = "/ut/net2/freesync/";
    ArnM::setValue( base + "srv/pub/v", QString("public"));
    ArnM::setValue( base + "srv/pub/num", 1);
    ArnM::setValue( base + "srv/secret", QString("secret"));
    newServer( true);
    server->addFreePath( base + "srv/pub/");
    server->start( 0, QHostAddress::LocalHost);
    newClient( base, QString());  // No login
    ArnItem  early( base + "cli/pub/v");  // Opened before the connection
    ArnItem  secret( base + "cli/secret");
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( loginCodes.contains(0), 8000);
    QTest::qWait( 200);
    QVERIFY( early.toString().isEmpty());  // Nothing is synced until the choice is made

    client->loginToArn( QString(), QString());
    QTRY_COMPARE_WITH_TIMEOUT( early.toString(), QString("public"), 3000);

    ArnMonitor  mon;
    QSignalSpy  spyFound( &mon, SIGNAL(arnChildFound(QString)));
    QSignalSpy  spyDel( &mon, SIGNAL(arnChildDeleted(QString)));
    QVERIFY( mon.start( base + "cli/pub/", client));
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 2, 3000);
    ArnItem  num( base + "cli/pub/num");  // Opened when not logged in
    QTRY_COMPARE_WITH_TIMEOUT( num.toInt(), 1, 3000);

    ArnM::setValue( base + "srv/pub/num", 2);
    QTRY_COMPARE_WITH_TIMEOUT( num.toInt(), 2, 3000);
    ArnM::setValue( base + "srv/pub/new", 3);
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 3, 3000);
    ArnM::destroyLink( base + "srv/pub/new");
    QTRY_COMPARE_WITH_TIMEOUT( spyDel.count(), 1, 3000);

    //// Read only, and nothing outside the free paths
    num.setValue( 10);
    num.addValue( 5);
    ArnMonitor  monAll;
    QVERIFY( !monAll.start( base + "cli/", client));
    QTest::qWait( 300);
    QCOMPARE( ArnM::valueInt( base + "srv/pub/num"), 2);
    QVERIFY( secret.toString().isEmpty());
    QVERIFY( !isConnected());

    //// Login on the same connection
    client->loginToArn("rw", "pw");
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QTRY_COMPARE_WITH_TIMEOUT( secret.toString(), QString("secret"), 3000);
    num.setValue( 20);
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt( base + "srv/pub/num"), 20, 3000);
    ArnM::setValue( base + "srv/pub/v", QString("after"));
    QTRY_COMPARE_WITH_TIMEOUT( early.toString(), QString("after"), 3000);
    ArnM::setValue( base + "srv/pub/late", 4);
    QTRY_VERIFY_WITH_TIMEOUT( !spyFound.isEmpty()
                              && (spyFound.last().at(0).toString() == base + "cli/pub/late"), 3000);
}


//// Server rounds below the client minimum are refused (code 5), ok after lowering the minimum
void  UtNet2::testLoginKeyRounds()
{
    newServer( true);
    server->setLoginKeyRounds( 5000);
    QCOMPARE( server->loginKeyRounds(), 5000);
    server->start( 0, QHostAddress::LocalHost);
    newClient();
    QCOMPARE( client->loginKeyRoundsMin(), int( Arn::loginKeyRoundsDefault));
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( loginCodes.contains( 5), 8000);
    QVERIFY( !isConnected());
    client->close();
    delete client;  client = nullptr;

    stats.clear();  loginCodes.clear();
    newClient();
    client->setLoginKeyRoundsMin( 5000);
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
}


void  UtNet2::testSyncMode_data()
{
    QTest::addColumn<int>("mode");
    QTest::addColumn<bool>("cliMaster");      // setMaster() on the client item
    QTest::addColumn<bool>("cliUpdate");      // Client local update before connect
    QTest::addColumn<QString>("expect");      // Value at both ends after connect

    QTest::newRow("std no update")    << int( ArnClient::SyncMode::StdAutoMaster)  << false << false << "srv";
    QTest::newRow("std local update") << int( ArnClient::SyncMode::StdAutoMaster)  << false << true  << "cli";
    QTest::newRow("std master")       << int( ArnClient::SyncMode::StdAutoMaster)  << true  << true  << "cli";
    QTest::newRow("explicit update")  << int( ArnClient::SyncMode::ExplicitMaster) << false << true  << "srv";
    QTest::newRow("explicit master")  << int( ArnClient::SyncMode::ExplicitMaster) << true  << true  << "cli";
    QTest::newRow("implicit update")  << int( ArnClient::SyncMode::ImplicitMaster) << false << true  << "cli";
}


//// Who wins at connect when both ends have a value (doc: ClientSyncMode)
void  UtNet2::testSyncMode()
{
    QFETCH( int, mode);  QFETCH( bool, cliMaster);  QFETCH( bool, cliUpdate);  QFETCH( QString, expect);
    const QString  base = "/ut/net2/smode/";
    ArnM::setValue( base + "srv/v", QString("srv"));
    newServer();
    server->start( 0, QHostAddress::LocalHost);
    newClient( base);
    client->setSyncMode( ArnClient::SyncMode::fromInt( mode));
    QCOMPARE( int( client->syncMode().e), mode);

    ArnItem  cli;
    if (cliMaster)  cli.setMaster();
    QVERIFY( cli.open( base + "cli/v"));
    if (cliUpdate)  cli = "cli";
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QTRY_COMPARE_WITH_TIMEOUT( cli.toString(), expect, 3000);
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString( base + "srv/v"), expect, 3000);
    QTest::qWait( 100);
    QCOMPARE( cli.toString(), expect);
    QCOMPARE( ArnM::valueString( base + "srv/v"), expect);
}


//// StdAutoMaster: a Null client value doesn't overwrite the server, server Null takes the client value
void  UtNet2::testNullNotSynced()
{
    const QString  base = "/ut/net2/null/";
    ArnM::setValue( base + "srv/a", QString("srvA"));
    newServer();
    server->start( 0, QHostAddress::LocalHost);
    newClient( base);
    ArnItem  a;
    a.setMaster();  // Master, but Null: temporary slave
    QVERIFY( a.open( base + "cli/a"));
    ArnItem  b;
    b.setMaster();
    QVERIFY( b.open( base + "cli/b"));
    b = "cliB";     // Server has nothing (Null)
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QTRY_COMPARE_WITH_TIMEOUT( a.toString(), QString("srvA"), 3000);
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString( base + "srv/b"), QString("cliB"), 3000);
    QCOMPARE( ArnM::valueString( base + "srv/a"), QString("srvA"));
}


//// AutoDestroy item: the server object is destroyed when the client closes
void  UtNet2::testAutoDestroy()
{
    const QString  base = "/ut/net2/autod/";
    setupConnected( base);
    ArnItem  ad;
    ad.setAutoDestroy();
    QVERIFY( ad.open( base + "cli/ad"));
    QVERIFY( ad.isAutoDestroy());
    ad = "x";
    ArnItem  keep( base + "cli/keep");
    keep = "y";
    QTRY_VERIFY_WITH_TIMEOUT( ArnM::exist( base + "srv/ad"), 3000);
    QTRY_VERIFY_WITH_TIMEOUT( ArnM::exist( base + "srv/keep"), 3000);

    client->close();
    QTRY_VERIFY_WITH_TIMEOUT( !ArnM::exist( base + "srv/ad"), 3000);
    QVERIFY( ArnM::exist( base + "srv/keep"));
}


//// Global destroy at the client also destroys at the server, local destroy doesn't
void  UtNet2::testDestroyGlobalLocal()
{
    const QString  base = "/ut/net2/destr/";
    setupConnected( base);
    ArnItem  g( base + "cli/g");
    ArnItem  l( base + "cli/l");
    g = 1;
    l = 2;
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt( base + "srv/g"), 1, 3000);
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt( base + "srv/l"), 2, 3000);

    ArnM::destroyLink( base + "cli/g");
    QTRY_VERIFY_WITH_TIMEOUT( !ArnM::exist( base + "srv/g"), 3000);
    ArnM::destroyLinkLocal( base + "cli/l");
    QTest::qWait( 300);
    QVERIFY( !ArnM::exist( base + "cli/l"));
    QVERIFY( ArnM::exist( base + "srv/l"));

    //// Server side destroy reaches the client
    ArnItem  s( base + "cli/s");
    s = 3;
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt( base + "srv/s"), 3, 3000);
    ArnM::destroyLink( base + "srv/s");
    QTRY_VERIFY_WITH_TIMEOUT( !s.isOpen(), 3000);
}


//// Atomic ops from the client are done at the server object
void  UtNet2::testAtomicOpNet()
{
    const QString  base = "/ut/net2/atom/";
    ArnM::setValue( base + "srv/v", 0x0F);
    setupConnected( base);
    ArnItem  cli( base + "cli/v");
    QTRY_COMPARE_WITH_TIMEOUT( cli.toInt(), 0x0F, 3000);

    cli.setBits( 0xF0, 0x30);
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt( base + "srv/v"), 0x3F, 3000);
    cli.addValue( 1);
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt( base + "srv/v"), 0x40, 3000);
    QTRY_COMPARE_WITH_TIMEOUT( cli.toInt(), 0x40, 3000);
}


//// BiDir object: requester at the client, provider at the server
void  UtNet2::testBiDirNet()
{
    const QString  base = "/ut/net2/bidir/";
    setupConnected( base);
    ArnItem  pv( base + "srv/v!");
    pv.setIgnoreSameValue( false);
    ArnItem  req;
    QVERIFY( req.open( base + "cli/v"));
    req.setBiDirMode();
    QTRY_VERIFY_WITH_TIMEOUT( pv.isBiDirMode(), 3000);

    req = "request";
    QTRY_COMPARE_WITH_TIMEOUT( pv.toString(), QString("request"), 3000);
    pv = "answer";
    QTRY_COMPARE_WITH_TIMEOUT( req.toString(), QString("answer"), 3000);
}


//// ArnMonitor via the client sees server side children
void  UtNet2::testMonitorNet()
{
    const QString  base = "/ut/net2/mon/";
    ArnM::setValue( base + "srv/old", 1);
    setupConnected( base);
    ArnMonitor  mon;
    QSignalSpy  spyFound( &mon, SIGNAL(arnChildFound(QString)));
    QSignalSpy  spyDel( &mon, SIGNAL(arnChildDeleted(QString)));
    QVERIFY( mon.start( base + "cli/", client));
    QCOMPARE( mon.client(), client);

    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 1, 3000);
    QCOMPARE( spyFound.at(0).at(0).toString(), QString( base + "cli/old"));

    ArnM::setValue( base + "srv/new", 2);
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 2, 3000);
    QCOMPARE( spyFound.at(1).at(0).toString(), QString( base + "cli/new"));

    ArnM::destroyLink( base + "srv/old");
    QTRY_COMPARE_WITH_TIMEOUT( spyDel.count(), 1, 3000);
    QCOMPARE( spyDel.at(0).at(0).toString(), QString( base + "cli/old"));
}


//// L18: monitor start fails when the client isn't allowed the path (no net item)
void  UtNet2::testMonitorNoAccess()
{
    const QString  base = "/ut/net2/monna/";
    ArnM::setValue( base + "srv/old", 1);
    setupConnected( base, true, "none");
    ArnMonitor  mon;
    QSignalSpy  spyFound( &mon, SIGNAL(arnChildFound(QString)));
    QVERIFY( !mon.start( base + "cli/", client));
    QTest::qWait( 300);
    QCOMPARE( spyFound.count(), 0);
}


//// L21: a real sent over the net arrives as text, toInt() and toBool() still give the truncated value
void  UtNet2::testRealOverNetToInt()
{
    const QString  base = "/ut/net2/realint/";
    setupConnected( base);

    ArnItem  srv( base + "srv/c2s");
    ArnItem  cli( base + "cli/c2s");
    cli = ARNREAL( 3.7);
    QTRY_COMPARE_WITH_TIMEOUT( srv.toString(), QString("3.7"), 3000);
    QCOMPARE( srv.toInt(), 3);
    QCOMPARE( srv.toBool(), true);

    ArnItem  cli2( base + "cli/s2c");
    QTest::qWait( 100);  // Synced before the server write
    ArnItem  srv2( base + "srv/s2c");
    srv2 = ARNREAL( -2.5);
    QTRY_COMPARE_WITH_TIMEOUT( cli2.toString(), QString("-2.5"), 3000);
    QCOMPARE( cli2.toInt(), -2);
    QCOMPARE( cli2.toBool(), true);
}


//// L28: deleting a connected client emits no status signals from its destructor
void  UtNet2::testClientDeleteNoSignals()
{
    setupConnected("/ut/net2/cdel/");
    int  nTcpDis = 0;
    connect( client, &ArnClient::tcpDisConnected, this, [&nTcpDis]() { ++nTcpDis; });

    int  nStat = stats.size();
    delete client;
    client = nullptr;
    QCOMPARE( stats.size(), nStat);  // No connectionStatusChanged from the destructor
    QCOMPARE( nTcpDis, 0);
    QTest::qWait( 100);  // Server side sees the close
}


//// N3: a second start is refused, the server keeps working
void  UtNet2::testServerStartTwice()
{
    newServer();
    server->start( 0, QHostAddress::LocalHost);
    int  port = server->port();
    QVERIFY( port > 0);

    int  nAlreadyOpen = 0;
    QMetaObject::Connection  con = connect( &ArnM::instance(), &ArnM::errorLogSig, this,
                                            [&nAlreadyOpen]( const QString&, uint code, void*) {
        if (code == uint( ArnError::AlreadyOpen))  ++nAlreadyOpen;
    });
    server->start( 0, QHostAddress::LocalHost);  // Again
    disconnect( con);
    QCOMPARE( nAlreadyOpen, 1);
    QCOMPARE( server->port(), port);

    newClient();
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
}


//// L13: a server side folder delete does not lock the client while the local folder is destroyed.
/// Here the monitorClosed slot uses the client (e.g. to restart the monitor).
void  UtNet2::testServerDeleteNoDeadlock()
{
    const QString  base = "/ut/net2/srvdel/";
    ArnM::setValue( base + "srv/sub/v", 1);
    setupConnected( base);
    ArnMonitor  mon;
    QSignalSpy  spyFound( &mon, SIGNAL(arnChildFound(QString)));
    QVERIFY( mon.start( base + "cli/sub/", client));
    QTRY_COMPARE_WITH_TIMEOUT( spyFound.count(), 1, 3000);

    int  closedCount = 0;
    QString  localMount, remoteMount;
    connect( &mon, &ArnMonitor::monitorClosed, this, [&]() {
        client->getLocalRemotePath( base + "cli/sub/", localMount, remoteMount);  // Locks the client
        ++closedCount;
    });
    ArnM::destroyLink( base + "srv/sub/");
    QTRY_COMPARE_WITH_TIMEOUT( closedCount, 1, 3000);
    QCOMPARE( localMount, QString( base + "cli/"));
    QCOMPARE( remoteMount, QString( base + "srv/"));
}


//// registerClient makes the client available by id
void  UtNet2::testRegisterClient()
{
    ArnClient  c;
    QVERIFY( !ArnClient::getClient("utNet2Client"));
    c.registerClient("utNet2Client");
    QCOMPARE( c.id(), QString("utNet2Client"));
    QCOMPARE( ArnClient::getClient("utNet2Client"), &c);

    ArnMonitor  mon;
    mon.setClient("utNet2Client");
    QCOMPARE( mon.client(), &c);
    QCOMPARE( mon.clientId(), QString("utNet2Client"));
}


//// The client mount point still works after its local folder has been destroyed
void  UtNet2::testMountPointAfterDestroy()
{
    const QString  base = "/ut/net2/mpdestr/";
    setupConnected( base);
    {
        ArnItem  old( base + "cli/old");
        old = "o";
        QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString( base + "srv/old"), QString("o"), 3000);
    }

    ArnM::destroyLink( base + "cli/");
    QTRY_VERIFY_WITH_TIMEOUT( !ArnM::exist( base + "srv/old"), 3000);  // Global destroy at server
    QTest::qWait( 300);  // Let the echoed delete from the server pass

    ArnItem  fresh( base + "cli/new");
    fresh = "n";
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString( base + "srv/new"), QString("n"), 3000);
    QVERIFY( !client->addMountPoint( base + "cli/", base + "srv/"));  // Mount point is still there
}


//// L14: mount points are folder paths, "/a" is not a prefix of "/ab"
void  UtNet2::testMountPointPrefix()
{
    const QString  base = "/ut/net2/mpprefix/";
    ArnClient  c;
    QVERIFY( c.addMountPoint( base + "cli/a", base + "srv/a"));
    QVERIFY( c.addMountPoint( base + "cli/ab", base + "srv/ab"));  // Exclusive to "cli/a"
    QVERIFY( !c.addMountPoint( base + "cli/a/sub"));  // Within "cli/a"

    QString  localMount, remoteMount;
    QVERIFY( c.getLocalRemotePath( base + "cli/ab/v", localMount, remoteMount));
    QCOMPARE( localMount, QString( base + "cli/ab/"));
    QCOMPARE( remoteMount, QString( base + "srv/ab/"));

    //// A remote delete outside the mount points destroys nothing local
    QVERIFY( c.removeMountPoint( base + "cli/ab/"));  // Also found with trailing '/'
    ArnM::setValue( base + "srv/ab/v", 1);
    QVERIFY( QMetaObject::invokeMethod( &c, "onCommandDelete", Q_ARG( QString, base + "srv/ab/v")));
    QVERIFY( ArnM::exist( base + "srv/ab/v"));

    //// A remote delete inside the mount point is done at the local path
    ArnM::setValue( base + "cli/a/w", 2);
    QVERIFY( QMetaObject::invokeMethod( &c, "onCommandDelete", Q_ARG( QString, base + "srv/a/w")));
    QVERIFY( !ArnM::exist( base + "cli/a/w"));
    QVERIFY( c.removeMountPoint( base + "cli/a"));
}


void  UtNet2::testReconnectWhileConnected_data()
{
    QTest::addColumn<bool>("useList");
    QTest::newRow("single") << false;
    QTest::newRow("list")   << true;
}


//// M24: connect again while connected replaces the connection once, no reconnect loop or wrong host
void  UtNet2::testReconnectWhileConnected()
{
    QFETCH( bool, useList);

    newServer();
    server->start( 0, QHostAddress::LocalHost);
    int  nSessA = 0;
    connect( server, &ArnServer::newSession, this, [&nSessA]() { ++nSessA; });
    ArnServer  serverB( ArnServer::Type::NetSync);
    serverB.setEncryptPolicy( Arn::EncryptPolicy::PreferNo);
    serverB.start( 0, QHostAddress::LocalHost);
    int  nSessB = 0;
    connect( &serverB, &ArnServer::newSession, this, [&nSessB]() { ++nSessB; });

    newClient();
    if (useList) {
        client->addToArnList("127.0.0.1", quint16( server->port()), 1);
        client->addToArnList("127.0.0.1", quint16( serverB.port()), 2);
        client->connectToArnList();
    }
    else {
        client->setAutoConnect( true, 1);
        connectClient();
    }
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QCOMPARE( nSessA, 1);

    stats.clear();
    if (useList)
        client->connectToArnList();
    else
        connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    if (!useList)
        QTest::qWait( 2500);  // More than 2 retry times, no more reconnects

    QVERIFY( isConnected());
    QCOMPARE( nSessA, 2);  // Initial and the one new connect
    QCOMPARE( nSessB, 0);  // Lower prio host not used
    if (useList)
        QCOMPARE( client->curPrio(), 1);

    client->close();
    delete client;  client = nullptr;
    QTest::qWait( 50);
}


//// L30: in host list mode the queued error of a closed connection doesn't abort the next host
void  UtNet2::testHostListServerClose()
{
    newServer();
    server->start( 0, QHostAddress::LocalHost);
    ArnServer  serverB( ArnServer::Type::NetSync);
    serverB.setEncryptPolicy( Arn::EncryptPolicy::PreferNo);
    serverB.start( 0, QHostAddress::LocalHost);
    int  nSessB = 0;
    connect( &serverB, &ArnServer::newSession, this, [&nSessB]() { ++nSessB; });

    newClient();
    client->addToArnList("127.0.0.1", quint16( server->port()), 1);
    client->addToArnList("127.0.0.1", quint16( serverB.port()), 2);
    client->connectToArnList();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QCOMPARE( client->curPrio(), 1);
    QVERIFY( session);

    QSignalSpy  spyErr( client, SIGNAL(tcpError(QString,QAbstractSocket::SocketError)));
    stats.clear();
    session->socket()->disconnectFromHost();  // Server A closes the connection
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);  // Next host in list
    QCOMPARE( client->curPrio(), 2);
    QCOMPARE( nSessB, 1);
    QCOMPARE( spyErr.count(), 0);  // No stale error for the next attempt

    client->close();
    delete client;  client = nullptr;
    QTest::qWait( 50);
}


//// Atomic ops on a bidir client item go to the server, where the atomic op provider does them
void  UtNet2::testAtomicOpOverNet()
{
    const QString  base = "/ut/net2/atom/";
    ArnItem  sv;  // Server provider side, it does the ops on the value
    sv.setAtomicOpProvider();
    QVERIFY( sv.open( base + "srv/v!"));
    sv = 10;
    QCOMPARE( ArnM::valueInt( base + "srv/v"), 10);
    setupConnected( base);
    ArnItem  cv;
    cv.setBiDirMode();
    QVERIFY( cv.open( base + "cli/v"));
    QTRY_COMPARE_WITH_TIMEOUT( cv.toInt(), 10, 3000);

    cv.addValue( 5);
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt( base + "srv/v"), 15, 3000);
    QTRY_COMPARE_WITH_TIMEOUT( cv.toInt(), 15, 3000);
    cv.setBits( 0xf0, 0x30);
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueInt( base + "srv/v"), 0x3f, 3000);  // 15 = 0x0f, bits 4..7 set to 3
    cv.addValue( ARNREAL( 0.5));
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueDouble( base + "srv/v"), 63.5, 3000);
}


//// ArnServerRemote session poll: traffic and uptime values, a 10 s kill countdown to the end
//// (the session is gone after the kill)
void  UtNet2::testRemoteKillDone()
{
    newServer();
    server->start( 0, QHostAddress::LocalHost);
    ArnServerRemote  remote;
    remote.startUseServer( server);
    newClient();
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QTRY_VERIFY_WITH_TIMEOUT( !sessionPath().isEmpty(), 3000);
    QString  sPath = sessionPath();

    QSignalSpy  spyKill( client, SIGNAL(killRequested()));
    QSignalSpy  spyChat( client, SIGNAL(chatReceived(QString,int)));
    ArnItem  kill( sPath + "Kill/value");
    kill = int( ArnServerRemoteSessionKillMode::Delay10Sec);
    //// Polled every second during the countdown: traffic and uptime are set (each 5th poll)
    QTRY_VERIFY_WITH_TIMEOUT( ArnM::valueInt( sPath + "Traffic/value") > 0, 7000);
    QVERIFY( ArnM::valueInt( sPath + "Traffic/In/value") > 0);
    QVERIFY( ArnM::valueInt( sPath + "Traffic/Out/value") > 0);
    QVERIFY( ArnM::exist( sPath + "UpTime/value"));
    QTRY_COMPARE_WITH_TIMEOUT( spyKill.count(), 1, 14000);
    bool  hasCount = false;
    for (int i = 0; i < spyChat.count(); ++i)
        hasCount |= spyChat.at(i).at(0).toString().contains("kill in");
    QVERIFY( hasCount);
    QCOMPARE( spyChat.last().at(0).toString(), QString("Arn Connection kill Request from server"));
}


//// ArnServer settings are limited to their range, a too long line after login closes the session
void  UtNet2::testServerSettings()
{
    const QString  base = "/ut/net2/sset/";
    newServer( true);
    QVERIFY( server->isDemandLogin());
    server->setReceiveLineMax( 0);
    QCOMPARE( server->receiveLineMax(), int( Arn::receiveLineMaxPreLogin));
    server->setReceiveLineMax( 0x7fffffff);
    QCOMPARE( server->receiveLineMax(), int( Arn::receiveLineMaxLimit));
    server->setReceiveLineMax( Arn::receiveLineMaxPreLogin);  // Lowest, 1 MB
    server->setPipeQueueMax( 0);
    QCOMPARE( server->pipeQueueMax(), 1);
    server->setPipeQueueMax( 50);
    QCOMPARE( server->pipeQueueMax(), 50);
    server->setSecurityVerMin( 0);
    QCOMPARE( server->securityVerMin(), 1);
    server->setSecurityVerMin( 999);
    QCOMPARE( server->securityVerMin(), int( Arn::securityVerMax));
    server->setSecurityVerMin( 1);
    server->setNoLoginNets( QStringList() << "localhost" << "notANet");  // Invalid: logged, never matches
    QCOMPARE( server->noLoginNets(), QStringList() << "localhost" << "notANet");  // As given
    QVERIFY( !server->isDemandLoginNet( QHostAddress::LocalHost));
    QVERIFY( !server->isDemandLoginNet( QHostAddress::LocalHostIPv6));
    QVERIFY( server->isDemandLoginNet( QHostAddress("203.0.113.7")));
    server->start( 0, QHostAddress::LocalHost);
    QCOMPARE( server->listenAddress(), QHostAddress( QHostAddress::LocalHost));
    QVERIFY( server->port() > 0);

    newClient( base);
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);  // No login from localhost
    ArnItem  big;
    QVERIFY( big.open( base + "cli/big"));
    QByteArray  data( Arn::receiveLineMaxPreLogin + 1000, '\0');  // Not compressible (runs are)
    quint32  r = 12345;
    for (int i = 0; i < data.size(); ++i) {
        r = r * 1103515245u + 12345u;
        data[i] = char( 'A' + ((r >> 16) % 26));
    }
    stats.clear();
    big = data;
    QTRY_VERIFY_WITH_TIMEOUT( !stats.isEmpty() && (stats.first() != CS::Connected), 5000);
    QVERIFY( ArnM::valueByteArray( base + "srv/big").size() <= Arn::receiveLineMaxPreLogin);
}


//// L45: deleting ArnServerRemote while a client is connected removes its session folder
void  UtNet2::testRemoteDeletedSessionFolder()
{
    newServer();
    server->start( 0, QHostAddress::LocalHost);
    ArnServerRemote*  remote = new ArnServerRemote;
    remote->startUseServer( server);
    newClient();
    connectClient();
    QTRY_VERIFY_WITH_TIMEOUT( isConnected(), 8000);
    QTRY_VERIFY_WITH_TIMEOUT( !sessionPath().isEmpty(), 3000);

    delete remote;  // The session is still connected
    QTRY_VERIFY_WITH_TIMEOUT( ArnM::items( Arn::pathServerSessions).isEmpty(), 2000);
    QVERIFY( isConnected());  // The connection itself is not affected
}


QObject*  newUtNet2()  { return new UtNet2; }

#include "UtNet2.moc"
