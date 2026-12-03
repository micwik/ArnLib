// Copyright (C) 2010-2026 Michael Wiklund.
// All rights reserved.
// Contact: arnlib@wiklunden.se
//
// This file is part of the ArnLib - Active Registry Network.
// Parts of ArnLib depend on Qt and/or other libraries that have their own
// licenses. Usage of these other libraries is subject to their respective
// license agreements.
//
// GNU Lesser General Public License Usage
// This file may be used under the terms of the GNU Lesser General Public
// License version 2.1 as published by the Free Software Foundation and
// appearing in the file LICENSE_LGPL.txt included in the packaging of this
// file. In addition, as a special exception, you may use the rights described
// in the Nokia Qt LGPL Exception version 1.1, included in the file
// LGPL_EXCEPTION.txt in this package.
//
// GNU General Public License Usage
// Alternatively, this file may be used under the terms of the GNU General Public
// License version 3.0 as published by the Free Software Foundation and appearing
// in the file LICENSE_GPL.txt included in the packaging of this file.
//
// Other Usage
// Alternatively, this file may be used in accordance with the terms and conditions
// contained in a signed written agreement between you and Michael Wiklund.
//
// This program is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
// PARTICULAR PURPOSE.  See the GNU Lesser General Public License for more details.
//

#include "ArnInc/ArnServer.hpp"
#include "private/ArnServer_p.hpp"
#include "ArnInc/ArnError.hpp"
#include "ArnInc/ArnM.hpp"
#include "ArnInc/ArnLib.hpp"
#include "ArnSync.hpp"
#include "ArnSyncLogin.hpp"
#include "ArnItemNet.hpp"
#include <QSslSocket>
#include <QSslCertificate>
#include <QSslKey>
#include <QFile>
#include <QHostInfo>
#include <QNetworkInterface>
#include <QHostAddress>
#include <QPair>
#include <QDebug>

using Arn::XStringMap;


ArnServerSession::ArnServerSession( QSslSocket* socket, ArnServer* arnServer)
    : QObject( arnServer)
{
    QHostAddress  remoteAddr = socket->peerAddress();
    // QHostAddress  localAddr  = socket->localAddress();
    // qDebug() << "ArnServerNetSync: remoteAddr=" << remoteAddr.toString()
    //          << " localAddr=" << localAddr.toString();

    _socket    = socket;
    _arnServer = arnServer;
    _socket->setParent( this);  // Session takes ownership of socket
    _arnNetSync = new ArnSync( _socket, false, this);
    _arnNetSync->setSessionHandler( this);
    _arnNetSync->setArnLogin( _arnServer->arnLogin());
    bool  isDemandLogin = _arnServer->isDemandLogin() && _arnServer->isDemandLoginNet( remoteAddr);
    _arnNetSync->setDemandLogin( isDemandLogin);
    _arnNetSync->setEncryptPolicy( _arnServer->encryptPolicy());
    // No login (noLoginNets) works as before, the security version minimum only guards login
    _arnNetSync->setSecurityVerMin( isDemandLogin ? _arnServer->securityVerMinUsed() : 1);
    _arnNetSync->setReceiveLineMax( _arnServer->receiveLineMax());
    _arnNetSync->setPipeQueueMax( _arnServer->pipeQueueMax());
    if (_arnServer->hasOwnCertificate())
        _arnNetSync->setSslCertificate( _arnServer->sslCertificate(), _arnServer->sslPrivateKey());
    // qDebug() << "ArnServerNetSync new session: remoteAddr=" << remoteAddr.toString()
    //          << "isDemandLoginNet=" << _arnServer->isDemandLoginNet( remoteAddr);
    _arnNetSync->start();

    foreach (const QString& path, _arnServer->freePaths()) {
        _arnNetSync->addFreePath( path);
    }
    _arnNetSync->setWhoIAm( _arnServer->whoIAm());

    _arnNetEar  = new ArnItemNetEar( this);
    _arnNetEar->open("/");  // MW: Optimize to only mountPoint:s ?

    connect( _arnNetSync, SIGNAL(stateChanged(int)), this, SLOT(doSyncStateChanged(int)));
    connect( _arnNetSync, SIGNAL(destroyed(QObject*)), this, SLOT(shutdown()));
    connect( _arnNetSync, SIGNAL(xcomDelete(QString)), this, SLOT(onCommandDelete(QString)));
    connect( _arnNetSync, SIGNAL(infoReceived(int)), this, SIGNAL(infoReceived(int)));
    connect( _arnNetSync, SIGNAL(loginCompleted()), this, SIGNAL(loginCompleted()));
    connect( _arnNetSync, SIGNAL(loginResult(QString,int)), this, SLOT(doLoginResult(QString,int)));
    connect( _arnNetSync, SIGNAL(messageReceived(int,QByteArray)),
             this, SIGNAL(messageReceived(int,QByteArray)));
    connect( _arnNetEar, SIGNAL(arnTreeDestroyed(QString,bool)),
             this, SLOT(doDestroyArnTree(QString,bool)));
}


void  ArnServerSession::shutdown()
{
    _arnNetSync = arnNullptr;  // Mark retired
    _arnNetEar->close();
    deleteLater();
}


void  ArnServerSession::doDestroyArnTree( const QString& path, bool isGlobal)
{
    Q_UNUSED(isGlobal)  // Destruction of tree on server will allways be global

    if (!_arnNetSync)  return;  // Retired

    _arnNetSync->sendDelete( path);
}


void  ArnServerSession::onCommandDelete( const QString& path)
{
    if (!_arnNetSync)  return;  // Retired

    // qDebug() << "ArnServerNetSync-delete: path=" << path;
    ArnM::destroyLink( path);
}


void  ArnServerSession::doSyncStateChanged( int state)
{
    if (!_arnNetSync)  return;  // Retired

    // qDebug() << "ArnServer sync state changed: state=" << state;
    ArnSync::State  syncState = ArnSync::State::fromInt( state);
    if (syncState == syncState.Normal) {
        // qDebug() << "ArnServer connected: remVer="
        //          << _arnNetSync->remoteVer(0) << _arnNetSync->remoteVer(1);
    }
}


void  ArnServerSession::doLoginResult( const QString& user, int result)
{
    emit loginResult( user, _socket->peerAddress(), result);
}


QSslSocket*  ArnServerSession::socket()  const
{
    return _socket;
}


Arn::XStringMap  ArnServerSession::remoteWhoIAm()  const
{
    if (!_arnNetSync)  return XStringMap();  // Retired

    return XStringMap( _arnNetSync->remoteWhoIAm());
}


QString  ArnServerSession::loginUserName()  const
{
    if (!_arnNetSync)  return QString();  // Retired

    return _arnNetSync->loginUserName();
}


Arn::Allow  ArnServerSession::getAllow()  const
{
    if (!_arnNetSync)  return Arn::Allow();  // Retired

    return _arnNetSync->getAllow();
}


void  ArnServerSession::sendMessage( int type, const QByteArray& data)
{
    if (!_arnNetSync)  return;  // Retired

    _arnNetSync->sendMessage( type, data);
}


bool  ArnServerSession::getTraffic( quint64& in, quint64& out)  const
{
    if (!_arnNetSync)  return false;  // Retired

    _arnNetSync->getTraffic( in, out);
    return true;
}



ArnServerPrivate::ArnServerPrivate( ArnServer::Type serverType)
{
    _tcpServerActive = false;
    _isDemandLogin   = false;
    _sslServer       = new ArnSslServer;
    _arnLogin        = new ArnSyncLogin;
    _newSession      = arnNullptr;
    _serverType      = serverType;
    _freePathTab    += Arn::fullPath( Arn::pathLocalSys + "Legal/");
    _encryptPol      = Arn::EncryptPolicy::PreferNo;
    _securityVerMin   = 1;
    _receiveLineMax   = Arn::receiveLineMaxDefault;
    _pipeQueueMax     = Arn::pipeQueueMaxDefault;
}


ArnServerPrivate::~ArnServerPrivate()
{
    delete _sslServer;
    delete _arnLogin;
}


ArnSslServer::ArnSslServer()
{
}


ArnSslServer::~ArnSslServer()
{
}


void  ArnSslServer::incomingConnection( ARNSOCKD socketDescriptor)
{
    QSslSocket*  socket = new QSslSocket;
    if (socket->setSocketDescriptor( socketDescriptor)) {
        addPendingConnection( socket);
    }
    else {
        delete socket;
    }
}


QSslSocket*  ArnSslServer::nextPendingSslConnection()
{
    QTcpSocket*  socket = QTcpServer::nextPendingConnection();
    if (!socket) {
        ArnM::errorLog( QString(tr("Server socket is null")), ArnError::Undef);
        return arnNullptr;
    }

    QSslSocket*  sslSocket = qobject_cast<QSslSocket*>( socket);
    if (!sslSocket) {
        ArnM::errorLog( QString(tr("Server socket is not ssl")), ArnError::Undef);
    }
    return sslSocket;
}



ArnServer::ArnServer( Type serverType, QObject *parent)
    : QObject( parent)
    , d_ptr( new ArnServerPrivate( serverType))
{
}


ArnServer::ArnServer( ArnServerPrivate& dd, QObject* parent)
    : QObject( parent)
    , d_ptr( &dd)
{
}


ArnServer::~ArnServer()
{
    delete d_ptr;
}


void  ArnServer::start( int port, QHostAddress listenAddr)
{
    Q_D(ArnServer);

    if (d->_tcpServerActive) {  // Only one start, there is no stop/restart
        ArnM::errorLog( QString(tr("Arn Server already started, port=")) + QString::number( this->port()),
                        ArnError::AlreadyOpen);
        return;
    }

    if (port < 0) {
        switch (d->_serverType) {
        case Type::NetSync:
            port = Arn::defaultTcpPort;
            break;
        default:
            ArnM::errorLog( QString(tr("Unknown Arn server Type: ")) + QString::number( d->_serverType),
                                ArnError::Undef);
            return;
        }
    }

    if (d->_sslServer->listen( listenAddr, port)) {
        d->_tcpServerActive = true;

        connect( d->_sslServer, SIGNAL(newConnection()), this, SLOT(tcpConnection()));
    }
    else {
        ArnM::errorLog( QString(tr("Failed start Arn Server Port: ")) + QString::number( port),
                        ArnError::ConnectionError);
    }
}


int  ArnServer::port()
{
    Q_D(ArnServer);

    return d->_sslServer->serverPort();
}


QHostAddress  ArnServer::listenAddress()
{
    Q_D(ArnServer);

    QHostAddress  addr = d->_sslServer->serverAddress();
    return addr;
}


void ArnServer::addAccess(const QString& userName, const QString& password, Arn::Allow allow)
{
    Q_D(ArnServer);

    d->_arnLogin->addAccess( userName, password, allow);
}


bool  ArnServer::isDemandLogin()  const
{
    Q_D(const ArnServer);

    return d->_isDemandLogin;
}


void  ArnServer::setDemandLogin( bool isDemandLogin)
{
    Q_D(ArnServer);

    d->_isDemandLogin = isDemandLogin;
}


void  ArnServer::setNoLoginNets( const QStringList& noLoginNets)
{
    Q_D(ArnServer);

    d->_noLoginNets = noLoginNets;

    foreach (const QString& noLoginNet, noLoginNets) {
        if ((noLoginNet == "localhost") || (noLoginNet == "localnet") || (noLoginNet == "any"))
            continue;
        if (QHostAddress::parseSubnet( noLoginNet).second < 0)
            ArnM::errorLog( QString(tr("noLoginNets entry not valid (ignored): ")) + noLoginNet,
                            ArnError::Warning);
    }
}


QStringList  ArnServer::noLoginNets()  const
{
    Q_D(const ArnServer);

    return d->_noLoginNets;
}


bool  ArnServer::isDemandLoginNet( const QHostAddress& remoteAddr)  const
{
    Q_D(const ArnServer);

    QHostAddress remoteAddrV6 = QHostAddress( remoteAddr.toIPv6Address());

    foreach (const QString& noLoginNet, d->_noLoginNets) {
        bool  chkLocalHost = noLoginNet == "localhost";
        if (chkLocalHost || (noLoginNet == "localnet")) {
            if ((remoteAddrV6 == QHostAddress( QHostAddress::LocalHostIPv6))
            ||  remoteAddrV6.isInSubnet( QHostAddress("::ffff:127.0.0.0"), 104))  // IPv4 127.0.0.0/8
                return false;  // Localhost, ok for both localhost & localnet

            foreach (QNetworkInterface  interface, QNetworkInterface::allInterfaces()) {
                QNetworkInterface::InterfaceFlags  flags = interface.flags();
                if (flags.testFlag( QNetworkInterface::IsPointToPoint)
                || flags.testFlag( QNetworkInterface::IsLoopBack))
                    continue;

                foreach (QNetworkAddressEntry  entry, interface.addressEntries()) {
                    QHostAddress entryIp = entry.ip();
                    QAbstractSocket::NetworkLayerProtocol  prot = entryIp.protocol();
                    if ((prot != QAbstractSocket::IPv4Protocol) && (prot != QAbstractSocket::IPv6Protocol))
                        continue;

                    QHostAddress entryIpV6 = QHostAddress( entryIp.toIPv6Address());
                    int prefixOffs = (prot == QAbstractSocket::IPv4Protocol) ? 96 : 0;
                    int prefixV6   = entry.prefixLength() + prefixOffs;

                    if (entry.prefixLength() < 0) {
                        // This is a bug in some Qt for android, windows ...  (Not linux)
                        prefixV6 = 24 + prefixOffs;
                        qWarning() << "Bad netmask: nif=" << interface.humanReadableName()
                                                          << ", asume prefixV6Len(=" << prefixV6;
                    }

                    if (entryIpV6 == remoteAddrV6)  // Address to this host ip, ok for both localhost & localnet
                        return false;

                    if (!chkLocalHost && remoteAddrV6.isInSubnet( entryIpV6, prefixV6))
                        return false;
                }
            }
        }
        else if (noLoginNet == "any") {
            return false;
        }
        else {
            QPair<QHostAddress, int> subnet = QHostAddress::parseSubnet( noLoginNet);
            QHostAddress subnetIpV6 = QHostAddress( subnet.first.toIPv6Address());
            int prefixOffs = (subnet.first.protocol() == QAbstractSocket::IPv4Protocol) ? 96 : 0;
            int prefixV6   = subnet.second + prefixOffs;
            if (remoteAddrV6.isInSubnet( subnetIpV6, prefixV6))
                return false;
        }
    }

    return true;
}


void  ArnServer::setEncryptPolicy( const Arn::EncryptPolicy& pol)
{
    Q_D(ArnServer);

    d->_encryptPol = pol;
}


Arn::EncryptPolicy  ArnServer::encryptPolicy()  const
{
    Q_D(const ArnServer);

    return d->_encryptPol;
}


void  ArnServer::setSecurityVerMin( int ver)
{
    Q_D(ArnServer);

    d->_securityVerMin = qBound( 1, ver, int(Arn::securityVerMax));
}


int  ArnServer::securityVerMin()  const
{
    Q_D(const ArnServer);

    return d->_securityVerMin;
}


void  ArnServer::setLoginKeyRounds( int rounds)
{
    Q_D(ArnServer);

    d->_arnLogin->setKeyRounds( rounds);
}


int  ArnServer::loginKeyRounds()  const
{
    Q_D(const ArnServer);

    return d->_arnLogin->keyRounds();
}


void  ArnServer::setReceiveLineMax( int size)
{
    Q_D(ArnServer);

    d->_receiveLineMax = qBound( Arn::receiveLineMaxPreLogin, size, Arn::receiveLineMaxLimit);
}


int  ArnServer::receiveLineMax()  const
{
    Q_D(const ArnServer);

    return d->_receiveLineMax;
}


void  ArnServer::setPipeQueueMax( int count)
{
    Q_D(ArnServer);

    d->_pipeQueueMax = qMax( 1, count);
}


int  ArnServer::pipeQueueMax()  const
{
    Q_D(const ArnServer);

    return d->_pipeQueueMax;
}


//// Security version minimum used by login sessions, own certificate demands version 2
int  ArnServer::securityVerMinUsed()  const
{
    Q_D(const ArnServer);

    int  ver = hasOwnCertificate() ? qMax( 2, d->_securityVerMin) : d->_securityVerMin;
    return qMin( ver, int(Arn::securityVerMax));
}


void  ArnServer::setSslCertificate( const QSslCertificate& cert, const QSslKey& key)
{
    Q_D(ArnServer);

    d->_sslCert = cert;
    d->_sslKey  = key;
}


bool  ArnServer::loadSslCertificate( const QString& certFile, const QString& keyFile)
{
    QFile  file( certFile);
    if (!file.open( QIODevice::ReadOnly)) {
        ArnM::errorLog( QString(tr("Can't open SSL certificate file: ")) + certFile, ArnError::NotFound);
        return false;
    }
    QSslCertificate  cert( file.readAll(), QSsl::Pem);
    file.close();
    if (cert.isNull()) {
        ArnM::errorLog( QString(tr("Not valid SSL certificate file: ")) + certFile, ArnError::Undef);
        return false;
    }

    file.setFileName( keyFile);
    if (!file.open( QIODevice::ReadOnly)) {
        ArnM::errorLog( QString(tr("Can't open SSL key file: ")) + keyFile, ArnError::NotFound);
        return false;
    }
    QByteArray  keyData = file.readAll();
    file.close();
    QSslKey  key( keyData, QSsl::Rsa, QSsl::Pem);
#if QT_VERSION >= 0x050000
    if (key.isNull())
        key = QSslKey( keyData, QSsl::Ec, QSsl::Pem);
#endif
    if (key.isNull())
        key = QSslKey( keyData, QSsl::Dsa, QSsl::Pem);
    if (key.isNull()) {
        ArnM::errorLog( QString(tr("Not valid SSL key file: ")) + keyFile, ArnError::Undef);
        return false;
    }

    setSslCertificate( cert, key);
    return true;
}


bool  ArnServer::hasOwnCertificate()  const
{
    Q_D(const ArnServer);

    return !d->_sslCert.isNull() && !d->_sslKey.isNull();
}


QSslCertificate  ArnServer::sslCertificate()  const
{
    Q_D(const ArnServer);

    return d->_sslCert;
}


QSslKey  ArnServer::sslPrivateKey()  const
{
    Q_D(const ArnServer);

    return d->_sslKey;
}


void  ArnServer::addFreePath( const QString& path)
{
    Q_D(ArnServer);

    if (!d->_freePathTab.contains( path))
        d->_freePathTab += path;
}


QStringList  ArnServer::freePaths()  const
{
    Q_D(const ArnServer);

    return d->_freePathTab;
}


ArnSyncLogin*  ArnServer::arnLogin()  const
{
    Q_D(const ArnServer);

    return d->_arnLogin;
}


ArnServerSession*  ArnServer::getSession()  const
{
    Q_D(const ArnServer);

    return d->_newSession;
}


QByteArray  ArnServer::whoIAm()  const
{
    Q_D(const ArnServer);

    return d->_whoIAm;
}


void  ArnServer::setWhoIAm( const Arn::XStringMap& whoIAmXsm)
{
    Q_D(ArnServer);

    d->_whoIAm = whoIAmXsm.toXString();
}


void  ArnServer::tcpConnection()
{
    Q_D(ArnServer);


    QSslSocket*  socket = d->_sslServer->nextPendingSslConnection();
    if (!socket) {  // Socket not ok
        return;
    }
    if (socket->peerPort() == 0) {  // Socket not connected ok
        socket->deleteLater();
        return;
    }

    switch (d->_serverType) {
    case Type::NetSync:
        d->_newSession = new ArnServerSession( socket, this);
        connect( d->_newSession, SIGNAL(loginResult(QString,QHostAddress,int)),
                 this, SIGNAL(loginResult(QString,QHostAddress,int)));
        emit newSession();
        d->_newSession = arnNullptr;
        break;
    }
}
