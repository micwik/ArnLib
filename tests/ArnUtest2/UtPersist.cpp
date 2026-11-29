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
#include <QPoint>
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
    void  testPersistSapiTouchKeepsValue();
    void  testPersistSapiRmRelPath();
    void  testPersistDbRestart();
    void  testPersistSapiInfoLs();
    void  testPersistSapiDb();
    void  testPersistArchiveLoadTest();
    void  testPersistMandatoryFolderRestart();
    void  testPersistSapiRmFolder();
    void  testPersistSapiFileToDb();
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


//// L15: persist rm with a relative path also stops the file store, the file doesn't come back
void  UtPersist::testPersistSapiRmRelPath()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    const QString  file = persistFile( tmp, "/ut/pstrm/v");
    QVERIFY( writeFile( file, "file"));
    QVERIFY( writeFile( persistFile( tmp, "/ut/pstrm/other"), "o"));  // Keeps the folder at rm

    ArnPersist  persist;
    persist.setPersistDir( tmp.path() + "/files");
    QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
    QVERIFY( persist.setMountPoint("/"));
    QTest::qWait( 100);
    ArnItem  v("/ut/pstrm/v");
    QCOMPARE( v.toString(), QString("file"));  // Loaded from the persist file

    ArnPersistSapi  req;
    QVERIFY( req.open());  // Requester
    QList<bool>  rmResults;
    connect( &req, &ArnPersistSapi::rq_rmR, this, [&rmResults]( bool ok) { rmResults += ok; });
    emit req.pv_rm("ut/pstrm/v");  // Relative path
    QTRY_COMPARE_WITH_TIMEOUT( rmResults.size(), 1, 3000);
    QVERIFY( rmResults.at(0));
    QVERIFY( !QFile::exists( file));

    v = "new";
    QVERIFY( persist.flush());
    QTest::qWait( 50);
    QVERIFY( !QFile::exists( file));  // Not a file persist item any more
    ArnM::destroyLink("/ut/pstrm/");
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


//// L27: touch makes a value file persistent and keeps it, an existing file is loaded
void  UtPersist::testPersistSapiTouchKeepsValue()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    QDir().mkpath( tmp.path() + "/files");
    ArnM::setValue("/ut/pstsapi/touch/v", QString("keep"));
    QVERIFY( writeFile( persistFile( tmp, "/ut/pstsapi/touch/f"), "from file"));

    ArnPersist  persist;
    persist.setPersistDir( tmp.path() + "/files");
    QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
    QVERIFY( persist.setMountPoint("/"));
    ArnM::setValue("/ut/pstsapi/touch/f", QString("live"));  // Not from the file yet (no touch)

    ArnPersistSapi  req;
    QVERIFY( req.open());  // Requester
    QList<bool>  touchResults;
    connect( &req, &ArnPersistSapi::rq_touchR, this, [&touchResults]( bool ok) { touchResults += ok; });

    emit req.pv_touch("/ut/pstsapi/touch/v");  // Value, no file
    emit req.pv_touch("/ut/pstsapi/touch/f");  // Existing file
    emit req.pv_touch("/ut/pstsapi/touch/n");  // No object, no file
    QTRY_COMPARE_WITH_TIMEOUT( touchResults.size(), 3, 3000);
    QCOMPARE( touchResults, QList<bool>() << true << true << true);
    QTest::qWait( 100);

    QCOMPARE( ArnM::valueString("/ut/pstsapi/touch/v"), QString("keep"));
    QCOMPARE( readFile( persistFile( tmp, "/ut/pstsapi/touch/v")), QByteArray("keep"));
    QCOMPARE( ArnM::valueString("/ut/pstsapi/touch/f"), QString("from file"));
    QVERIFY( ArnM::exist("/ut/pstsapi/touch/n"));
    QCOMPARE( ArnM::valueString("/ut/pstsapi/touch/n"), QString());
    QCOMPARE( readFile( persistFile( tmp, "/ut/pstsapi/touch/n")), QByteArray());
    ArnM::destroyLink("/ut/pstsapi/");
}


//// A Save mode value comes back from the database after the object is gone
void  UtPersist::testPersistDbRestart()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    {
        ArnPersist  persist;
        persist.setPersistDir( tmp.path() + "/files");
        QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
        QVERIFY( persist.setMountPoint("/"));
        ArnItem  it;
        it.setSaveMode();
        QVERIFY( it.open("/ut/pstrs/v"));
        it = "kept";
        QVERIFY( persist.flush());
        QTest::qWait( 50);
    }
    ArnM::destroyLink("/ut/pstrs/");
    QTRY_VERIFY_WITH_TIMEOUT( !ArnM::exist("/ut/pstrs/v"), 2000);

    ArnPersist  persist2;
    persist2.setPersistDir( tmp.path() + "/files");
    QVERIFY( persist2.setupDataBase( tmp.path() + "/persist.db"));
    QVERIFY( persist2.setMountPoint("/"));
    ArnItem  it2;
    it2.setSaveMode();
    QVERIFY( it2.open("/ut/pstrs/v"));
    QTRY_COMPARE_WITH_TIMEOUT( it2.toString(), QString("kept"), 2000);
    ArnM::destroyLink("/ut/pstrs/");
}


//// Persist service api: info, ls of persist files and flush
void  UtPersist::testPersistSapiInfoLs()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    QVERIFY( writeFile( persistFile( tmp, "/ut/pstls/a"), "1"));
    QVERIFY( writeFile( persistFile( tmp, "/ut/pstls/sub/b"), "2"));
    QVERIFY( writeFile( persistFile( tmp, "/ut/other/c"), "3"));
    ArnPersist  persist;
    persist.setPersistDir( tmp.path() + "/files");
    QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
    QVERIFY( persist.setMountPoint("/"));

    ArnPersistSapi  req;
    QVERIFY( req.open());
    QStringList  infoR, lsR;
    QList<bool>  flushR;
    connect( &req, &ArnPersistSapi::rq_infoR, this, [&infoR]( QString name, QString ver) { infoR << name << ver; });
    connect( &req, &ArnPersistSapi::rq_lsR, this, [&lsR]( QStringList files) { lsR = files; });
    connect( &req, &ArnPersistSapi::rq_flushR, this, [&flushR]( bool ok, const QString&) { flushR += ok; });

    emit req.pv_info();
    QTRY_COMPARE_WITH_TIMEOUT( infoR.size(), 2, 3000);
    QCOMPARE( infoR.at(0), QString("Arn Persist"));

    emit req.pv_ls("/ut/pstls/");
    QTRY_VERIFY_WITH_TIMEOUT( !lsR.isEmpty(), 3000);
    lsR.sort();
    QCOMPARE( lsR, QStringList() << "/ut/pstls/a" << "/ut/pstls/sub/b");

    emit req.pv_flush();
    QTRY_COMPARE_WITH_TIMEOUT( flushR, QList<bool>() << true, 3000);
    ArnM::destroyLink("/ut/pstls/");
    ArnM::destroyLink("/ut/other/");
}


//// Persist service api: database ls, mandatory and mark unused
void  UtPersist::testPersistSapiDb()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    ArnPersist  persist;
    persist.setPersistDir( tmp.path() + "/files");
    QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
    QVERIFY( persist.setMountPoint("/"));
    ArnItem  a, b;
    a.setSaveMode();
    b.setSaveMode();
    QVERIFY( a.open("/ut/pstsdb/a"));
    QVERIFY( b.open("/ut/pstsdb/sub/b"));
    a = "va";
    b = "vb";
    QVERIFY( persist.flush());
    QTest::qWait( 50);

    ArnPersistSapi  req;
    QVERIFY( req.open());
    QList<QStringList>  dbLsR, mandLsR;
    QList<bool>  mandR, unusedR;
    connect( &req, &ArnPersistSapi::rq_dbLsR, this, [&dbLsR]( QStringList p) { p.sort();  dbLsR += p; });
    connect( &req, &ArnPersistSapi::rq_dbMandatoryLsR, this, [&mandLsR]( QStringList p) { p.sort();  mandLsR += p; });
    connect( &req, &ArnPersistSapi::rq_dbMandatoryR, this, [&mandR]( bool ok) { mandR += ok; });
    connect( &req, &ArnPersistSapi::rq_dbMarkUnusedR, this, [&unusedR]( bool ok) { unusedR += ok; });

    emit req.pv_dbLs("/ut/pstsdb/");
    QTRY_COMPARE_WITH_TIMEOUT( dbLsR.size(), 1, 3000);
    QCOMPARE( dbLsR.at(0), QStringList() << "/ut/pstsdb/a" << "/ut/pstsdb/sub/b");

    emit req.pv_dbMandatory("/ut/pstsdb/a", true);
    QTRY_COMPARE_WITH_TIMEOUT( mandR, QList<bool>() << true, 3000);
    emit req.pv_dbMandatoryLs("/ut/pstsdb/");
    QTRY_COMPARE_WITH_TIMEOUT( mandLsR.size(), 1, 3000);
    QCOMPARE( mandLsR.at(0), QStringList() << "/ut/pstsdb/a");

    emit req.pv_dbMarkUnused("/ut/pstsdb/sub/");
    QTRY_COMPARE_WITH_TIMEOUT( unusedR, QList<bool>() << true, 3000);
    emit req.pv_dbLs("/ut/pstsdb/");
    emit req.pv_dbLs("/ut/pstsdb/", false);
    QTRY_COMPARE_WITH_TIMEOUT( dbLsR.size(), 3, 3000);
    QCOMPARE( dbLsR.at(1), QStringList() << "/ut/pstsdb/a");
    QCOMPARE( dbLsR.at(2), QStringList() << "/ut/pstsdb/sub/b");
    ArnM::destroyLink("/ut/pstsdb/");
}


//// L32: file persist to DB (as ArnBrowser: Save mode, then rm of the file) keeps the value persisted in the DB
void  UtPersist::testPersistSapiFileToDb()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    const QString  path = "/ut/pstfd/v";
    const QString  file = persistFile( tmp, path);
    QVERIFY( writeFile( file, "file"));
    QVERIFY( writeFile( persistFile( tmp, "/ut/pstfd/other"), "o"));  // Keeps the folder at rm

    ArnPersist  persist;
    persist.setPersistDir( tmp.path() + "/files");
    QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
    QVERIFY( persist.setMountPoint("/"));
    QTest::qWait( 100);
    ArnItem  v( path);
    QCOMPARE( v.toString(), QString("file"));  // Loaded from the persist file

    UtErrCatch  err;
    ArnPersistSapi  req;
    QVERIFY( req.open());  // Requester
    QList<bool>  rmResults;
    connect( &req, &ArnPersistSapi::rq_rmR, this, [&rmResults]( bool ok) { rmResults += ok; });
    v.setSaveMode();
    emit req.pv_rm( path);
    QTRY_COMPARE_WITH_TIMEOUT( rmResults.size(), 1, 3000);
    QVERIFY( rmResults.at(0));
    QVERIFY( !QFile::exists( file));

    v = "db";
    QVERIFY( persist.flush());
    QTest::qWait( 50);
    QVERIFY( !err.contains("storeId"));
    int  storeId = -1;
    QVERIFY( persist.getDbId( path, storeId));
    QString  dbPath;
    QByteArray  value;
    QVERIFY( persist.getDbValue( storeId, dbPath, value));
    QVERIFY2( value.contains("db"), value.constData());
    QVERIFY( !QFile::exists( file));  // Not a file persist item any more
    ArnM::destroyLink("/ut/pstfd/");
}


//// Persist archive of the database, service api load (files read again) and test text
void  UtPersist::testPersistArchiveLoadTest()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    QVERIFY( QDir( tmp.path()).mkpath("archive"));
    QVERIFY( writeFile( persistFile( tmp, "/ut/pstarc/f"), "first"));
    ArnPersist  persist;
    persist.setVcs( arnNullptr);  // No VCS
    persist.setPersistDir( tmp.path() + "/files");
    persist.setArchiveDir( tmp.path() + "/archive");
    QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
    QVERIFY( persist.setMountPoint("/"));
    ArnItem  f("/ut/pstarc/f");
    QTRY_COMPARE_WITH_TIMEOUT( f.toString(), QString("first"), 3000);

    //// Archive: named, and with a time stamped name
    QVERIFY( persist.doArchive("named.db"));
    QVERIFY( QFile::exists( tmp.path() + "/archive/named.db"));
    QVERIFY( !persist.doArchive("named.db"));  // Exists, not overwritten
    QVERIFY( persist.doArchive());
    QStringList  arFiles = QDir( tmp.path() + "/archive").entryList( QStringList() << "persist_*.db");
    QCOMPARE( arFiles.size(), 1);

    ArnPersistSapi  req;
    QVERIFY( req.open());
    QStringList  texts;
    connect( &req, &ArnRpc::textReceived, this, [&texts]( const QString& t) { texts += t; });

    //// Load: a changed file is read again
    QVERIFY( writeFile( persistFile( tmp, "/ut/pstarc/f"), "second"));
    emit req.pv_load();
    QTRY_COMPARE_WITH_TIMEOUT( f.toString(), QString("second"), 3000);

    emit req.pv_test("utStr", 5);
    QTRY_VERIFY_WITH_TIMEOUT( !texts.isEmpty(), 3000);
    QCOMPARE( texts.last(), QString("sapiTest: str=utStr int=5"));
    ArnM::destroyLink("/ut/pstarc/");
}


//// Mandatory set for a folder (service api), a variant value: loaded at restart without open,
//// then mandatory cleared for the folder
void  UtPersist::testPersistMandatoryFolderRestart()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    {
        ArnPersist  persist;
        persist.setPersistDir( tmp.path() + "/files");
        QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
        QVERIFY( persist.setMountPoint("/"));
        ArnItem  a, p;
        a.setSaveMode();
        p.setSaveMode();
        QVERIFY( a.open("/ut/pstmf/a"));
        QVERIFY( p.open("/ut/pstmf/sub/p"));
        a = "va";
        p = QVariant( QPoint( 3, 4));  // Stored as variant text
        QVERIFY( persist.flush());
        QTest::qWait( 50);

        ArnPersistSapi  req;
        QVERIFY( req.open());
        QList<bool>  mandR;
        connect( &req, &ArnPersistSapi::rq_dbMandatoryR, this, [&mandR]( bool ok) { mandR += ok; });
        emit req.pv_dbMandatory("/ut/pstmf/", true);  // Folder: all below
        QTRY_COMPARE_WITH_TIMEOUT( mandR, QList<bool>() << true, 3000);
    }
    ArnM::destroyLink("/ut/pstmf/");
    QTRY_VERIFY_WITH_TIMEOUT( !ArnM::exist("/ut/pstmf/a"), 2000);

    //// Restart: mandatory values are loaded without any item opening them
    ArnPersist  persist2;
    persist2.setPersistDir( tmp.path() + "/files");
    QVERIFY( persist2.setupDataBase( tmp.path() + "/persist.db"));
    QVERIFY( persist2.setMountPoint("/"));
    QTRY_COMPARE_WITH_TIMEOUT( ArnM::valueString("/ut/pstmf/a"), QString("va"), 3000);
    QCOMPARE( ArnM::valueVariant("/ut/pstmf/sub/p").toPoint(), QPoint( 3, 4));

    ArnPersistSapi  req;
    QVERIFY( req.open());
    QList<bool>  mandR;
    QList<QStringList>  mandLsR;
    connect( &req, &ArnPersistSapi::rq_dbMandatoryR, this, [&mandR]( bool ok) { mandR += ok; });
    connect( &req, &ArnPersistSapi::rq_dbMandatoryLsR, this, [&mandLsR]( QStringList p) { mandLsR += p; });
    emit req.pv_dbMandatoryLs("/ut/pstmf/");
    QTRY_COMPARE_WITH_TIMEOUT( mandLsR.size(), 1, 3000);
    QCOMPARE( mandLsR.at(0).size(), 2);
    emit req.pv_dbMandatory("/ut/pstmf/", false);
    QTRY_COMPARE_WITH_TIMEOUT( mandR, QList<bool>() << true, 3000);
    emit req.pv_dbMandatoryLs("/ut/pstmf/");
    QTRY_COMPARE_WITH_TIMEOUT( mandLsR.size(), 2, 3000);
    QVERIFY( mandLsR.at(1).isEmpty());
    ArnM::destroyLink("/ut/pstmf/");
}


//// Service api rm of a folder removes all persist files below it, other files are kept
void  UtPersist::testPersistSapiRmFolder()
{
    QTemporaryDir  tmp;
    QVERIFY( tmp.isValid());
    QVERIFY( writeFile( persistFile( tmp, "/ut/pstrmf/d/a"), "1"));
    QVERIFY( writeFile( persistFile( tmp, "/ut/pstrmf/d/sub/b"), "2"));
    QVERIFY( writeFile( persistFile( tmp, "/ut/pstrmf/keep"), "3"));
    ArnPersist  persist;
    persist.setPersistDir( tmp.path() + "/files");
    QVERIFY( persist.setupDataBase( tmp.path() + "/persist.db"));
    QVERIFY( persist.setMountPoint("/"));

    ArnPersistSapi  req;
    QVERIFY( req.open());
    QList<bool>  rmR;
    connect( &req, &ArnPersistSapi::rq_rmR, this, [&rmR]( bool ok) { rmR += ok; });
    emit req.pv_rm("/ut/pstrmf/d/");
    QTRY_COMPARE_WITH_TIMEOUT( rmR, QList<bool>() << true, 3000);
    QVERIFY( !QFile::exists( persistFile( tmp, "/ut/pstrmf/d/a")));
    QVERIFY( !QFile::exists( persistFile( tmp, "/ut/pstrmf/d/sub/b")));
    QVERIFY( QFile::exists( persistFile( tmp, "/ut/pstrmf/keep")));
    ArnM::destroyLink("/ut/pstrmf/");
}


QObject*  newUtPersist()  { return new UtPersist; }

#include "UtPersist.moc"
