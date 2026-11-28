// Common helpers for the ArnLib tests (ArnUtest1/2/3, ArnFTest1, ArnTestAll)

#ifndef UTESTCOMMON_HPP
#define UTESTCOMMON_HPP

#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnLib.hpp>
#include <QObject>
#include <QtTest>
#include <QVector>
#include <QStringList>
#include <QList>
#include <QMutex>
#include <QMutexLocker>
#include <QThread>
#include <QEventLoop>
#include <QCoreApplication>
#include <QProcess>
#include <QFileInfo>
#include <QFile>
#include <QTemporaryFile>
#include <QRegularExpression>
#include <QMap>
#include <functional>
#include <cstdio>

class QSslConfiguration;
class ArnBasicItem;
class ArnClient;

//// Collects ArnM error log entries while alive
class UtErrCatch : public QObject
{
public:
    QStringList  texts;
    QList<uint>  codes;

    UtErrCatch()
    {
        connect( &ArnM::instance(), &ArnM::errorLogSig, this, [this]( const QString& txt, uint code, void*) {
            texts += txt;
            codes += code;
        });
    }

    int  count( uint code)  const  { return codes.count( code); }
    bool  contains( const QString& part)  const
    {
        foreach (const QString& t, texts)
            if (t.contains( part))  return true;
        return false;
    }
};


//// Collects qWarning()/qDebug() messages while alive (also from other threads)
class UtMsgCatch
{
public:
    UtMsgCatch()
    {
        QMutexLocker  lock( &mutex());
        list().clear();
        _old = qInstallMessageHandler( &UtMsgCatch::handler);
        oldHandler() = _old;
    }

    ~UtMsgCatch()
    {
        qInstallMessageHandler( _old);
    }

    QStringList  messages()  const
    {
        QMutexLocker  lock( &mutex());
        return list();
    }

    bool  contains( const QString& part)  const
    {
        foreach (const QString& m, messages())
            if (m.contains( part))  return true;
        return false;
    }

private:
    static void  handler( QtMsgType type, const QMessageLogContext& ctx, const QString& msg)
    {
        {
            QMutexLocker  lock( &mutex());
            list() += msg;
        }
        if (oldHandler())  oldHandler()( type, ctx, msg);
    }

    static QMutex&  mutex()  { static QMutex  m;  return m; }
    static QStringList&  list()  { static QStringList  l;  return l; }
    static QtMessageHandler&  oldHandler()  { static QtMessageHandler  h = nullptr;  return h; }

    QtMessageHandler  _old;
};


//// Run fn in a new thread, keep the main event loop running (ArnM proxies to main thread)
inline void  utRunInThread( std::function<void()> fn)
{
    QThread*  th = QThread::create( fn);
    QEventLoop  loop;
    QObject::connect( th, &QThread::finished, &loop, &QEventLoop::quit);
    th->start();
    loop.exec();
    th->wait();
    delete th;
}


//// Run a function test helper program, results from its "FT key=value" stdout lines.
/// Returns false with failText at a missing helper ("Helper not found: ..."), timeout or crash.
inline bool  utRunHelper( const QString& path, const QStringList& args, QMap<QString,int>& out,
                          QString& err, int& exitCode, QString& failText, int timeoutMs = 15000)
{
    if (!QFileInfo( path).isExecutable()) {
        failText = "Helper not found: " + path;
        return false;
    }
    QProcess  proc;
    proc.start( path, args);
    if (!proc.waitForFinished( timeoutMs)) {
        proc.kill();
        proc.waitForFinished( 2000);
        failText = "Helper timeout, args=" + args.join(" ");
        return false;
    }
    if (proc.exitStatus() != QProcess::NormalExit) {
        failText = "Helper crashed, args=" + args.join(" ");
        return false;
    }
    exitCode = proc.exitCode();
    err = QString::fromUtf8( proc.readAllStandardError());
    foreach (const QByteArray& line, proc.readAllStandardOutput().split('\n')) {
        if (!line.startsWith("FT "))  continue;
        int  eq = line.indexOf('=');
        if (eq < 0)  continue;
        out.insert( QString::fromUtf8( line.mid( 3, eq - 3)), line.mid( eq + 1).toInt());
    }
    return true;
}

//// Run a helper in a test function: skip when the helper is missing, fail at timeout or crash
#define UT_RUN_HELPER( path, args, out, err, exitCode) \
    do { \
        QString  utFailText_; \
        if (!utRunHelper( path, args, out, err, exitCode, utFailText_)) { \
            if (utFailText_.startsWith("Helper not found"))  QSKIP( qPrintable( utFailText_)); \
            QFAIL( qPrintable( utFailText_)); \
        } \
    } while (0)


//// Result of one test class, from its QtTest "Totals:" line
struct UtTotals
{
    QString  name;  // Class name
    int  pass = 0;
    int  fail = 0;
    int  skip = 0;
    int  blacklist = 0;
    qint64  ms = 0;
    bool  valid = false;  // Totals line found
};


//// Run several QtTest classes in this one process.
/// Test function names given on the command line are only passed to the classes that
/// have them, so e.g. "ArnUtest1 testRpcBasic" works. Options are passed to all classes.
/// With totals, the result of each run class is appended there (an extra txt logger to a
/// temporary file gives its "Totals:" line), the console output is kept.
inline int  utRunTests( const QList<QObject*>& tests, int argc, char* argv[],
                        QList<UtTotals>* totals = nullptr)
{
    static const char*  optWithValue[] = { "-o", "-maxwarnings", "-iterations", "-median",
                                           "-minimumvalue", "-minimumtotal", "-eventdelay",
                                           "-keydelay", "-mousedelay", "-repeat", nullptr };
    QList<QByteArray>  opts;   // Options with their values
    QList<QByteArray>  funcs;  // Test function names (with optional :tag)
    for (int i = 1; i < argc; ++i) {
        QByteArray  a( argv[i]);
        if (a.startsWith('-')) {
            opts += a;
            for (int k = 0; optWithValue[k]; ++k) {
                if ((a == optWithValue[k]) && (i + 1 < argc)) {
                    opts += QByteArray( argv[++i]);
                    break;
                }
            }
        }
        else
            funcs += a;
    }

    if (totals) {  // Keep the console logger when adding the totals logger
        static const char*  fmtFlags[] = { "-txt", "-csv", "-xml", "-lightxml", "-junitxml",
                                           "-teamcity", "-tap", nullptr };
        bool  hasOut = opts.contains("-o");
        for (int i = 0; !hasOut && (i < opts.size()); ++i) {
            for (int k = 0; fmtFlags[k]; ++k) {
                if (opts.at(i) == fmtFlags[k]) {
                    opts[i] = "-o";  // Old style format flag to console logger
                    opts.insert( i + 1, QByteArray("-,") + QByteArray( fmtFlags[k] + 1));
                    hasOut = true;
                    break;
                }
            }
        }
        if (!hasOut)
            opts << "-o" << "-,txt";
    }

    int  status = 0;
    QList<QByteArray>  unknown = funcs;  // Not found in any class
    foreach (QObject* t, tests) {
        QList<QByteArray>  myFuncs;
        foreach (const QByteArray& f, funcs) {
            QByteArray  name = f.left( f.indexOf(':') < 0 ? f.size() : f.indexOf(':'));
            if (t->metaObject()->indexOfMethod( name + "()") >= 0) {
                myFuncs += f;
                unknown.removeAll( f);
            }
        }
        if (!funcs.isEmpty() && myFuncs.isEmpty())  continue;  // Nothing selected in this class

        QList<QByteArray>  args;
        args << QByteArray( argv[0]) << opts;
        QTemporaryFile  totFile;
        if (totals && totFile.open())
            args << "-o" << (QFile::encodeName( totFile.fileName()) + ",txt");
        args << myFuncs;
        QVector<char*>  argp;
        for (int i = 0; i < args.size(); ++i)
            argp += args[i].data();
        status |= QTest::qExec( t, argp.size(), argp.data());

        if (totals) {
            UtTotals  tot;
            tot.name = QString::fromLatin1( t->metaObject()->className());
            QFile  f( totFile.fileName());
            if (f.open( QIODevice::ReadOnly)) {
                QRegularExpression  re("Totals: (\\d+) passed, (\\d+) failed, (\\d+) skipped, "
                                       "(\\d+) blacklisted, (\\d+)ms");
                QRegularExpressionMatch  m = re.match( QString::fromUtf8( f.readAll()));
                if (m.hasMatch()) {
                    tot.pass      = m.captured(1).toInt();
                    tot.fail      = m.captured(2).toInt();
                    tot.skip      = m.captured(3).toInt();
                    tot.blacklist = m.captured(4).toInt();
                    tot.ms        = m.captured(5).toLongLong();
                    tot.valid     = true;
                }
            }
            totals->append( tot);
        }
    }
    foreach (const QByteArray& f, unknown) {
        std::fprintf( stderr, "Unknown test function: %s\n", f.constData());
        status |= 1;
    }
    return status;
}


//// Test-only access to ArnLib internals, see UtestPeek.cpp
#ifdef ARNUTEST3
class ArnZeroConfB;
class ArnZeroConfBrowser;
class ArnZeroConfRegister;
#endif
namespace UtPeek {
bool  remoteRegexSafe( const QByteArray& pattern);
QList<bool>  linkChainHasMutex( ArnBasicItem* item);
void  linkSetThreaded( ArnBasicItem* item);
bool  linkIsMaster( ArnBasicItem* item);
QSslConfiguration  clientSslConf( ArnClient* client);
QStringList  clientPipeQueueData( ArnClient* client);
void  clientQueueNumNearMax( ArnClient* client);
#ifdef ARNUTEST3
void  zeroConfBrowseUpdate( ArnZeroConfBrowser* browser, bool isAdded, const QString& name,
                            const QString& domain);
void  zeroConfRegisterFailed( ArnZeroConfRegister* reg, int errCode);
bool  zeroConfHasRef( ArnZeroConfB* zc);
#endif
}

#endif // UTESTCOMMON_HPP
