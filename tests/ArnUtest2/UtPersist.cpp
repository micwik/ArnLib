// ArnLib unit tests: ArnPersist file store, database store and service api (sapi)

#include "../common/UtestCommon.hpp"
#include <ArnInc/ArnM.hpp>
#include <ArnInc/ArnPersist.hpp>
#include <ArnInc/ArnPersistSapi.hpp>
#include <ArnInc/ArnItem.hpp>
#include <ArnInc/ArnError.hpp>
#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#ifdef Q_OS_UNIX
#  include <unistd.h>
#endif


static bool  isRoot()
{
#ifdef Q_OS_UNIX
    return geteuid() == 0;
#else
    return false;
#endif
}


static bool  writeFile( const QString& path, const QByteArray& data)
{
    QDir().mkpath( QFileInfo( path).path());
    QFile  f( path);
    if (!f.open( QIODevice::WriteOnly))  return false;
    return f.write( data) == data.size();
}


static QByteArray  readFile( const QString& path)
{
    QFile  f( path);
    if (!f.open( QIODevice::ReadOnly))  return QByteArray("<cant read>");
    return f.readAll();
}


class UtPersist : public QObject
{
    Q_OBJECT

    //// Persist file for an Arn path, e.g. "/ut/pst/ok" -> <dir>/@/ut/pst/ok
    static QString  persistFile( const QTemporaryDir& tmp, const QString& arnPath)
    {
        return tmp.path() + "/files/" + Arn::convertPath( arnPath, Arn::NameF::Relative);
    }

private slots:
    void  testPersistFileLoadSave();
    void  testPersistDb();
    void  testPersistSapiPathTraversal();
};


//// M6: file store load and save, errors keep the existing data
void  UtPersist::testPersistFileLoadSave()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    UtErrCatch  err;
    QVERIFY( writeFile( persistFile( tmp, "/ut/pst/ok"), "fileval"));
    QVERIFY( writeFile( persistFile( tmp, "/ut/pst/ro"), "orig"));
    QVERIFY( writeFile( persistFile( tmp, "/ut/pst/noread"), "secret"));
    QFile::setPermissions( persistFile( tmp, "/ut/pst/ro"), QFile::ReadOwner | QFile::ReadUser);
    QFile::setPermissions( persistFile( tmp, "/ut/pst/noread"), QFileDevice::Permissions());
    ArnM::setValue("/ut/pst/noread", QString("live"));

    {
        ArnPersist  persist;
        persist.setPersistDir( tmp.path() + "/files");
        QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
        QVERIFY( persist.setMountPoint("/"));
        QTest::qWait( 100);

        ArnItem  ok("/ut/pst/ok");
        QCOMPARE( ok.toString(), QString("fileval"));

        if (!isRoot()) {
            ArnItem  noread("/ut/pst/noread");
            QCOMPARE( noread.toString(), QString("live"));  // Not wiped by a failed read
            QVERIFY( err.count( ArnError::NotOpen) >= 1);

            ArnItem  ro("/ut/pst/ro");
            QCOMPARE( ro.toString(), QString("orig"));
            int  nErr = err.texts.size();
            ro = "new";
            QVERIFY( persist.flush());
            QTest::qWait( 50);
            QCOMPARE( readFile( persistFile( tmp, "/ut/pst/ro")), QByteArray("orig"));  // Kept
            QVERIFY( err.texts.size() > nErr);
        }

        ok = "updated";
        QVERIFY( persist.flush());
        QTest::qWait( 50);
        QCOMPARE( readFile( persistFile( tmp, "/ut/pst/ok")), QByteArray("updated"));
        QStringList  files = QDir( QFileInfo( persistFile( tmp, "/ut/pst/ok")).path()).entryList( QDir::Files);
        files.sort();
        QCOMPARE( files, QStringList() << "noread" << "ok" << "ro");  // No temp files left
    }
    QFile::setPermissions( persistFile( tmp, "/ut/pst/ro"), QFile::ReadOwner | QFile::WriteOwner);
    QFile::setPermissions( persistFile( tmp, "/ut/pst/noread"), QFile::ReadOwner | QFile::WriteOwner);
    ArnM::destroyLink("/ut/pst/");
}


//// Database store: a Save mode value is stored and found again
void  UtPersist::testPersistDb()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    ArnPersist  persist;
    persist.setPersistDir( tmp.path() + "/files");
    QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
    QVERIFY( persist.setMountPoint("/"));

    ArnItem  it;
    it.setSaveMode();
    QVERIFY( it.open("/ut/pstdb/v"));
    it = "dbval";
    QVERIFY( persist.flush());
    QTest::qWait( 50);

    int  storeId = -1;
    QVERIFY( persist.getDbId("/ut/pstdb/v", storeId));
    QVERIFY( storeId > 0);
    QString  path;
    QByteArray  value;
    QVERIFY( persist.getDbValue( storeId, path, value));
    QCOMPARE( path, QString("/ut/pstdb/v"));
    QVERIFY2( value.contains("dbval"), value.constData());
    ArnM::destroyLink("/ut/pstdb/");
}


//// C4: persist service api must not touch or remove files outside the persist dir
void  UtPersist::testPersistSapiPathTraversal()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    QString  outside = tmp.path() + "/outside.txt";
    QVERIFY( writeFile( outside, "keep"));
    QString  filesDir = tmp.path() + "/files";
    QDir().mkpath( filesDir);

    ArnPersist  persist;
    persist.setPersistDir( filesDir);
    QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
    QVERIFY( persist.setMountPoint("/"));

    ArnPersistSapi  req;
    QVERIFY( req.open());  // Requester
    QList<bool>  rmResults;
    QList<bool>  touchResults;
    connect( &req, &ArnPersistSapi::rq_rmR,    this, [&rmResults]( bool ok) { rmResults += ok; });
    connect( &req, &ArnPersistSapi::rq_touchR, this, [&touchResults]( bool ok) { touchResults += ok; });

    emit req.pv_rm("/../outside.txt");
    emit req.pv_rm("/../../" + QFileInfo( tmp.path()).fileName() + "/outside.txt");
    emit req.pv_touch("/../outside2.txt");
    emit req.pv_touch("/ut/pstsapi/inside");
    QTRY_COMPARE_WITH_TIMEOUT( rmResults.size(), 2, 3000);
    QTRY_COMPARE_WITH_TIMEOUT( touchResults.size(), 2, 3000);
    QCOMPARE( rmResults, QList<bool>() << false << false);
    QCOMPARE( touchResults, QList<bool>() << false << true);
    QCOMPARE( readFile( outside), QByteArray("keep"));
    QVERIFY( !QFile::exists( tmp.path() + "/outside2.txt"));
    QVERIFY( QFile::exists( filesDir + "/" + Arn::convertPath("/ut/pstsapi/inside", Arn::NameF::Relative)));
    ArnM::destroyLink("/ut/pstsapi/");
}


QObject*  newUtPersist()  { return new UtPersist; }

#include "UtPersist.moc"
