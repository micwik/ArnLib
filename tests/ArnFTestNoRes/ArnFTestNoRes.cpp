// ArnLib function test helper, built WITHOUT the ArnLib resource (no built-in SSL certificate).
// Runs an ArnServer and an ArnClient over loopback in this process with the given encrypt policies.
// Usage: ArnFTestNoRes <srvPol> <cliPol> [certFile keyFile]   (policies as Arn::EncryptPolicy ints)
// Results are printed as "FT key=value" lines on stdout. Exit code 0, or 2 for bad arguments.

#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnServer.hpp>
#include <ArnInc/ArnClient.hpp>
#include <ArnInc/ArnError.hpp>
#include <ArnInc/ArnLib.hpp>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <cstdio>

static void  ftMsgHandler( QtMsgType type, const QMessageLogContext& ctx, const QString& msg)
{
    Q_UNUSED(type)  Q_UNUSED(ctx)
    std::fprintf( stderr, "%s\n", qPrintable( msg));  // Always stderr (not the journal)
    std::fflush( stderr);
}

static void  ftOut( const char* key, int value)
{
    std::printf("FT %s=%d\n", key, value);
    std::fflush( stdout);
}


int  main( int argc, char* argv[])
{
    qInstallMessageHandler( &ftMsgHandler);
    QCoreApplication  app( argc, argv);
    if ((argc != 3) && (argc != 5)) {
        std::fprintf( stderr, "Usage: ArnFTestNoRes <srvPol> <cliPol> [certFile keyFile]\n");
        return 2;
    }
    ArnM::setConsoleError( false);
    int  errNotFound = 0;
    QObject::connect( &ArnM::instance(), &ArnM::errorLogSig, &app,
                      [&errNotFound]( const QString& txt, uint code, void*) {
        if ((code == ArnError::NotFound) && txt.contains("built-in"))  ++errNotFound;
        std::fprintf( stderr, "ArnError %u: %s\n", code, qPrintable( txt));
    });

    ftOut("resMissing", !QFile::exists(":/ArnLib/ssl/ArnLib.cert.pem"));

    ArnServer  server( ArnServer::Type::NetSync);
    server.setDemandLogin( true);
    server.setEncryptPolicy( Arn::EncryptPolicy::fromInt( QByteArray( argv[1]).toInt()));
    server.addAccess("u", "secret", Arn::Allow::All);
    if (argc == 5) {
        bool  isOk = server.loadSslCertificate( QString::fromLocal8Bit( argv[3]),
                                                QString::fromLocal8Bit( argv[4]));
        ftOut("ownCertLoaded", isOk);
    }
    server.start( 0, QHostAddress::LocalHost);

    ArnClient  client;
    client.setEncryptPolicy( Arn::EncryptPolicy::fromInt( QByteArray( argv[2]).toInt()));
    bool  isConnected = false;
    int   loginCode = 0;
    QObject::connect( &client, &ArnClient::connectionStatusChanged, &app, [&isConnected]( int stat, int) {
        isConnected = (stat == ArnClient::ConnectStat::Connected);
    });
    QObject::connect( &client, &ArnClient::loginRequired, &app, [&client, &loginCode]( int code) {
        if (code == 0)
            client.loginToArn("u", "secret");
        else {
            loginCode = code;
            client.close();
        }
    });
    client.connectToArn("127.0.0.1", quint16( server.port()));

    QElapsedTimer  timer;
    timer.start();
    while (!isConnected && (loginCode == 0) && (timer.elapsed() < 8000))
        app.processEvents( QEventLoop::WaitForMoreEvents, 50);

    ftOut("connected",   isConnected);
    ftOut("encrypted",   isConnected && client.isEncrypted());
    ftOut("loginCode",   loginCode);
    ftOut("errNotFound", errNotFound);
    client.close();
    app.processEvents();
    return 0;
}
