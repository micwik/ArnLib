// ArnLib unit tests: RPC over local pipes

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnRpc.hpp>
#include <ArnInc/ArnPipe.hpp>
#include <ArnInc/ArnError.hpp>
#include <ArnInc/XStringMap.hpp>
#include <QtTest>
#include <QPoint>
#include <QTimer>
#include <QDataStream>

using Arn::XStringMap;


class UtRpcRecv : public QObject
{
    Q_OBJECT
public:
    int  n = 0;
    QString  lastFunc;
    QVariantList  args;
    ArnRpc*  sender = nullptr;

public slots:
    void  rpc_test( int i)                      { hit("test") << i; }
    void  rpc_named( QString a, int b)          { hit("named") << a << b; }
    void  rpc_pt( QPoint p)                     { hit("pt") << p; }
    void  rpc_list( QList<int> l)               { hit("list") << QVariant::fromValue( l); }
    void  rpc_who( ArnRpc* s, int i)            { hit("who") << i;  sender = s; }
    void  rpc_eleven( int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, int a9,
                      int a10, int a11)
    { hit("eleven") << a1 << a2 << a3 << a4 << a5 << a6 << a7 << a8 << a9 << a10 << a11; }

private:
    QVariantList&  hit( const QString& func)  { ++n;  lastFunc = func;  args.clear();  return args; }
};


//// Sender signals for addSenderSignals()
class UtRpcSigSender : public QObject
{
    Q_OBJECT
signals:
    void  sig_two( int a, int b);
    void  sig_nine( int a1, int a2, int a3, int a4, int a5, int a6, int a7, int a8, int a9);
};


//// Provider rpc + requester pipe on a local path
struct UtRpcPair
{
    UtRpcRecv  recv;
    ArnRpc  rpc;
    ArnPipe  req;
    QByteArray  replies;

    bool  open( const QString& path, bool includeSender = false)
    {
        qRegisterMetaType< QList<int> >();
#if QT_VERSION < QT_VERSION_CHECK( 6, 0, 0)
        qRegisterMetaTypeStreamOperators< QList<int> >("QList<int>");  // Needed for tb<> on Qt5
#endif
        rpc.setMethodPrefix("rpc_");
        rpc.setReceiver( &recv);
        rpc.setIncludeSender( includeSender);
        rpc.setMode( ArnRpc::Mode::Provider);
        if (!rpc.open( path))  return false;
        if (!req.open( path))  return false;
        QObject::connect( &req, QOverload<const QByteArray&>::of( &ArnPipe::changed), &recv,
                          [this]( const QByteArray& v) { replies += v + "\n"; });
        return true;
    }
};


static QByteArray  rpcCall( const QByteArray& func, const QList<QPair<QByteArray,QByteArray> >& args)
{
    XStringMap  xsm;
    xsm.add("", func);
    for (int i = 0; i < args.size(); ++i)
        xsm.add( args.at(i).first, args.at(i).second);
    return xsm.toXString();
}

static QPair<QByteArray,QByteArray>  arg( const QByteArray& key, const QByteArray& val)
{
    return qMakePair( key, val);
}

static QByteArray  binArg( const QByteArray& payload)
{
    return QByteArray( 1, '\0') + char( DATASTREAM_VER) + payload;
}

static QByteArray  be32( quint32 v)
{
    QByteArray  ret;
    QDataStream  s( &ret, QIODevice::WriteOnly);
    s << v;
    return ret;
}


class UtRpc : public QObject
{
    Q_OBJECT

private slots:
    void  testRpcBasic();
    void  testRpcManyArgs();
    void  testRpcSenderMaxArgs();
    void  testRpcIncludeSender();
    void  testRpcBinaryArgs();
    void  testRpcHeartbeat();
    void  testRpcHeartbeatMoveToThread();
    void  testRpcHeartbeatOff();
    void  testRpcReopenOldPipe();
};


//// Positional, named, default args and $help
void  UtRpc::testRpcBasic()
{
    UtRpcPair  p;
    QVERIFY( p.open("/ut/rpc/basic/p"));

    p.req = rpcCall("test", QList<QPair<QByteArray,QByteArray> >() << arg("int", "5"));
    QTRY_COMPARE_WITH_TIMEOUT( p.recv.n, 1, 2000);
    QCOMPARE( p.recv.args, QVariantList() << 5);

    //// Named args in other order
    p.req = rpcCall("named", QList<QPair<QByteArray,QByteArray> >() << arg("b:int", "3") << arg("a:string", "x"));
    QTRY_COMPARE_WITH_TIMEOUT( p.recv.n, 2, 2000);
    QCOMPARE( p.recv.lastFunc, QString("named"));
    QCOMPARE( p.recv.args, QVariantList() << "x" << 3);

    //// Named, default value for missing arg
    p.req = rpcCall("named", QList<QPair<QByteArray,QByteArray> >() << arg("a:string", "y"));
    QTRY_COMPARE_WITH_TIMEOUT( p.recv.n, 3, 2000);
    QCOMPARE( p.recv.args, QVariantList() << "y" << 0);

    //// P2: $help shows binary types as tb<T>
    p.req = QByteArray("$help");
    QTRY_VERIFY_WITH_TIMEOUT( p.replies.contains("pt "), 2000);
    QTest::qWait( 50);
    QVERIFY2( p.replies.contains("tb<QPoint>"), p.replies.constData());
}


//// C3: more than 10 args is refused without crash
void  UtRpc::testRpcManyArgs()
{
    UtErrCatch  err;
    UtRpcPair  p;
    QVERIFY( p.open("/ut/rpc/many/p"));

    QList<QPair<QByteArray,QByteArray> >  args;
    for (int i = 1; i <= 11; ++i)  args << arg("int", QByteArray::number(i));
    p.req = rpcCall("eleven", args);
    QTest::qWait( 200);
    QCOMPARE( p.recv.n, 0);
    QVERIFY( err.count( ArnError::RpcReceiveError) >= 1);

    //// Named call to a method with 11 parameters
    QList<QPair<QByteArray,QByteArray> >  named;
    named << arg("a1:int", "1");
    p.req = rpcCall("eleven", named);
    QTest::qWait( 200);
    QCOMPARE( p.recv.n, 0);
    QVERIFY( err.count( ArnError::RpcReceiveError) >= 2);
}


//// M17: a sender signal with more than 8 parameters is skipped (no stack overflow)
void  UtRpc::testRpcSenderMaxArgs()
{
    UtErrCatch  err;
    UtRpcPair  p;
    QVERIFY( p.open("/ut/rpc/sig/p"));
    UtRpcSigSender  sender;
    p.rpc.addSenderSignals( &sender, "sig_");
    QVERIFY( err.count( ArnError::RpcInvokeError) >= 1);
    QVERIFY( err.contains("sig_nine"));

    emit sender.sig_two( 1, 2);
    QTRY_VERIFY_WITH_TIMEOUT( p.replies.contains("two"), 2000);
    emit sender.sig_nine( 1, 2, 3, 4, 5, 6, 7, 8, 9);
    QTest::qWait( 100);
    QVERIFY2( !p.replies.contains("nine"), p.replies.constData());
}


//// M12: deprecated IncludeSender mode gives the right sender
void  UtRpc::testRpcIncludeSender()
{
    UtRpcPair  p;
    QVERIFY( p.open("/ut/rpc/sender/p", true));
    p.req = rpcCall("who", QList<QPair<QByteArray,QByteArray> >() << arg("int", "7"));
    QTRY_COMPARE_WITH_TIMEOUT( p.recv.n, 1, 2000);
    QCOMPARE( p.recv.args, QVariantList() << 7);
    QCOMPARE( p.recv.sender, &p.rpc);
}


//// M9: binary args, incomplete data refused
void  UtRpc::testRpcBinaryArgs()
{
    UtErrCatch  err;
    UtRpcPair  p;
    QVERIFY( p.open("/ut/rpc/bin/p"));

    QByteArray  payload;
    QDataStream  s( &payload, QIODevice::WriteOnly);
    s.setVersion( DATASTREAM_VER);
    s << (QList<int>() << 1 << 2 << 3);
    p.req = rpcCall("list", QList<QPair<QByteArray,QByteArray> >() << arg("tb<QList<int>>", binArg( payload)));
    QTRY_COMPARE_WITH_TIMEOUT( p.recv.n, 1, 2000);
    QCOMPARE( p.recv.args.at(0).value< QList<int> >(), QList<int>() << 1 << 2 << 3);
    QCOMPARE( err.count( ArnError::RpcReceiveError), 0);

    p.req = rpcCall("list", QList<QPair<QByteArray,QByteArray> >()
                    << arg("tb<QList<int>>", binArg( be32( 0xFFFFFFF0) + QByteArray( 8, '\0'))));
    QTest::qWait( 200);
    QCOMPARE( p.recv.n, 1);  // Not invoked
    QVERIFY( err.count( ArnError::RpcReceiveError) >= 1);

    p.req = rpcCall("pt", QList<QPair<QByteArray,QByteArray> >() << arg("tb<QPoint>", binArg( QByteArray( 2, '\0'))));
    QTest::qWait( 200);
    QCOMPARE( p.recv.n, 1);  // Truncated QPoint, not invoked
}


//// Heartbeat is sent on the pipe
void  UtRpc::testRpcHeartbeat()
{
    UtRpcPair  p;
    QVERIFY( p.open("/ut/rpc/hb/p"));
    p.rpc.setHeartBeatSend( 1);
    QTRY_VERIFY_WITH_TIMEOUT( p.replies.contains("$heartbeat"), 2500);
    p.rpc.setHeartBeatSend( 0);
}


//// N2: $heartbeat off is not a received heartbeat
void  UtRpc::testRpcHeartbeatOff()
{
    UtRpcPair  p;
    QVERIFY( p.open("/ut/rpc/hboff/p"));
    QSignalSpy  spy( &p.rpc, SIGNAL(heartBeatReceived()));

    p.req = QByteArray("$heartbeat off");
    QTRY_VERIFY_WITH_TIMEOUT( p.replies.contains("off1"), 2000);  // Handled, replied
    QCOMPARE( spy.count(), 0);

    p.req = QByteArray("$heartbeat 5");  // A real heartbeat still counts
    QTRY_COMPARE_WITH_TIMEOUT( spy.count(), 1, 2000);
}


//// L2: heartbeat timers follow moveToThread()
void  UtRpc::testRpcHeartbeatMoveToThread()
{
    UtMsgCatch  msg;
    QThread  worker;
    ArnRpc*  rpc = new ArnRpc;
    rpc->moveToThread( &worker);
    worker.start();
    QThread*  mainThread = QThread::currentThread();
    int  nChildTimers = -1;
    bool  allInWorker = false;
    bool  anyActive = false;
    QMetaObject::invokeMethod( rpc, [&]() {
        rpc->setHeartBeatSend( 1);
        rpc->setHeartBeatCheck( 2);
        QList<QTimer*>  timers = rpc->findChildren<QTimer*>();
        nChildTimers = timers.size();
        allInWorker = !timers.isEmpty();
        foreach (QTimer* t, timers) {
            allInWorker &= (t->thread() == QThread::currentThread());
            anyActive |= t->isActive();
        }
        rpc->setHeartBeatSend( 0);
        rpc->setHeartBeatCheck( 0);
        rpc->moveToThread( mainThread);  // Back for cleanup
    }, Qt::BlockingQueuedConnection);
    worker.quit();
    worker.wait();
    delete rpc;
    QCOMPARE( nChildTimers, 2);
    QVERIFY( allInWorker);
    QVERIFY( anyActive);
    QVERIFY( !msg.contains("Timers cannot be started"));
}


//// L22: after a reopen the old pipe neither runs calls nor closes the new pipe
void  UtRpc::testRpcReopenOldPipe()
{
    const QString  pathA = "/ut/rpc/reopen/a";
    const QString  pathB = "/ut/rpc/reopen/b";
    UtRpcRecv  recv;
    ArnRpc  rpc;
    rpc.setMethodPrefix("rpc_");
    rpc.setReceiver( &recv);
    rpc.setMode( ArnRpc::Mode::Provider);
    QSignalSpy  spyClosed( &rpc, SIGNAL(pipeClosed()));
    QVERIFY( rpc.open( pathA));
    ArnPipe  reqA;
    QVERIFY( reqA.open( pathA));

    QVERIFY( rpc.open( pathB));  // Old pipe is deleted later
    ArnPipe  reqB;
    QVERIFY( reqB.open( pathB));

    //// Before the old pipe is deleted: a call on it and its link destroyed
    reqA = rpcCall("test", QList<QPair<QByteArray,QByteArray> >() << arg("int", "1"));
    ArnM::destroyLink( pathA);
    QTest::qWait( 200);
    QCOMPARE( recv.n, 0);  // Call on the old pipe not run
    QCOMPARE( spyClosed.count(), 0);
    QVERIFY( rpc.pipe());
    QCOMPARE( rpc.pipe()->path(), Arn::twinPath( pathB));

    reqB = rpcCall("test", QList<QPair<QByteArray,QByteArray> >() << arg("int", "5"));
    QTRY_COMPARE_WITH_TIMEOUT( recv.n, 1, 2000);
    QCOMPARE( recv.args, QVariantList() << 5);
    ArnM::destroyLink("/ut/rpc/reopen/");
}

QObject*  newUtRpc()  { return new UtRpc; }

#include "UtRpc.moc"
