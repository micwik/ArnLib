// ArnLib unit tests: login security (H1, H4) with a man in the middle proxy over loopback.
// The proxy relays the ArnSync records line by line and can rewrite them, use TLS with the
// built-in ArnLib key or an attacker certificate, or strip the encryption toward the client.

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnServer.hpp>
#include <ArnInc/ArnClient.hpp>
#include <ArnInc/ArnItem.hpp>
#include <ArnInc/ArnError.hpp>
#include <ArnInc/XStringMap.hpp>
#include <ArnInc/ArnLib.hpp>
#include "ArnSyncLogin.hpp"
#include <QtTest>
#include <QTcpServer>
#include <QSslSocket>
#include <QSslKey>
#include <QSslCertificate>
#include <QPasswordDigestor>
#include <QElapsedTimer>
#include <QFile>
#include <functional>
#include <algorithm>

using Arn::XStringMap;
typedef ArnServer::LoginResult  LR;

static const char*  mtUser = "u";
static const char*  mtPw   = "secret";


static QByteArray  mtReadFile( const QString& name)
{
    QFile  f( name);
    if (!f.open( QIODevice::ReadOnly))  return QByteArray();
    return f.readAll();
}

static QByteArray  recLine( const XStringMap& xm)  { return xm.toXString() + "\r\n"; }


//// Man in the middle proxy, relays ArnSync records line by line, can rewrite them
class UtMitmProxy : public QTcpServer
{
    Q_OBJECT
public:
    enum Mode { Plain, TlsBuiltIn, TlsOtherCert, StripToClient };

    Mode  mode = Plain;
    quint16  arnPort = 0;
    std::function<void(XStringMap&)>  rewriteC2S;  // Rewrite records client -> server
    std::function<void(XStringMap&)>  rewriteS2C;  // Rewrite records server -> client
    QSslSocket*  cs = nullptr;  // Client leg (proxy acts server)
    QSslSocket*  ss = nullptr;  // Server leg (proxy acts client)

protected:
    void  incomingConnection( qintptr sd) override
    {
        cs = new QSslSocket( this);
        cs->setSocketDescriptor( sd);
        QSslConfiguration  conf = cs->sslConfiguration();
        conf.setPeerVerifyMode( QSslSocket::VerifyNone);
        if (mode == TlsOtherCert) {
            conf.setLocalCertificate( QSslCertificate( mtReadFile( UT_CERTDIR "attacker.cert.pem")));
            conf.setPrivateKey( QSslKey( mtReadFile( UT_CERTDIR "attacker.key.pem"), QSsl::Ec));
        }
        else {  // The built-in ArnLib key, known by everyone
            conf.setLocalCertificate( QSslCertificate( mtReadFile( Arn::resourceArnLib + "ssl/ArnLib.cert.pem")));
            conf.setPrivateKey( QSslKey( mtReadFile( Arn::resourceArnLib + "ssl/ArnLib.key.pem"), QSsl::Rsa));
        }
        cs->setSslConfiguration( conf);

        ss = new QSslSocket( this);
        QSslConfiguration  sconf = ss->sslConfiguration();
        sconf.setPeerVerifyMode( QSslSocket::VerifyNone);
        ss->setSslConfiguration( sconf);
        connect( ss, &QSslSocket::readyRead, this, [this]{ input( ss, _bufS, false); });
        connect( cs, &QSslSocket::readyRead, this, [this]{ input( cs, _bufC, true); });
        connect( ss, &QSslSocket::encrypted, this, [this]{
            foreach (const QByteArray& l, _heldC2S)  ss->write( l);
            _heldC2S.clear();
            _ssEncrypted = true;
        });
        ss->connectToHost( QHostAddress::LocalHost, arnPort);
    }

private:
    QByteArray  _bufC, _bufS;
    QList<QByteArray>  _heldC2S;
    bool  _ssEncrypted = false;
    bool  _stripStarted = false;

    void  input( QSslSocket* from, QByteArray& buf, bool isC2S)
    {
        buf += from->readAll();
        int  pos;
        while ((pos = buf.indexOf('\n')) >= 0) {
            QByteArray  line = buf.left( pos);
            buf.remove( 0, pos + 1);
            if (line.endsWith('\r'))  line.chop(1);
            XStringMap  xm( line);
            if (isC2S)  handleC2S( xm);
            else        handleS2C( xm);
        }
    }

    void  handleC2S( XStringMap& xm)
    {
        if (rewriteC2S)  rewriteC2S( xm);
        QByteArray  rec = xm.value(0);
        int  type = xm.value("type").toInt();
        if ((mode == StripToClient) && !_ssEncrypted && (rec == "info") && (type < 1100)) {
            //// Client continues unencrypted, proxy makes the server leg encrypted by itself
            _heldC2S += recLine( xm);
            if (!_stripStarted) {
                _stripStarted = true;
                XStringMap  inner;
                inner.addNum("encrypt", 1);
                XStringMap  req;
                req.add("", "info").add("type", "1102").add("data", inner.toXString());
                ss->write( recLine( req));
            }
            return;
        }
        if (!_ssEncrypted && !_heldC2S.isEmpty()) {
            _heldC2S += recLine( xm);
            return;
        }
        ss->write( recLine( xm));
    }

    void  handleS2C( XStringMap& xm)
    {
        if (rewriteS2C)  rewriteS2C( xm);
        QByteArray  rec = xm.value(0);
        int  type = xm.value("type").toInt();
        bool  isEncryptReply = (rec == "Rinfo") && (type == 1102)
                            && (XStringMap( xm.value("data")).value("encrypt").toInt() != 0);
        if (isEncryptReply && (mode == StripToClient)) {  // Own request, swallow
            ss->startClientEncryption();
            return;
        }
        cs->write( recLine( xm));
        if (isEncryptReply && (mode != Plain)) {
            ss->startClientEncryption();
            cs->startServerEncryption();
        }
    }
};


//// Set a key inside the "data" of an info record (type 1101 = version info, 1102 = encrypt request)
static void  setInfoData( XStringMap& xm, const char* rec, int type, const char* key, const QByteArray& val)
{
    if ((xm.value(0) != rec) || (xm.value("type").toInt() != type))  return;
    XStringMap  inner( xm.value("data"));
    inner.set( key, val);
    xm.set("data", inner.toXString());
}

//// Both directions look like security version 1
static void  rewriteV1C2S( XStringMap& xm)
{
    setInfoData( xm, "info", 1101, "securityVerMax", "1");
    setInfoData( xm, "info", 1101, "securityVerMin", "1");
}

static void  rewriteV1S2C( XStringMap& xm)
{
    setInfoData( xm, "Rinfo", 1101, "securityVerMax", "1");
    setInfoData( xm, "Rinfo", 1101, "securityVerMin", "1");
}


class UtMitm : public QObject
{
    Q_OBJECT

    ArnServer*  server = nullptr;
    ArnClient*  client = nullptr;
    UtMitmProxy*  proxy = nullptr;
    QList<int>  loginCodes;
    QList<int>  loginResults;
    QList<qint64>  resultTimes;
    QList<QByteArray>  seq1Rounds;  // "rounds" of each login seq 1 seen by the proxy
    QElapsedTimer  clock;
    int  mitmErrors = 0;
    int  secErrors = 0;
    int  clientSecMin = 1;
    bool  closeOnFail = true;
    bool  connected = false;

    void  setupServer( bool ownCert, Arn::EncryptPolicy pol)
    {
        server = new ArnServer( ArnServer::Type::NetSync, this);
        if (ownCert)
            QVERIFY( server->loadSslCertificate( UT_CERTDIR "test.cert.pem", UT_CERTDIR "test.key.pem"));
        QCOMPARE( server->hasOwnCertificate(), ownCert);
        server->setEncryptPolicy( pol);
        server->setDemandLogin( true);
        server->addAccess( mtUser, mtPw, Arn::Allow::All);
        connect( server, &ArnServer::loginResult, this, [this]( const QString&, const QHostAddress&, int res) {
            loginResults += res;
            resultTimes += clock.elapsed();
        });
        server->start( 0, QHostAddress::LocalHost);
    }

    void  setupClient( Arn::EncryptPolicy pol, const QString& password = mtPw, bool viaProxy = false)
    {
        client = new ArnClient( this);
        client->setEncryptPolicy( pol);
        client->setSecurityVerMin( clientSecMin);
        connect( client, &ArnClient::loginRequired, this, [this, password]( int code) {
            loginCodes += code;
            if (code == 0)
                client->loginToArn( mtUser, password);
            else if (closeOnFail)
                client->close();
        });
        connect( client, &ArnClient::connectionStatusChanged, this, [this]( int stat, int) {
            if (stat == ArnClient::ConnectStat::Connected)  connected = true;
        });
        quint16  port = quint16( server->port());
        if (viaProxy) {
            proxy->arnPort = port;
            proxy->listen( QHostAddress::LocalHost, 0);
            port = proxy->serverPort();
        }
        client->connectToArn("127.0.0.1", port);
    }

    void  waitDone()
    {
        QTRY_VERIFY_WITH_TIMEOUT( connected || (!loginCodes.isEmpty() && loginCodes.last() != 0), 8000);
        QTest::qWait( 300);  // Let the other side finish
    }

    //// The free path /Local/Sys/Legal/ is readable after a failed login
    void  checkFreePathReadable( const QString& path)
    {
        QString  got;
        connect( client, &ArnClient::replyGet, this, [&got]( const QString& data, const QString&) { got = data; });
        client->commandGet( path);
        QTRY_COMPARE_WITH_TIMEOUT( got, QString("free"), 4000);
    }

    //// The free path /Local/Sys/Legal/ is synced after a failed login, when no login is wanted
    void  checkFreePathSynced( const QString& name)
    {
        const QString  localBase = "/ut/mitm/free/";  // Client and server share the tree, a mount is needed
        client->loginToArn("", "");
        QVERIFY( client->addMountPoint( localBase, "/Local/Sys/Legal/"));
        {
            ArnItem  item( localBase + name);
            QTRY_COMPARE_WITH_TIMEOUT( item.toString(), QString("free"), 4000);
        }
        ArnM::destroyLinkLocal( localBase);
    }

    //// Login attempt on its own connection, for the login delay tests
    struct Attempt {
        ArnClient*  c = nullptr;
        qint64  startAt = -1;
        qint64  reqAt = -1;  // Time of loginRequired(0), i.e. server seq 1 received
        int  nResults = 0;   // loginResults size at start
    };

    Attempt*  startAttempt( const QString& password)
    {
        Attempt*  a = new Attempt;
        a->c = new ArnClient( this);
        a->c->setEncryptPolicy( Arn::EncryptPolicy::PreferNo);
        a->nResults = loginResults.size();
        connect( a->c, &ArnClient::loginRequired, this, [this, a, password]( int code) {
            if (code == 0) {
                if (a->reqAt < 0)  a->reqAt = clock.elapsed();
                a->c->loginToArn( mtUser, password);
            }
            else
                a->c->close();
        });
        a->startAt = clock.elapsed();
        a->c->connectToArn("127.0.0.1", quint16( server->port()));
        return a;
    }

    bool  finishAttempt( Attempt* a)
    {
        bool  ok = QTest::qWaitFor( [this, a]() { return loginResults.size() > a->nResults; }, 10000);
        QTest::qWait( 50);
        a->c->close();
        delete a->c;
        a->c = nullptr;
        return ok;
    }

    qint64  attempt( const QString& password, qint64* latency = nullptr)
    {
        Attempt*  a = startAttempt( password);
        bool  ok = finishAttempt( a);
        qint64  reqAt = ok ? a->reqAt : -1;
        if (latency)  *latency = a->reqAt - a->startAt;
        delete a;
        return reqAt;
    }

    //// Wait from the previous login result until the next login start
    bool  isWaitOk( qint64 reqAt, qint64 expectMs, QString& txt)
    {
        if ((reqAt < 0) || (resultTimes.size() < 2))  { txt = "no attempt";  return false; }
        qint64  waited = reqAt - resultTimes.at( resultTimes.size() - 2);
        txt = QString("waited %1 ms, expected %2 ms").arg( waited).arg( expectMs);
        return (waited >= expectMs - 30) && (waited < expectMs + 700);
    }

private slots:
    void  init();
    void  cleanup();

    //// MITM attacks
    void  testMitmBuiltInKey();
    void  testMitmDropsServerSet();
    void  testMitmOtherCert();
    void  testMitmChangesFp();
    void  testMitmStripsEncryption();
    void  testMitmVersionDowngrade();
    void  testMitmChangesRounds();
    void  testMitmForgedSeq4();
    void  testMitmForgedSeq4V1();

    //// Security version rules
    void  testOwnCertRefusesV1();
    void  testOwnCertRefusesPlainV1();
    void  testLegacyV1();
    void  testClientMinRefusesV1Server();
    void  testNoLoginNetsV1();
    void  testServerMinRefusesV1();
    void  testKeyRoundsV1Unaffected();
    void  testMitmV1HugeRounds();
    void  testMitmLsHugeItemNum();

    //// Other security
    void  testOwnCertPlain();
    void  testBuiltInCertV2();
    void  testWrongPasswordOwnCert();
    void  testNoLoginNetsOwnCert();
    void  testLoginDelayNewConnection();
    void  testLoginDelayParallel();
    void  testLoginDelayNoLoginNets();
    void  testAddrKeyAndProof();
    void  testPbkdf2();
    void  testKeyRoundsChangedServer();
};


void  UtMitm::init()
{
    loginCodes.clear();  loginResults.clear();  resultTimes.clear();  seq1Rounds.clear();
    clock.start();
    mitmErrors = 0;  secErrors = 0;  clientSecMin = 1;  closeOnFail = true;  connected = false;
    proxy = new UtMitmProxy;
    connect( &ArnM::instance(), &ArnM::errorLogSig, this, [this]( const QString&, uint code, void*) {
        if (code == ArnError::MitmDetected)       ++mitmErrors;
        if (code == ArnError::SecurityVerRefused)  ++secErrors;
    });
}


void  UtMitm::cleanup()
{
    disconnect( &ArnM::instance(), &ArnM::errorLogSig, this, nullptr);
    if (client) { client->close();  delete client;  client = nullptr; }
    QTest::qWait( 100);
    delete proxy;  proxy = nullptr;
    delete server;  server = nullptr;
    QTest::qWait( 50);
}


//// H1: MITM with TLS on both legs, built-in key toward the client
void  UtMitm::testMitmBuiltInKey()
{
    setupServer( true, Arn::EncryptPolicy::MustHave);
    proxy->mode = UtMitmProxy::TlsBuiltIn;
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( !connected);
    QCOMPARE( loginCodes.last(), 6);
    QVERIFY( loginResults.contains( LR::Attack));
    QVERIFY( !loginResults.contains( LR::Ok));
    QVERIFY( mitmErrors >= 1);
}


//// H1: MITM drops the server proof set, the client sees code 1, the server still detects
void  UtMitm::testMitmDropsServerSet()
{
    setupServer( true, Arn::EncryptPolicy::MustHave);
    proxy->mode = UtMitmProxy::TlsBuiltIn;
    proxy->rewriteS2C = []( XStringMap& xm) {
        if ((xm.value(0) == "login") && (xm.value("seq") == "3")) {
            XStringMap  n;
            n.add("", "login").add("seq", "3").add("stat", "0").add("allow", "0").add("pass", "");
            xm = n;
        }
    };
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( !connected);
    QCOMPARE( loginCodes.last(), 1);
    QVERIFY( loginResults.contains( LR::Attack));
    QVERIFY( mitmErrors >= 1);
}


//// H1: MITM with another certificate toward the client
void  UtMitm::testMitmOtherCert()
{
    setupServer( true, Arn::EncryptPolicy::MustHave);
    proxy->mode = UtMitmProxy::TlsOtherCert;
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( !connected);
    QCOMPARE( loginCodes.last(), 6);
    QVERIFY( loginResults.contains( LR::Attack));
}


//// H1: MITM replaces the client fingerprint with the real server fingerprint
void  UtMitm::testMitmChangesFp()
{
    setupServer( true, Arn::EncryptPolicy::MustHave);
    QByteArray  fpServer = QSslCertificate( mtReadFile( UT_CERTDIR "test.cert.pem"))
                           .digest( QCryptographicHash::Sha256).toHex();
    proxy->mode = UtMitmProxy::TlsBuiltIn;
    proxy->rewriteC2S = [fpServer]( XStringMap& xm) {
        if ((xm.value(0) == "login") && (xm.value("seq") == "2"))  xm.set("fp", fpServer);
    };
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( !connected);
    QVERIFY( loginResults.contains( LR::Attack));
    QVERIFY( !loginResults.contains( LR::Ok));
}


//// H1: MITM strips the encryption toward the client
void  UtMitm::testMitmStripsEncryption()
{
    setupServer( true, Arn::EncryptPolicy::MustHave);
    proxy->mode = UtMitmProxy::StripToClient;
    proxy->rewriteS2C = []( XStringMap& xm) { setInfoData( xm, "Rinfo", 1101, "encryptPol", "1"); };
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( !connected);
    QVERIFY( !client->isEncrypted());
    QCOMPARE( loginCodes.last(), 6);
    QVERIFY( loginResults.contains( LR::Attack));
}


//// H1: MITM rewrites the server security version to 1
void  UtMitm::testMitmVersionDowngrade()
{
    setupServer( true, Arn::EncryptPolicy::MustHave);
    proxy->mode = UtMitmProxy::TlsBuiltIn;
    proxy->rewriteS2C = rewriteV1S2C;
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( !connected);
    QVERIFY( loginResults.contains( LR::Attack));
    QVERIFY( !loginResults.contains( LR::Ok));
}


//// H4: MITM changing the key rounds within the client range gives a failed login, not Ok
void  UtMitm::testMitmChangesRounds()
{
    setupServer( false, Arn::EncryptPolicy::PreferNo);
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteS2C = [this]( XStringMap& xm) {
        if ((xm.value(0) == "login") && (xm.value("seq") == "1")) {
            seq1Rounds += xm.value("rounds", "none");
            xm.set("rounds", "20000");
        }
    };
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( !connected);
    QCOMPARE( seq1Rounds.value(0), QByteArray::number( Arn::loginKeyRoundsDefault));
    QVERIFY( !loginResults.contains( LR::Ok));
    QVERIFY( loginResults.contains( LR::BadPassword));
}


//// H4: a forged client seq 4 stat=1 after the server's own check failed is rejected
void  UtMitm::testMitmForgedSeq4()
{
    setupServer( true, Arn::EncryptPolicy::PreferNo);
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteC2S = []( XStringMap& xm) {
        if ((xm.value(0) == "login") && (xm.value("seq") == "4"))  xm.set("stat", "1");
    };
    setupClient( Arn::EncryptPolicy::PreferNo, "wrong", true);
    waitDone();
    QVERIFY( !loginResults.contains( LR::Ok));
    QVERIFY( loginResults.contains( LR::BadPassword));
}


//// H4: as testMitmForgedSeq4, security version 1
void  UtMitm::testMitmForgedSeq4V1()
{
    setupServer( false, Arn::EncryptPolicy::PreferNo);
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteC2S = []( XStringMap& xm) {
        setInfoData( xm, "info", 1101, "securityVerMax", "1");
        if ((xm.value(0) == "login") && (xm.value("seq") == "4"))  xm.set("stat", "1");
    };
    proxy->rewriteS2C = []( XStringMap& xm) { setInfoData( xm, "Rinfo", 1101, "securityVerMax", "1"); };
    setupClient( Arn::EncryptPolicy::PreferNo, "wrong", true);
    waitDone();
    QCOMPARE( client->securityVer(), 1);
    QVERIFY( !loginResults.contains( LR::Ok));
    QVERIFY( loginResults.contains( LR::BadPassword));
}


//// H1: a server with own certificate refuses an encrypted version 1 client
void  UtMitm::testOwnCertRefusesV1()
{
    setupServer( true, Arn::EncryptPolicy::MustHave);
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteC2S = rewriteV1C2S;
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( !connected);
    QCOMPARE( loginCodes.last(), 5);
}


//// H1: a server with own certificate refuses a plain version 1 login, free paths stay readable
void  UtMitm::testOwnCertRefusesPlainV1()
{
    ArnM::setValue("/Local/Sys/Legal/UtMitmFree", QString("free"));
    setupServer( true, Arn::EncryptPolicy::PreferNo);
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteC2S = rewriteV1C2S;
    proxy->rewriteS2C = rewriteV1S2C;
    closeOnFail = false;
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    QTRY_VERIFY_WITH_TIMEOUT( !loginCodes.isEmpty() && (loginCodes.last() != 0), 8000);
    QTest::qWait( 300);
    QVERIFY( !connected);
    QCOMPARE( client->securityVer(), 1);
    QCOMPARE( loginCodes.last(), 1);
    QCOMPARE( loginResults, QList<int>() << LR::Refused);
    QVERIFY( secErrors >= 1);
    QCOMPARE( mitmErrors, 0);
    checkFreePathReadable("/Local/Sys/Legal/UtMitmFree");
    checkFreePathSynced("UtMitmFree");
    ArnM::destroyLink("/Local/Sys/Legal/UtMitmFree");
}


//// H1: legacy version 1 login with the built-in certificate still works
void  UtMitm::testLegacyV1()
{
    setupServer( false, Arn::EncryptPolicy::PreferNo);
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteC2S = []( XStringMap& xm) { setInfoData( xm, "info", 1101, "securityVerMax", "1"); };
    proxy->rewriteS2C = []( XStringMap& xm) { setInfoData( xm, "Rinfo", 1101, "securityVerMax", "1"); };
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( connected);
    QCOMPARE( client->securityVer(), 1);
    QCOMPARE( loginResults, QList<int>() << LR::Ok);
}


//// H1: client securityVerMin 2 against a version 1 server, the client refuses (code 5)
void  UtMitm::testClientMinRefusesV1Server()
{
    ArnM::setValue("/Local/Sys/Legal/UtMitmFree2", QString("free"));
    setupServer( false, Arn::EncryptPolicy::PreferNo);
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteS2C = rewriteV1S2C;
    clientSecMin = 2;
    closeOnFail = false;
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    QTRY_VERIFY_WITH_TIMEOUT( !loginCodes.isEmpty() && (loginCodes.last() == 5), 8000);
    QTest::qWait( 300);
    QVERIFY( !connected);
    QVERIFY( loginResults.isEmpty());
    checkFreePathReadable("/Local/Sys/Legal/UtMitmFree2");
    checkFreePathSynced("UtMitmFree2");
    ArnM::destroyLink("/Local/Sys/Legal/UtMitmFree2");
}


//// H1: own certificate with noLoginNets and a version 1 client works as before
void  UtMitm::testNoLoginNetsV1()
{
    setupServer( true, Arn::EncryptPolicy::PreferNo);
    server->setNoLoginNets( QStringList() << "any");
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteC2S = rewriteV1C2S;
    proxy->rewriteS2C = rewriteV1S2C;
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( connected);
    QCOMPARE( client->securityVer(), 1);
    QVERIFY( loginCodes.isEmpty());
    QVERIFY( loginResults.isEmpty());
}


//// H1: server securityVerMin 2 without certificate refuses a version 1 login
void  UtMitm::testServerMinRefusesV1()
{
    setupServer( false, Arn::EncryptPolicy::PreferNo);
    server->setSecurityVerMin( 2);
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteC2S = rewriteV1C2S;
    proxy->rewriteS2C = rewriteV1S2C;
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( !connected);
    QVERIFY( !loginResults.contains( LR::Ok));
    QVERIFY( loginResults.contains( LR::Refused));
    QVERIFY( secErrors >= 1);
}


//// H4: version 1 is not affected by the key rounds, and seq 1 has no rounds key
void  UtMitm::testKeyRoundsV1Unaffected()
{
    setupServer( false, Arn::EncryptPolicy::PreferNo);
    server->setLoginKeyRounds( 5000);
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteC2S = []( XStringMap& xm) { setInfoData( xm, "info", 1101, "securityVerMax", "1"); };
    proxy->rewriteS2C = [this]( XStringMap& xm) {
        setInfoData( xm, "Rinfo", 1101, "securityVerMax", "1");
        if ((xm.value(0) == "login") && (xm.value("seq") == "1"))
            seq1Rounds += xm.value("rounds", "none");
    };
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( connected);
    QCOMPARE( client->securityVer(), 1);
    QCOMPARE( seq1Rounds, QList<QByteArray>() << "none");
}


//// L19: a forged rounds on a version 1 login is not used (no client freeze)
void  UtMitm::testMitmV1HugeRounds()
{
    setupServer( false, Arn::EncryptPolicy::PreferNo);
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteC2S = []( XStringMap& xm) { setInfoData( xm, "info", 1101, "securityVerMax", "1"); };
    proxy->rewriteS2C = []( XStringMap& xm) {
        setInfoData( xm, "Rinfo", 1101, "securityVerMax", "1");
        if ((xm.value(0) == "login") && (xm.value("seq") == "1"))
            xm.set("rounds", "2000000");  // Above max, slow (> 5 s) but finite on a client using it
        if ((xm.value(0) == "login") && (xm.value("seq") == "3"))
            xm.set("passCh", "x");  // Makes the client compute the version 2 key
    };
    QElapsedTimer  timer;
    timer.start();
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY2( timer.elapsed() < 5000, qPrintable( QString::number( timer.elapsed())));
    QVERIFY( !connected);
    QVERIFY( !loginResults.contains( LR::Ok));
}


//// L20: a forged high item number in an ls reply doesn't make a huge list
void  UtMitm::testMitmLsHugeItemNum()
{
    ArnM::setValue("/ut/mitm/ls/a", 1);
    setupServer( false, Arn::EncryptPolicy::PreferNo);
    proxy->mode = UtMitmProxy::Plain;
    proxy->rewriteS2C = []( XStringMap& xm) {
        if (xm.value(0) == "Rls")
            xm.add("item", uint( 5000000), QByteArray("x"));  // Finite on a client using it
    };
    setupClient( Arn::EncryptPolicy::PreferNo, mtPw, true);
    waitDone();
    QVERIFY( connected);

    QSignalSpy  spy( client, SIGNAL(replyLs(QStringList,QString)));
    client->commandLs("/ut/mitm/ls/");
    QTRY_COMPARE_WITH_TIMEOUT( spy.count(), 1, 5000);
    QStringList  list = spy.at(0).at(0).toStringList();
    QVERIFY2( list.size() < 10, qPrintable( QString::number( list.size())));
    QCOMPARE( list.value(0), QString("a"));
    ArnM::destroyLink("/ut/mitm/ls/");
}


//// H1: own certificate, no encryption by policy: version 2, not verified
void  UtMitm::testOwnCertPlain()
{
    setupServer( true, Arn::EncryptPolicy::PreferNo);
    setupClient( Arn::EncryptPolicy::PreferNo);
    waitDone();
    QVERIFY( connected);
    QVERIFY( !client->isEncrypted());
    QCOMPARE( client->securityVer(), 2);
    QVERIFY( !client->isServerVerified());
    QCOMPARE( loginResults, QList<int>() << LR::Ok);
}


//// H1: no own certificate: encrypted with version 2, but not verified
void  UtMitm::testBuiltInCertV2()
{
    setupServer( false, Arn::EncryptPolicy::MustHave);
    setupClient( Arn::EncryptPolicy::PreferNo);
    waitDone();
    QVERIFY( connected);
    QVERIFY( client->isEncrypted());
    QCOMPARE( client->securityVer(), 2);
    QVERIFY( !client->isServerVerified());
    QCOMPARE( loginResults, QList<int>() << LR::Ok);
}


//// H1: wrong password with own certificate is a bad password, not an attack
void  UtMitm::testWrongPasswordOwnCert()
{
    setupServer( true, Arn::EncryptPolicy::MustHave);
    setupClient( Arn::EncryptPolicy::PreferNo, "wrong");
    waitDone();
    QVERIFY( !connected);
    QCOMPARE( loginCodes.last(), 1);
    QCOMPARE( loginResults, QList<int>() << LR::BadPassword);
    QCOMPARE( mitmErrors, 0);
}


//// H1: noLoginNets with own certificate needs no password
void  UtMitm::testNoLoginNetsOwnCert()
{
    setupServer( true, Arn::EncryptPolicy::PreferNo);
    server->setNoLoginNets( QStringList() << "any");
    setupClient( Arn::EncryptPolicy::PreferNo);
    waitDone();
    QVERIFY( connected);
    QVERIFY( loginCodes.isEmpty());
    QVERIFY( loginResults.isEmpty());
}


//// H4: login delay per address, new connections wait, the step grows after failsBeforeGrow
void  UtMitm::testLoginDelayNewConnection()
{
    setupServer( false, Arn::EncryptPolicy::PreferNo);
    server->arnLogin()->setLoginDelayTiming( 300, 2400, 20000, 3);
    QString  txt;
    qint64  lat = -1;
    QVERIFY( attempt("wrong", &lat) >= 0);  // fails=1
    QVERIFY2( lat < 250, qPrintable( QString::number( lat)));  // First login at once
    QVERIFY2( isWaitOk( attempt("wrong"), 300, txt), qPrintable( txt));   // fails=2
    QVERIFY2( isWaitOk( attempt("wrong"), 300, txt), qPrintable( txt));   // fails=3
    QVERIFY2( isWaitOk( attempt("wrong"), 300, txt), qPrintable( txt));   // fails=4, step grows
    QVERIFY2( isWaitOk( attempt("wrong"), 600, txt), qPrintable( txt));   // fails=5
    QVERIFY2( isWaitOk( attempt("wrong"), 1200, txt), qPrintable( txt));  // fails=6
    QVERIFY2( isWaitOk( attempt("wrong"), 2400, txt), qPrintable( txt));  // fails=7, capped
    QVERIFY2( isWaitOk( attempt( mtPw), 2400, txt), qPrintable( txt));    // Ok clears
    QCOMPARE( loginResults.last(), int( LR::Ok));
    QVERIFY( attempt( mtPw, &lat) >= 0);
    QVERIFY2( lat < 250, qPrintable( QString::number( lat)));  // At once after success
}


//// H4: parallel connections after a failure share the delay slots
void  UtMitm::testLoginDelayParallel()
{
    setupServer( false, Arn::EncryptPolicy::PreferNo);
    server->arnLogin()->setLoginDelayTiming( 500, 4000, 20000, 10);
    QVERIFY( attempt("wrong") >= 0);
    qint64  failAt = resultTimes.last();
    Attempt*  a1 = startAttempt("wrong");
    Attempt*  a2 = startAttempt("wrong");
    Attempt*  a3 = startAttempt("wrong");
    QVERIFY( QTest::qWaitFor( [this]() { return loginResults.size() >= 4; }, 10000));
    QList<qint64>  reqs;
    reqs << a1->reqAt << a2->reqAt << a3->reqAt;
    std::sort( reqs.begin(), reqs.end());
    finishAttempt( a1);  finishAttempt( a2);  finishAttempt( a3);
    delete a1;  delete a2;  delete a3;
    QVERIFY2( reqs[0] - failAt >= 470, qPrintable( QString::number( reqs[0] - failAt)));
    QVERIFY2( reqs[1] - reqs[0] >= 470, qPrintable( QString::number( reqs[1] - reqs[0])));
    QVERIFY2( reqs[2] - reqs[1] >= 470, qPrintable( QString::number( reqs[2] - reqs[1])));
}


//// H4: noLoginNets are never delayed, also after failures from the same address
void  UtMitm::testLoginDelayNoLoginNets()
{
    setupServer( false, Arn::EncryptPolicy::PreferNo);
    server->arnLogin()->setLoginDelayTiming( 3000, 3000, 20000, 10);
    QVERIFY( attempt("wrong") >= 0);
    server->setNoLoginNets( QStringList() << "any");
    QElapsedTimer  t;
    t.start();
    setupClient( Arn::EncryptPolicy::PreferNo);
    QTRY_VERIFY_WITH_TIMEOUT( connected, 5000);
    QVERIFY2( t.elapsed() < 1000, qPrintable( QString::number( t.elapsed())));
    QVERIFY( loginCodes.isEmpty());
}


//// H4: login delay address key (IPv4, IPv4 mapped IPv6, IPv6 /64) and constant time compare
void  UtMitm::testAddrKeyAndProof()
{
    QCOMPARE( ArnSyncLogin::addrKey( QHostAddress("192.168.1.7")), QString("192.168.1.7"));
    QCOMPARE( ArnSyncLogin::addrKey( QHostAddress("::ffff:192.168.1.7")), QString("192.168.1.7"));
    QCOMPARE( ArnSyncLogin::addrKey( QHostAddress("2001:db8:1:2:aaaa::1")),
              ArnSyncLogin::addrKey( QHostAddress("2001:db8:1:2:bbbb::9")));
    QVERIFY( ArnSyncLogin::addrKey( QHostAddress("2001:db8:1:2::1"))
          != ArnSyncLogin::addrKey( QHostAddress("2001:db8:1:3::1")));
    QVERIFY( ArnSyncLogin::isEqualProof("abc", "abc"));
    QVERIFY( !ArnSyncLogin::isEqualProof("abc", "abd"));
    QVERIFY( !ArnSyncLogin::isEqualProof("abc", "ab"));
}


//// H4: PBKDF2 for the security version 2 login key
void  UtMitm::testPbkdf2()
{
    //// RFC 7914 section 11
    QCOMPARE( ArnSyncLogin::pbkdf2Sha256("passwd", "salt", 1, 64).toHex(),
              QByteArray("55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc"
                         "49ca9cccf179b645991664b39d77ef317c71b845b1e30bd509112041d3a19783"));
    QByteArray  pwHash = ArnClient::passwordHash( mtPw).toUtf8();
    QByteArray  salt   = "ArnLib.v2:" + QByteArray( mtUser);
    QCOMPARE( ArnSyncLogin::pbkdf2Sha256( pwHash, salt, 10000, 32),
              QPasswordDigestor::deriveKeyPbkdf2( QCryptographicHash::Sha256, pwHash, salt, 10000, 32));
    QByteArray  key = ArnSyncLogin::pwKeyV2( mtUser, ArnClient::passwordHash( mtPw), Arn::loginKeyRoundsDefault);
    QCOMPARE( key.size(), 32);
    QCOMPARE( key, QPasswordDigestor::deriveKeyPbkdf2( QCryptographicHash::Sha256, pwHash, salt,
                                                       Arn::loginKeyRoundsDefault, 32));
    QVERIFY( key != ArnSyncLogin::pwKeyV2("other", ArnClient::passwordHash( mtPw), Arn::loginKeyRoundsDefault));
    QVERIFY( key != ArnSyncLogin::pwKeyV2( mtUser, ArnClient::passwordHash( mtPw), Arn::loginKeyRoundsDefault + 1));
}


//// H4: key rounds raised on a running server, the server key cache follows
void  UtMitm::testKeyRoundsChangedServer()
{
    setupServer( true, Arn::EncryptPolicy::MustHave);
    server->setLoginKeyRounds( 20000);
    QCOMPARE( server->loginKeyRounds(), 20000);
    setupClient( Arn::EncryptPolicy::PreferNo);
    waitDone();
    QVERIFY( connected);
    QCOMPARE( client->securityVer(), 2);
    QVERIFY( client->isServerVerified());

    server->setLoginKeyRounds( 30000);  // Server cache must be recomputed
    QVERIFY( attempt( mtPw) >= 0);
    QCOMPARE( loginResults, QList<int>() << LR::Ok << LR::Ok);
}


QObject*  newUtMitm()  { return new UtMitm; }

#include "UtMitm.moc"
