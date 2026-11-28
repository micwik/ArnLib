// ArnLib unit tests: ArnSapi (service api) and high level ArnRpc invoke, over local pipes

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnSapi.hpp>
#include <ArnInc/ArnRpc.hpp>
#include <ArnInc/ArnPipe.hpp>
#include <ArnInc/ArnError.hpp>
#include <QtTest>
#include <QSignalSpy>
#include <QPoint>


//// Test service api
class UtTestSapi : public ArnSapi
{
    Q_OBJECT
public:
    explicit UtTestSapi( QObject* parent = arnNullptr) : ArnSapi( parent)  {}
    //// With default path
    UtTestSapi( const QString& defPath, QObject* parent) : ArnSapi( defPath, parent)  {}

signals:
MQ_PUBLIC_ACCESS
    //// Provider API
    void  pv_add( int a, int b);
    void  pv_echo( QString s, QByteArray b, QStringList l);
    void  pv_pt( QPoint p);
    no_queue void  pv_ping();

    //// Requester API
    void  rq_sum( int sum);
    void  rq_echo( QString s, QByteArray b, QStringList l);
    void  rq_pt( QPoint p);
    void  rq_pong();
};


//// Provider side receiver, replies via the sending sapi
class UtSapiProvider : public QObject
{
    Q_OBJECT
public:
    int  nAdd = 0;
    QList<QByteArray>  defaults;

public slots:
    void  sapiAdd( int a, int b)
    {
        ++nAdd;
        UtTestSapi*  sapi = qobject_cast<UtTestSapi*>( sender());
        if (sapi)  emit sapi->rq_sum( a + b);
    }
    void  sapiEcho( QString s, QByteArray b, QStringList l)
    {
        UtTestSapi*  sapi = qobject_cast<UtTestSapi*>( sender());
        if (sapi)  emit sapi->rq_echo( s, b, l);
    }
    void  sapiPt( QPoint p)
    {
        UtTestSapi*  sapi = qobject_cast<UtTestSapi*>( sender());
        if (sapi)  emit sapi->rq_pt( p + QPoint( 1, 1));
    }
    void  sapiPing()
    {
        UtTestSapi*  sapi = qobject_cast<UtTestSapi*>( sender());
        if (sapi)  emit sapi->rq_pong();
    }
    void  sapiDefault( const QByteArray& data)  { defaults += data; }
};


//// Requester side receiver
class UtSapiRequester : public QObject
{
    Q_OBJECT
public:
    QList<int>  sums;
    QVariantList  echo;
    QList<QPoint>  pts;
    int  nPong = 0;

public slots:
    void  sapiSum( int sum)  { sums += sum; }
    void  sapiEcho( QString s, QByteArray b, QStringList l)  { echo = QVariantList() << s << b << l; }
    void  sapiPt( QPoint p)  { pts += p; }
    void  sapiPong()  { ++nPong; }
};


//// Sender used by batchConnectFrom (signals named with the prefix)
class UtSapiSender : public QObject
{
    Q_OBJECT
signals:
    void  sapiAdd( int a, int b);
};


//// Receiver for plain ArnRpc
class UtInvokeRecv : public QObject
{
    Q_OBJECT
public:
    QVariantList  args;
    QString  lastFunc;
    int  n = 0;

public slots:
    void  rpc_calc( int i, QString s, QByteArray b, QStringList l)
    {
        ++n;  lastFunc = "calc";  args = QVariantList() << i << s << b << l;
        ArnRpc*  rpc = ArnRpc::rpcSender( this);
        if (rpc)  rpc->invoke("result", MQ_ARG( int, value, i * 2));
    }
    void  rpc_result( int value)  { ++n;  lastFunc = "result";  args = QVariantList() << value; }
    void  rpc_pt( QPoint p)  { ++n;  lastFunc = "pt";  args = QVariantList() << p; }
};


class UtSapi : public QObject
{
    Q_OBJECT

private slots:
    void  cleanup();
    void  testSapiCallReply();
    void  testSapiTypes();
    void  testSapiNoQueue();
    void  testSapiBatchConnectFrom();
    void  testSapiDefaultCall();
    void  testSapiDefaultPath();
    void  testSapiText();
    void  testSapiReopen();
    void  testInvoke();
    void  testInvokeNamedArg();
    void  testInvokeSequence();
};


void  UtSapi::cleanup()
{
    ArnM::destroyLink("/ut/sapi/");
}


//// Requester calls the provider, provider replies to the requester
void  UtSapi::testSapiCallReply()
{
    UtSapiProvider  pvRecv;
    UtSapiRequester  rqRecv;
    UtTestSapi  pv, rq;
    QVERIFY( pv.open("/ut/sapi/basic/p", ArnSapi::Mode::Provider));
    QVERIFY( rq.open("/ut/sapi/basic/p"));
    pv.batchConnectTo( &pvRecv, "sapi");
    rq.batchConnectTo( &rqRecv, "sapi");

    emit rq.pv_add( 2, 3);
    emit rq.pv_add( 10, -4);
    QTRY_COMPARE_WITH_TIMEOUT( rqRecv.sums.size(), 2, 2000);
    QCOMPARE( rqRecv.sums, QList<int>() << 5 << 6);
    QCOMPARE( pvRecv.nAdd, 2);
    QVERIFY( pv.pipe() && rq.pipe());
}


//// String, byte array, string list and a binary (QPoint) argument
void  UtSapi::testSapiTypes()
{
    UtSapiProvider  pvRecv;
    UtSapiRequester  rqRecv;
    UtTestSapi  pv, rq;
    QVERIFY( pv.open("/ut/sapi/types/p", ArnSapi::Mode::Provider));
    QVERIFY( rq.open("/ut/sapi/types/p"));
    pv.batchConnectTo( &pvRecv, "sapi");
    rq.batchConnectTo( &rqRecv, "sapi");

    QString  s = QString::fromUtf8("a b=c \xC3\xA5\n");
    QByteArray  b( "\x00\x01 =\n\xFF", 6);
    QStringList  l = QStringList() << "x y" << "" << "z=1";
    emit rq.pv_echo( s, b, l);
    QTRY_COMPARE_WITH_TIMEOUT( rqRecv.echo.size(), 3, 2000);
    QCOMPARE( rqRecv.echo.at(0).toString(), s);
    QCOMPARE( rqRecv.echo.at(1).toByteArray(), b);
    QCOMPARE( rqRecv.echo.at(2).toStringList(), l);

    emit rq.pv_pt( QPoint( 3, -4));
    QTRY_COMPARE_WITH_TIMEOUT( rqRecv.pts.size(), 1, 2000);
    QCOMPARE( rqRecv.pts.at(0), QPoint( 4, -3));
}


//// A no_queue method works as a normal call
void  UtSapi::testSapiNoQueue()
{
    UtSapiProvider  pvRecv;
    UtSapiRequester  rqRecv;
    UtTestSapi  pv, rq;
    QVERIFY( pv.open("/ut/sapi/noq/p", ArnSapi::Mode::Provider));
    QVERIFY( rq.open("/ut/sapi/noq/p"));
    pv.batchConnectTo( &pvRecv, "sapi");
    rq.batchConnectTo( &rqRecv, "sapi");

    emit rq.pv_ping();
    QTRY_COMPARE_WITH_TIMEOUT( rqRecv.nPong, 1, 2000);
}


//// batchConnectFrom: a senders signals are connected to the sapi calls
void  UtSapi::testSapiBatchConnectFrom()
{
    UtSapiProvider  pvRecv;
    UtSapiRequester  rqRecv;
    UtSapiSender  snd;
    UtTestSapi  pv, rq;
    QVERIFY( pv.open("/ut/sapi/from/p", ArnSapi::Mode::Provider));
    QVERIFY( rq.open("/ut/sapi/from/p"));
    pv.batchConnectTo( &pvRecv, "sapi");
    rq.batchConnectTo( &rqRecv, "sapi");
    rq.batchConnectFrom( &snd, "sapi");

    emit snd.sapiAdd( 20, 22);
    QTRY_COMPARE_WITH_TIMEOUT( rqRecv.sums.size(), 1, 2000);
    QCOMPARE( rqRecv.sums.at(0), 42);
}


//// UseDefaultCall: unknown methods go to the Default slot instead of an error
void  UtSapi::testSapiDefaultCall()
{
    UtErrCatch  err;
    UtSapiProvider  pvRecv;
    UtTestSapi  pv;
    QVERIFY( pv.open("/ut/sapi/def/p", ArnSapi::Mode::Provider | ArnSapi::Mode::UseDefaultCall));
    pv.batchConnectTo( &pvRecv, "sapi");
    ArnPipe  raw;
    QVERIFY( raw.open("/ut/sapi/def/p"));

    raw = QByteArray("nosuch x=1");
    QTRY_COMPARE_WITH_TIMEOUT( pvRecv.defaults.size(), 1, 2000);
    QVERIFY2( pvRecv.defaults.at(0).startsWith("nosuch"), pvRecv.defaults.at(0).constData());
    QCOMPARE( err.count( ArnError::RpcReceiveError), 0);

    //// Without UseDefaultCall it's an error
    UtTestSapi  pv2;
    QVERIFY( pv2.open("/ut/sapi/def/p2", ArnSapi::Mode::Provider));
    pv2.batchConnectTo( &pvRecv, "sapi");
    ArnPipe  raw2;
    QVERIFY( raw2.open("/ut/sapi/def/p2"));
    raw2 = QByteArray("nosuch x=1");
    QTRY_VERIFY_WITH_TIMEOUT( err.count( ArnError::RpcReceiveError) >= 1, 2000);
    QCOMPARE( pvRecv.defaults.size(), 1);
}


//// Empty path in open() uses the default path
void  UtSapi::testSapiDefaultPath()
{
    UtSapiProvider  pvRecv;
    UtSapiRequester  rqRecv;
    UtTestSapi  pv("/ut/sapi/dp/p", nullptr);
    UtTestSapi  rq("/ut/sapi/dp/p", nullptr);
    QCOMPARE( pv.defaultPath(), QString("/ut/sapi/dp/p"));
    QVERIFY( pv.open( QString(), ArnSapi::Mode::Provider));
    QVERIFY( rq.open());
    QCOMPARE( pv.pipe()->path(), QString("/ut/sapi/dp/p!"));
    QCOMPARE( rq.pipe()->path(), QString("/ut/sapi/dp/p"));
    pv.batchConnectTo( &pvRecv, "sapi");
    rq.batchConnectTo( &rqRecv, "sapi");
    emit rq.pv_add( 1, 1);
    QTRY_COMPARE_WITH_TIMEOUT( rqRecv.sums.size(), 1, 2000);
}


//// sendText gives textReceived at the other end
void  UtSapi::testSapiText()
{
    UtTestSapi  pv, rq;
    QVERIFY( pv.open("/ut/sapi/text/p", ArnSapi::Mode::Provider));
    QVERIFY( rq.open("/ut/sapi/text/p"));
    QSignalSpy  spyRq( &rq, SIGNAL(textReceived(QString)));
    QSignalSpy  spyPv( &pv, SIGNAL(textReceived(QString)));

    pv.sendText( QString::fromUtf8("hello \xC3\xA5"));
    QTRY_COMPARE_WITH_TIMEOUT( spyRq.count(), 1, 2000);
    QCOMPARE( spyRq.at(0).at(0).toString(), QString::fromUtf8("hello \xC3\xA5"));
    rq.sendText("back");
    QTRY_COMPARE_WITH_TIMEOUT( spyPv.count(), 1, 2000);
    QCOMPARE( spyPv.at(0).at(0).toString(), QString("back"));
}


//// ArnRpc::invoke from requester, and a reply via rpcSender()
void  UtSapi::testInvoke()
{
    UtInvokeRecv  pvRecv, rqRecv;
    ArnRpc  pv, rq;
    pv.setMethodPrefix("rpc_");
    pv.setReceiver( &pvRecv);
    pv.setMode( ArnRpc::Mode::Provider);
    QVERIFY( pv.open("/ut/sapi/inv/p"));
    rq.setMethodPrefix("rpc_");
    rq.setReceiver( &rqRecv);
    QVERIFY( rq.open("/ut/sapi/inv/p"));
    QCOMPARE( rq.pipePath(), QString("/ut/sapi/inv/p"));
    QCOMPARE( pv.pipePath(), QString("/ut/sapi/inv/p!"));

    QVERIFY( rq.invoke("calc", MQ_ARG( int, i, 21), MQ_ARG( QString, s, "str"),
                       MQ_ARG( QByteArray, b, QByteArray("ba")),
                       MQ_ARG( QStringList, l, QStringList() << "l1" << "l2")));
    QTRY_COMPARE_WITH_TIMEOUT( pvRecv.n, 1, 2000);
    QCOMPARE( pvRecv.args, QVariantList() << 21 << "str" << QByteArray("ba")
                                          << (QStringList() << "l1" << "l2"));
    QTRY_COMPARE_WITH_TIMEOUT( rqRecv.n, 1, 2000);
    QCOMPARE( rqRecv.lastFunc, QString("result"));
    QCOMPARE( rqRecv.args, QVariantList() << 42);

    //// Binary type and NoQueue
    QVERIFY( rq.invoke("pt", ArnRpc::Invoke::NoQueue, MQ_ARG( QPoint, p, QPoint( 7, 8))));
    QTRY_COMPARE_WITH_TIMEOUT( pvRecv.n, 2, 2000);
    QCOMPARE( pvRecv.args.at(0).toPoint(), QPoint( 7, 8));
}


//// NamedArg and NamedTypedArg modes reach the same method
void  UtSapi::testInvokeNamedArg()
{
    UtInvokeRecv  pvRecv;
    ArnRpc  pv, rq;
    pv.setMethodPrefix("rpc_");
    pv.setReceiver( &pvRecv);
    pv.setMode( ArnRpc::Mode::Provider);
    QVERIFY( pv.open("/ut/sapi/named/p"));
    QVERIFY( rq.open("/ut/sapi/named/p"));
    ArnPipe  spyPipe;
    QList<QByteArray>  sent;
    QVERIFY( spyPipe.open("/ut/sapi/named/p!"));  // Sees what the requester sends
    connect( &spyPipe, QOverload<const QByteArray&>::of( &ArnPipe::changed), this,
             [&sent]( const QByteArray& v) { sent += v; });

    rq.setMode( ArnRpc::Mode::NamedArg);
    QVERIFY( rq.invoke("result", MQ_ARG( int, value, 5)));
    QTRY_COMPARE_WITH_TIMEOUT( pvRecv.n, 1, 2000);
    QCOMPARE( pvRecv.args, QVariantList() << 5);

    rq.setMode( ArnRpc::Mode::NamedTypedArg);
    QVERIFY( rq.invoke("result", MQ_ARG( int, value, 6)));
    QTRY_COMPARE_WITH_TIMEOUT( pvRecv.n, 2, 2000);
    QCOMPARE( pvRecv.args, QVariantList() << 6);

    QTRY_COMPARE_WITH_TIMEOUT( sent.size(), 2, 2000);
    QVERIFY2( sent.at(0).contains("value=5"), sent.at(0).constData());
    QVERIFY2( sent.at(1).contains("value:int=6"), sent.at(1).constData());
}


//// SendSequence and CheckSequence: in order calls give no outOfSequence
void  UtSapi::testInvokeSequence()
{
    UtInvokeRecv  pvRecv;
    ArnRpc  pv, rq;
    pv.setMethodPrefix("rpc_");
    pv.setReceiver( &pvRecv);
    pv.setMode( ArnRpc::Mode::Provider | ArnRpc::Mode::CheckSequence);
    QVERIFY( pv.open("/ut/sapi/seq/p"));
    rq.setMode( ArnRpc::Mode::SendSequence);
    QVERIFY( rq.open("/ut/sapi/seq/p"));
    QSignalSpy  spyOos( &pv, SIGNAL(outOfSequence()));

    for (int i = 0; i < 5; ++i)
        QVERIFY( rq.invoke("result", MQ_ARG( int, value, i)));
    QTRY_COMPARE_WITH_TIMEOUT( pvRecv.n, 5, 2000);
    QCOMPARE( pvRecv.args, QVariantList() << 4);
    QCOMPARE( spyOos.count(), 0);
}


//// L23: a reopened sapi sends each call once (sender signals not added again)
void  UtSapi::testSapiReopen()
{
    UtSapiProvider  pvRecv;
    UtSapiRequester  rqRecv;
    UtTestSapi  pv, rq;
    QVERIFY( pv.open("/ut/sapi/reopen/p", ArnSapi::Mode::Provider));
    QVERIFY( rq.open("/ut/sapi/reopen/p"));
    QVERIFY( rq.open("/ut/sapi/reopen/p"));  // Reopen
    pv.batchConnectTo( &pvRecv, "sapi");
    rq.batchConnectTo( &rqRecv, "sapi");

    emit rq.pv_add( 2, 3);
    QTRY_VERIFY_WITH_TIMEOUT( rqRecv.sums.size() >= 1, 2000);
    QTest::qWait( 200);  // Any duplicate call arrives
    QCOMPARE( pvRecv.nAdd, 1);
    QCOMPARE( rqRecv.sums, QList<int>() << 5);
}

QObject*  newUtSapi()  { return new UtSapi; }

#include "UtSapi.moc"
