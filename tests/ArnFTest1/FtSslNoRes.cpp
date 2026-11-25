// ArnLib function tests: server without a usable SSL certificate (M7). The helper ArnFTestNoRes
// is built without the ArnLib resource, so there is no built-in certificate.

#include "../common/UtestCommon.hpp"
#include <ArnInc/Arn.hpp>
#include <QtTest>
#include <QMap>


class FtSslNoRes : public QObject
{
    Q_OBJECT

private slots:
    void  testNoBuiltInCert_data();
    void  testNoBuiltInCert();
};


void  FtSslNoRes::testNoBuiltInCert_data()
{
    typedef Arn::EncryptPolicy  P;
    QTest::addColumn<int>("srvPol");
    QTest::addColumn<int>("cliPol");
    QTest::addColumn<bool>("ownCert");
    QTest::addColumn<bool>("expConnected");
    QTest::addColumn<bool>("expEncrypted");
    QTest::newRow("bothPreferYes")  << int(P::PreferYes) << int(P::PreferYes) << false << true  << false;
    QTest::newRow("bothPreferNo")   << int(P::PreferNo)  << int(P::PreferNo)  << false << true  << false;
    QTest::newRow("srvYes-cliMust") << int(P::PreferYes) << int(P::MustHave)  << false << false << false;
    QTest::newRow("srvMust-cliYes") << int(P::MustHave)  << int(P::PreferYes) << false << false << false;
    QTest::newRow("ownCert")        << int(P::MustHave)  << int(P::PreferYes) << true  << true  << true;
}


//// M7: without a certificate the server refuses encryption cleanly (plain connection or deny code 5),
/// an own certificate still gives encryption
void  FtSslNoRes::testNoBuiltInCert()
{
    QFETCH( int, srvPol);  QFETCH( int, cliPol);  QFETCH( bool, ownCert);
    QFETCH( bool, expConnected);  QFETCH( bool, expEncrypted);
    QStringList  args;
    args << QString::number( srvPol) << QString::number( cliPol);
    if (ownCert)
        args << UT_CERTDIR "test.cert.pem" << UT_CERTDIR "test.key.pem";

    QMap<QString,int>  out;
    QString  err;
    int  exitCode = -1;
    UT_RUN_HELPER( FT_NORESPATH, args, out, err, exitCode);
    QCOMPARE( exitCode, 0);
    QCOMPARE( out.value("resMissing", -1), 1);  // Really built without the resource
    QCOMPARE( out.value("connected", -1), int( expConnected));
    QCOMPARE( out.value("encrypted", -1), int( expEncrypted));
    QCOMPARE( out.value("loginCode", -1), expConnected ? 0 : 5);  // 5 = encryption policy not satisfied
    if (ownCert)
        QCOMPARE( out.value("ownCertLoaded", -1), 1);
    else
        QCOMPARE( out.value("errNotFound", -1), 1);  // Logged once
}


QObject*  newFtSslNoRes()  { return new FtSslNoRes; }

#include "FtSslNoRes.moc"
