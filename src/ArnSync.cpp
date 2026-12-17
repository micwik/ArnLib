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

#include "ArnSync.hpp"
#include "ArnSyncLogin.hpp"
#include "ArnItemNet.hpp"
#include "ArnLink.hpp"
#include "ArnInc/ArnClient.hpp"
#include "ArnInc/ArnServer.hpp"
#include "ArnInc/ArnMonEvent.hpp"
#include "ArnInc/ArnEvent.hpp"
#include "ArnInc/Arn.hpp"
#include "ArnInc/ArnLib.hpp"
#include "ArnInc/ArnCompat.hpp"

#include <QSslSocket>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslCipher>
#include <QCryptographicHash>
#include <QFile>

#include <QString>
#include <QStringList>
#include <QDebug>
#include <limits.h>
#include <limits>

#define ARNSYNCVER  "5.1"

using Arn::XStringMap;


ArnSync::ArnSync( QSslSocket *socket, bool isClientSide, QObject *parent)
    : QObject( parent)
{
    _socket           = socket;  // Note: ArnSync does not own socket ...
    _sessionHandler   = arnNullptr;
    _toRemotePathCB   = &nullConvertPath;
    _arnLogin         = arnNullptr;
    _isClientSide     = isClientSide;
    _state            = State::Init;
    _isSending        = false;
    _isClosed         = isClientSide;  // Server start as not closed
    _queueNumCount    = 0;
    _queueNumDone     = 0;
    _isConnectStarted = !isClientSide;  // Server start as connection started
    _isConnected      = false;
    _isDemandLogin    = false;
    _isFreeSync       = false;
    _needEncrypted    = false;
    _remoteVer[0]     = 0;  // Mark not set
    _remoteVer[1]     = 0;
    _loginReqCode     = 0;
    _loginNextSeq     = 0;
    _loginSalt1       = 0;
    _loginSalt2       = 0;
    _loginOwnResult   = ArnServer::LoginResult::BadPassword;
    _loginKeyV2Rounds  = 0;
    _loginKeyRounds    = Arn::loginKeyRoundsDefault;
    _loginKeyRoundsMin = Arn::loginKeyRoundsDefault;
    _receiveLineMax    = Arn::receiveLineMaxDefault;
    _pipeQueueMax      = Arn::pipeQueueMaxDefault;
    _isPipeQueueOverflow = false;
    _isRemoteRegexWarned = false;
    _isPeerVerified   = false;
    _hasLocalCert     = false;
    _trafficIn        = 0;
    _trafficOut       = 0;
    _clientSyncMode   = Arn::ClientSyncMode::Invalid;
    _encryptPol       = Arn::EncryptPolicy::PreferNo;
    _remoteEncryptPol = Arn::EncryptPolicy::Refuse;  // Default legacy, encryption not available remote
    _securityVerMin       = 1;
    _remoteSecurityVerMin = 1;  // Default legacy
    _remoteSecurityVerMax = 1;  // Default legacy
    _useSecurityVer       = 1;
    _allow            = _isClientSide ? Arn::Allow::All : Arn::Allow::None;
    _remoteAllow      = Arn::Allow::None;
    _freePathTab     += Arn::fullPath( Arn::pathLocalSys + "Legal/");
    _dataRemain.clear();
    _dataScanPos = 0;
}


ArnSync::~ArnSync()
{
    qDeleteAll( _itemNetMap);
    qDeleteAll( _fluxRecPool);
    qDeleteAll( _fluxPipeQueue);
}


void  ArnSync::setArnLogin( ArnSyncLogin* arnLogin)
{
    _arnLogin = arnLogin;
}


//// Own server certificate instead of built-in, must be set before start()
void  ArnSync::setSslCertificate( const QSslCertificate& cert, const QSslKey& key)
{
    _localCert = cert;
    _localKey  = key;
}


namespace {
//// Built-in server certificate and key, loaded once from the ArnLib resource
struct BuiltInSsl
{
    QSslCertificate  cert;
    QSslKey  key;

    BuiltInSsl()
    {
        QString  fileBase = Arn::resourceArnLib + "ssl/";
        QFile  file( fileBase + "ArnLib.cert.pem");
        if (file.open( QIODevice::ReadOnly | QIODevice::Text))
            cert = QSslCertificate( file.readAll(), QSsl::Pem);
        file.close();
        file.setFileName( fileBase + "ArnLib.key.pem");
        if (file.open( QIODevice::ReadOnly | QIODevice::Text))
            key = QSslKey( file.readAll(), QSsl::Rsa, QSsl::Pem);
        file.close();

        if (cert.isNull() || key.isNull()) {
            ArnM::errorLog( QString(QObject::tr("SSL built-in certificate/key not available "
                                                "(resource missing?), encryption disabled")),
                            ArnError::NotFound);
        }
    }
};
}

static const BuiltInSsl&  builtInSsl()
{
    static const BuiltInSsl  builtIn;
    return builtIn;
}


void  ArnSync::start()
{
    QSslConfiguration sslConfiguration = _socket->sslConfiguration();
    sslConfiguration.setPeerVerifyMode( QSslSocket::VerifyNone);
    sslConfiguration.setProtocol( QSsl::AnyProtocol);  // Legacy, restricted by applySecurityVer()
    if (!_isClientSide) {  // Only the server presents a certificate
        QSslCertificate  cert = _localCert;
        QSslKey  key = _localKey;
        if (cert.isNull() || key.isNull()) {  // No own server certificate, use built-in
            cert = builtInSsl().cert;
            key  = builtInSsl().key;
        }
        _hasLocalCert = !cert.isNull() && !key.isNull();
        if (_hasLocalCert) {
            sslConfiguration.setLocalCertificate( cert);
            sslConfiguration.setPrivateKey( key);
        }
        else if (_encryptPol != Arn::EncryptPolicy::MustHave) {
            _encryptPol = Arn::EncryptPolicy::Refuse;  // Can't encrypt, peer gets a clean policy answer
        }
    }
    _socket->setSslConfiguration( sslConfiguration);

    // qDebug() << "sslLibraryBuildVersion: " << _socket->sslLibraryBuildVersionString();
    // qDebug() << "sslLibraryVersion: " << _socket->sslLibraryVersionString();

    connect( _socket, SIGNAL(encrypted()), this, SLOT(onEncrypted()));
    connect( _socket, SIGNAL(sslErrors(const QList<QSslError> &)), this, SLOT(onSslErrors(const QList<QSslError> &)));
#if 0
    // connect( _socket, &QSslSocket::encrypted, this, &ArnSync::onEncrypted);
    // connect( _socket, QOverload<const QList<QSslError> &>::of(&QSslSocket::sslErrors), this, &ArnSync::onSslErrors);
    connect( _socket, &QSslSocket::peerVerifyError, this, []( const QSslError& error) {
        qDebug() << "onPeerVerifyError: " << error.errorString();
    });
    connect( _socket, &QAbstractSocket::errorOccurred, this, []( QAbstractSocket::SocketError socketError) {
        qDebug() << "onErrorOccurred: error=" << int(socketError);
    });
#endif
    connect( _socket, SIGNAL(disconnected()), this, SLOT(disConnected()));
    connect( _socket, SIGNAL(readyRead()), this, SLOT(socketInput()));
    connect( _socket, SIGNAL(bytesWritten(qint64)), this, SLOT(sendNext()));
    connect( &_loginDelayTimer, SIGNAL(timeout()), this, SLOT(doLoginSeq0End()));

    if (_isClientSide) {
        _isConnected = false;
        _remoteAllow = Arn::Allow::All;  // No restrictions until known server permisions
    }
    else {
        _isConnected = true;
        if (_isDemandLogin) {
            _allow       = Arn::Allow::None;
            _remoteAllow = Arn::Allow::None;
        }
        else {
            _allow       = Arn::Allow::All;
            _remoteAllow = Arn::Allow::All;
            setState( State::Normal);
        }
    }
}


void  ArnSync::startNormalSync()
{
    if (_state == State::Normal)  return;  // Already in normal state (has done sync)

    _isFreeSync = false;

    // qDebug() << "StartNormalSync:";
    clearNonPipeQueues();

    /// All the existing netItems must be synced
    ArnItemNet*  itemNet;
    QByteArray  mode;
    QMapIterator<uint,ArnItemNet*>  i( _itemNetMap);
    while (i.hasNext()) {
        i.next();
        itemNet = i.value();

        itemNet->resetDirtyValue();
        itemNet->resetDirtyMode();

        _syncQueue.enqueue( itemNet);
        mode = itemNet->getModeString();
        // If non default mode that isn't already in modeQueue
        if (!mode.isEmpty()  &&  !itemNet->isDirtyMode()) {
            _modeQueue.enqueue( itemNet);
        }

        bool isMaster    = itemNet->isMaster();
        bool isNull      = itemNet->type() == Arn::DataType::Null;
        bool isIniMaster = false;
        bool isIniSlave  = false;

        switch (_clientSyncMode) {
        case Arn::ClientSyncMode::StdAutoMaster:
        {
            if (_remoteVer[0] < 3)
                break;
            isIniMaster = itemNet->localUpdateSinceStop() > 0;
            isIniSlave  = isMaster && isNull;
            break;
        }
        case Arn::ClientSyncMode::ImplicitMaster:
            if (!isMaster) {  // Already is Master
                if (itemNet->localUpdateCount() > 0) {
                    itemNet->setMaster();
                }
            }
            if (_remoteVer[0] < 3)
                break;
            isIniSlave = isMaster && isNull && itemNet->isSaveMode();
            break;
        case Arn::ClientSyncMode::ExplicitMaster:
            if (_remoteVer[0] < 3)
                break;
            isIniSlave = isMaster && isNull && itemNet->isSaveMode();
            break;
        default:
            break;
        }

        itemNet->setIniMaster( isIniMaster);
        itemNet->setIniSlave( isIniSlave);
        bool isMasterStart  = itemNet->isMasterAtStart();
        bool isValueBlocked = itemNet->isPipeMode() ||  // Dont Sync itemNet value to Pipe
                              itemNet->isFolder();
        if (isMasterStart && !isValueBlocked) {
            itemNet->resetEchoSeq();
            itemNet->setSyncFlux( true);
            itemValueUpdater( ArnLinkHandle::null(), arnNullptr, itemNet);  // Make client send the current value to server
        }
    }
    setState( State::Normal);

    sendNext();
}


//// Client side, sync the free paths while not logged in
void  ArnSync::startFreeSync()
{
    if (_isFreeSync || (_state != State::Login))  return;

    _isFreeSync = true;
    clearAllQueues();  // Can hold records for other paths, queued before the server permissions were known

    foreach (ArnItemNet* itemNet, _itemNetMap) {
        if (!isFreePath( (*_toRemotePathCB)( _sessionHandler, itemNet->path())))  continue;

        itemNet->resetDirtyValue();
        itemNet->resetDirtyMode();
        itemNet->setIniMaster( false);  // Can be set by an earlier connection, no value is sent now
        itemNet->setIniSlave( false);
        _syncQueue.enqueue( itemNet);
    }

    if (!_isSending)
        sendNext();
}


void  ArnSync::sendXSMap( const XStringMap& xsMap)
{
    send( xsMap.toXString());
}


void  ArnSync::send( const QByteArray& xString)
{
    if (!_isConnected) {
        return;
    }

    QByteArray  sendString;
    sendString += xString;
    if (Arn::debugRecInOut)  qDebug() << "Rec-Out: " << sendString;
    sendString += "\r\n";
    _socket->write( sendString);
    _trafficOut += uint( sendString.size());
}


void  ArnSync::sendNoSync( const QString& path)
{
    XStringMap xm;
    xm.add(ARNRECNAME, "nosync").add("path", path);

    // qDebug() << "ArnSync-nosync: path=" << path;
    sendXSMap( xm);
}


void  ArnSync::sendSetTree( const QString& path)
{
    if (!_remoteAllow.is( _allow.Write))  return;

    XStringMap xm;
    xm.add(ARNRECNAME, "set").add("path", path);

    // qDebug() << "ArnSync-set-tree: path=" << path;
    sendXSMap( xm);
}


void  ArnSync::sendDelete( const QString& path)
{
    if (!_remoteAllow.is( _allow.Delete))  return;

    XStringMap xm;
    xm.add(ARNRECNAME, "delete").add("path", path);

    // qDebug() << "ArnSync-delete: path=" << path;
    sendXSMap( xm);
}


void  ArnSync::sendInfo( int type, const QByteArray& data)
{
    _commandMap.clear();
    _commandMap.add(ARNRECNAME, "info").add("type", QByteArray::number( type));
    _commandMap.add("data", data);

    sendXSMap( _commandMap);
}


void  ArnSync::sendMessage( int type, const QByteArray& data)
{
    _commandMap.clear();
    _commandMap.add(ARNRECNAME, "message").add("type", QByteArray::number( type));
    _commandMap.add("data", data);

    sendXSMap( _commandMap);
}


void  ArnSync::sendLogin( int seq, const Arn::XStringMap& xsMap)
{
    XStringMap xm;
    xm.add(ARNRECNAME, "login").add("seq", QByteArray::number( seq));
    xm.add( xsMap);

    // qDebug() << "ArnSync-login: xs=" << xm.toXString();
    sendXSMap( xm);
}


void ArnSync::sendExit()
{
    XStringMap xm;
    xm.add(ARNRECNAME, "exit");

    sendXSMap( xm);
}


uint ArnSync::remoteVer(uint index)
{
    if (index >= 2)  return 0;  // Out of bound

    return _remoteVer[ index];
}


/// Common setup of ItemNet for both server and client
void  ArnSync::setupItemNet( ArnItemNet* itemNet, uint netId)
{
    itemNet->setNetId( netId);
    _itemNetMap.insert( netId, itemNet);

    itemNet->setEventHandler( this);

#if 0
    if (itemNet->path() == "/") {
        qDebug() << "ArnSync setupItemNet root: eventH=" << itemNet->eventHandler()
                 << " sessionH=" << itemNet->sessionHandler()
                 << " isMon=" << itemNet->isMonitor() << " netId=" << itemNet->netId()
                 << " itemNet=" << itemNet;
    }
#endif
}


void  ArnSync::itemValueUpdater( const ArnLinkHandle& handleData, const QByteArray* valueData, ArnItemNet* itemNet)
{
    if (!itemNet)  return;

    if (itemNet->isLeadValueUpdate())
        addToFluxQue( handleData, valueData, itemNet);
}


void  ArnSync::itemModeUpdater( ArnItemNet* itemNet)
{
    if (!itemNet)  return;

    if (itemNet->isLeadModeUpdate())
        addToModeQue( itemNet);
}


/// Client ...
ArnItemNet*  ArnSync::newNetItem( const QString& path,
                                  Arn::ObjectSyncMode syncMode, bool* isNewPtr)
{
    if (!_remoteAllow.isAny( _allow.ReadWrite)) {
        QString  remotePath = (*_toRemotePathCB)( _sessionHandler, path);
        if (!isFreePath( remotePath)) {
            ArnM::errorLog( QString(tr("Share ArnObject: path=")) +
                            path + " remoteAllow=" + _remoteAllow.toString() +
                            " (" + QString::number(_remoteAllow.toInt()) + ")",
                            ArnError::OpNotAllowed);
            return arnNullptr;
        }
    }

    ArnItemNet*  itemNet = new ArnItemNet( _sessionHandler);
    if (!itemNet->open( path)) {
        delete itemNet;
        return arnNullptr;
    }

    uint  netId = itemNet->linkId(); // Use clients linkId as netID for this Item
    if (_itemNetMap.contains( netId)) {  // Item is already synced by this client
        if (isNewPtr) {  // Allow duplicate ref, indicate this is not new
            delete itemNet;
            itemNet = _itemNetMap.value( netId, arnNullptr);
            itemNet->addSyncMode( syncMode, true);
            *isNewPtr = false;
            return itemNet;
        }
        else { // Not allow duplicate ref, return error;
            qDebug() << "Arn netSync Item already synced: path=" << itemNet->path();
            delete itemNet;
            return arnNullptr;
        }
    }
    if (isNewPtr)
        *isNewPtr = true;

    itemNet->addSyncMode( syncMode, true);
    setupItemNet( itemNet, netId);
    itemNet->setBlockEcho( true);    // Client gives no echo to avoid endless looping

    if (_isClosed)  return itemNet;

    _syncQueue.enqueue( itemNet);
    // qDebug() << "Sync EnQueue: id=" << itemNet->netId() << " path=" << itemNet->path();

    if (!_isSending)
        sendNext();

    return itemNet;
}


void  ArnSync::setClientSyncMode( Arn::ClientSyncMode clientSyncMode)
{
    _clientSyncMode = clientSyncMode;
}


Arn::EncryptPolicy  ArnSync::encryptPolicy()  const
{
    return _encryptPol;
}


void ArnSync::setEncryptPolicy( const Arn::EncryptPolicy& pol)
{
    _encryptPol    = pol;
    _needEncrypted = _encryptPol == Arn::EncryptPolicy::MustHave;
}


int  ArnSync::securityVerMin()  const
{
    return _securityVerMin;
}


void  ArnSync::setSecurityVerMin( int ver)
{
    _securityVerMin = qBound( 1, ver, int(Arn::securityVerMax));
}


int  ArnSync::loginKeyRoundsMin()  const
{
    return _loginKeyRoundsMin;
}


void  ArnSync::setLoginKeyRoundsMin( int rounds)
{
    _loginKeyRoundsMin = qBound( 1, rounds, Arn::loginKeyRoundsMax);
}


int  ArnSync::receiveLineMax()  const
{
    return _receiveLineMax;
}


void  ArnSync::setReceiveLineMax( int size)
{
    _receiveLineMax = qBound( Arn::receiveLineMaxPreLogin, size, Arn::receiveLineMaxLimit);
}


int  ArnSync::pipeQueueMax()  const
{
    return _pipeQueueMax;
}


void  ArnSync::setPipeQueueMax( int count)
{
    _pipeQueueMax = qMax( 1, count);
}


//// Check that an anti congest regexp from the peer can't take excessive time to match
/// Refused: too long, quantified group containing a quantifier or alternation (e.g. "(a+)+",
/// "(a|aa)*"), backreference, more than 2 unbounded quantifiers or not valid.
bool  ArnSync::isRemoteRegexSafe( const QByteArray& pattern)
{
    if (pattern.size() > Arn::remoteRegexMaxLen)  return false;

    QList<bool>  groupHasRep;  // Stack of open groups, true if group contains quantifier or '|'
    bool  isLastGroupEnd  = false;
    bool  lastGroupHasRep = false;
    int  unboundedCount = 0;
    int  n = pattern.size();
    for (int i = 0; i < n; ++i) {
        char  c = pattern.at( i);
        bool  isGroupEnd = false;
        bool  isQuant    = false;
        bool  isUnbound  = false;
        switch (c) {
        case '\\':
            if (i + 1 < n) {
                char  e = pattern.at( i + 1);
                if ((e >= '1') && (e <= '9'))  return false;  // Backreference
                ++i;
            }
            break;
        case '[':  // Character class, skip to its end
            ++i;
            if ((i < n) && (pattern.at( i) == '^'))  ++i;
            if ((i < n) && (pattern.at( i) == ']'))  ++i;  // Leading ']' is literal
            while ((i < n) && (pattern.at( i) != ']')) {
                if (pattern.at( i) == '\\')  ++i;
                ++i;
            }
            if (i >= n)  return false;  // Not terminated
            break;
        case '(':
            groupHasRep += false;
            if ((i + 1 < n) && (pattern.at( i + 1) == '?'))  ++i;  // Group modifier, not quantifier
            break;
        case ')':
            if (groupHasRep.isEmpty())  return false;
            lastGroupHasRep = groupHasRep.takeLast();
            if (lastGroupHasRep && !groupHasRep.isEmpty())
                groupHasRep.last() = true;  // Inner repetition is also in the parent group
            isGroupEnd = true;
            break;
        case '|':
            if (!groupHasRep.isEmpty())
                groupHasRep.last() = true;
            break;
        case '*':
        case '+':
            isQuant   = true;
            isUnbound = true;
            break;
        case '?':
            isQuant = true;
            break;
        case '{': {
            int  end = pattern.indexOf('}', i);
            if (end < 0)  break;  // Literal '{'
            QByteArray  q = pattern.mid( i + 1, end - i - 1);
            int  comma = q.indexOf(',');
            QByteArray  minTxt = (comma < 0) ? q : q.left( comma);
            QByteArray  maxTxt = (comma < 0) ? QByteArray() : q.mid( comma + 1);
            bool  isOkMin = false;
            bool  isOkMax = maxTxt.isEmpty();
            minTxt.toInt( &isOkMin);
            if (!isOkMax)  maxTxt.toInt( &isOkMax);
            if (!isOkMin || !isOkMax)  break;  // Not a quantifier, literal '{'
            isQuant   = true;
            isUnbound = (comma >= 0) && maxTxt.isEmpty();
            i = end;
            break;
        }
        default:;
        }
        if (isQuant) {
            if (isLastGroupEnd && lastGroupHasRep)  return false;  // Nested repetition
            if (isUnbound && (++unboundedCount > 2))  return false;
            if (!groupHasRep.isEmpty())
                groupHasRep.last() = true;
            if ((i + 1 < n) && ((pattern.at( i + 1) == '?') || (pattern.at( i + 1) == '+')))
                ++i;  // Lazy or possessive modifier
        }
        isLastGroupEnd = isGroupEnd;
    }
    if (!groupHasRep.isEmpty())  return false;  // Not closed group

    return ARN_RegExp( QString::fromUtf8( pattern.constData(), pattern.size())).isValid();
}


int  ArnSync::securityVer()  const
{
    return _useSecurityVer;
}


//// True when logged in with security version 2 to a server with own (not built-in) certificate
bool  ArnSync::isPeerVerified()  const
{
    return _isPeerVerified;
}


void  ArnSync::setSessionHandler( void* sessionHandler)
{
    _sessionHandler = sessionHandler;
}


void  ArnSync::setToRemotePathCB( ArnSync::ConVertPathCB toRemotePathCB)
{
    _toRemotePathCB = toRemotePathCB;
}


QString ArnSync::nullConvertPath(void* context, const QString& path)
{
    Q_UNUSED(context)

    return path;
}


void  ArnSync::setWhoIAm( const QByteArray& whoIAm)
{
    _whoIAm = whoIAm;
}


QByteArray  ArnSync::remoteWhoIAm()  const
{
    return _remoteWhoIAm;
}


QString  ArnSync::loginUserName()  const
{
    return _loginUserName;
}


Arn::Allow  ArnSync::getAllow()  const
{
    return _allow;
}


void  ArnSync::close()
{
    // qDebug() << "close:";
    _isConnectStarted = false;

    if (_isClosed)  return;

    _isClosed = true;
    if (!_isSending)
        sendNext();
    if (!_isConnected)
        clearAllQueues();
}


void  ArnSync::closeFinal()
{
    // qDebug() << "closeFinal:";
    sendExit();
    _socket->disconnectFromHost();
    _isConnected = false;
}


void  ArnSync::clearNonPipeQueues()
{
    _syncQueue.clear();
    _modeQueue.clear();
    _fluxItemQueue.clear();
}


void  ArnSync::clearAllQueues()
{
    clearNonPipeQueues();
    //// Clear pipe queue
    _fluxRecPool += _fluxPipeQueue;
    _fluxPipeQueue.clear();
    _isPipeQueueOverflow = false;
}


void  ArnSync::setRemoteVerOnce( const QByteArray& remVer)
{
    if (_remoteVer[0] != 0)  return;  // Already set
    if (remVer.isEmpty())  return;

    _remoteVer[1] = 0;  // Default
    QList<QByteArray>  remVerParts = remVer.split('.');
    int  partsNum = qMin( remVerParts.size(), 2);
    for (int i = 0; i < partsNum; ++i) {
        _remoteVer[i] = remVerParts.at(i).toUInt();
    }

    XStringMap::Options  xop;
    if (_remoteVer[0] >= 4) {
        xop = xop.NullTilde | xop.RepeatLen | xop.Frame;
    }
    _commandMap.setOptions( xop);
    _replyMap.setOptions( xop);
    _syncMap.setOptions( xop);
}


void  ArnSync::setState( ArnSync::State state)
{
    if (state == _state)  return;  // State already set

    _state = state;
    emit stateChanged( _state);
}


bool  ArnSync::isFreePath( const QString& path)  const
{
    foreach (const QString& freePath, _freePathTab) {
        if (path.startsWith( freePath))  return true;
    }
    return false;
}


int  ArnSync::checkEncryptPolicy()  const
{
    if ((_encryptPol == Arn::EncryptPolicy::MustHave) && (_remoteEncryptPol == Arn::EncryptPolicy::Refuse))
        return -1;  // Encryption disagree
    if ((_encryptPol == Arn::EncryptPolicy::Refuse) && (_remoteEncryptPol == Arn::EncryptPolicy::MustHave))
        return -1;  // Encryption disagree
    if ((_encryptPol == Arn::EncryptPolicy::MustHave) || (_remoteEncryptPol == Arn::EncryptPolicy::MustHave))
        return 1;   // Use encryption
    if ((_encryptPol == Arn::EncryptPolicy::PreferYes) && (_remoteEncryptPol == Arn::EncryptPolicy::PreferYes))
        return 1;  // Use encryption

    return 0;  // Not use encryption
}


//// Get remote security versions, legacy remote don't send them and defaults to version 1.
//// The used version is the highest version supported by both sides.
void  ArnSync::setRemoteSecurityVer( const XStringMap& xmIn)
{
    _remoteSecurityVerMin = qMax( 1, xmIn.value("securityVerMin", "1").toInt());
    _remoteSecurityVerMax = qMax( 1, xmIn.value("securityVerMax", "1").toInt());
    _useSecurityVer       = qMin( int(Arn::securityVerMax), _remoteSecurityVerMax);
}


void  ArnSync::addSecurityVer( XStringMap& xmOut)  const
{
    xmOut.addNum("securityVerMin", _securityVerMin);
    xmOut.addNum("securityVerMax", int(Arn::securityVerMax));
}


//// True if the used security version is accepted by both sides
bool  ArnSync::isSecurityVerOk()  const
{
    return (_useSecurityVer >= _securityVerMin) && (_useSecurityVer >= _remoteSecurityVerMin);
}


//// Restrict the ssl configuration to the used security version, must be done before handshake
bool  ArnSync::applySecurityVer()
{
    QSslConfiguration  sslConfiguration = _socket->sslConfiguration();
    if (_useSecurityVer < 2) {  // Legacy, no restrictions (socket can be reused from a restricted session)
        sslConfiguration.setProtocol( QSsl::AnyProtocol);
        sslConfiguration.setCiphers( QSslConfiguration::defaultConfiguration().ciphers());
        _socket->setSslConfiguration( sslConfiguration);
        return true;
    }

#if QT_VERSION >= 0x050500
    sslConfiguration.setProtocol( QSsl::TlsV1_2OrLater);

    QList<QSslCipher>  ciphers;
    foreach (const QSslCipher& cipher, QSslConfiguration::supportedCiphers()) {
        QString  kx = cipher.keyExchangeMethod();
        bool  isPfs = (kx == "ECDH") || (kx == "DH");  // Ephemeral key exchange gives forward secrecy
# if QT_VERSION >= 0x050C00
        isPfs = isPfs || (cipher.protocol() == QSsl::TlsV1_3);  // TLS 1.3 always forward secrecy
# endif
        if (isPfs && (cipher.authenticationMethod() != "None"))
            ciphers += cipher;
    }
    if (ciphers.isEmpty()) {
        ArnM::errorLog( QString(tr("No ssl ciphers available for security version ")) +
                        QString::number( _useSecurityVer), ArnError::NeedEncrypted);
        return false;
    }
    sslConfiguration.setCiphers( ciphers);
    _socket->setSslConfiguration( sslConfiguration);
    return true;
#else
    ArnM::errorLog( QString(tr("Security version not supported: ")) + QString::number( _useSecurityVer),
                    ArnError::NeedEncrypted);
    return false;
#endif
}


//// Check that the established ssl session satisfies the used security version
bool  ArnSync::checkEncryptedSession()  const
{
    if (_useSecurityVer < 2)  return true;  // Legacy, no restrictions

#if QT_VERSION >= 0x050500
    QSsl::SslProtocol  prot = _socket->sessionProtocol();
# if QT_VERSION >= 0x050C00
    if (prot == QSsl::TlsV1_3)  return true;  // TLS 1.3 always forward secrecy
# endif
    if (prot != QSsl::TlsV1_2)  return false;

    QString  kx = _socket->sessionCipher().keyExchangeMethod();
    return (kx == "ECDH") || (kx == "DH");
#else
    return false;
#endif
}


//// Fingerprint of the built-in certificate, used to tell if server has own certificate
static QByteArray  builtInCertFingerprint()
{
    static QByteArray  fp;
#if QT_VERSION >= 0x050500
    if (fp.isEmpty() && !builtInSsl().cert.isNull())
        fp = builtInSsl().cert.digest( QCryptographicHash::Sha256).toHex();
#endif
    return fp;
}


//// Fingerprint of the server certificate as seen from this side, empty if not encrypted
QByteArray  ArnSync::certFingerprint()  const
{
#if QT_VERSION >= 0x050500
    if (!_socket->isEncrypted())  return QByteArray();

    QSslCertificate  cert = _isClientSide ? _socket->peerCertificate() : _socket->localCertificate();
    return cert.digest( QCryptographicHash::Sha256).toHex();
#else
    return QByteArray();
#endif
}


//// Add own login proof. Security version 2 binds the proof to the connection (certificate)
void  ArnSync::addProofSet( XStringMap& xsm, const QString& pwHash, const QByteArray& keyV2,
                            uint saltOwn, uint saltPeer)  const
{
    if (_useSecurityVer >= 2) {
        QByteArray  dir = _isClientSide ? "C" : "S";
        QByteArray  fp  = certFingerprint();
        xsm.add("pass",   ArnSyncLogin::pwHashXchg2( dir, saltOwn, saltPeer, keyV2));
        xsm.add("passCh", ArnSyncLogin::pwHashXchg2( dir + "B", saltOwn, saltPeer, keyV2, fp));
        xsm.add("fp", fp);
    }
    else {  // Legacy
        xsm.add("pass", ArnSyncLogin::pwHashXchg( saltOwn, saltPeer, pwHash));
    }
}


//// Verify remote login proof, same logic for both sides. Returns ArnServer::LoginResult
//// Attack: Remote knows password, but the connection or negotiation differs (man in the middle)
int  ArnSync::verifyPeer( const XStringMap& xsm, const QString& pwHash, const QByteArray& keyV2,
                         uint saltPeer, uint saltOwn)  const
{
    QByteArray  pass = xsm.value("pass");
    if (pass.isEmpty())  return ArnServer::LoginResult::BadPassword;

    if (xsm.indexOf("passCh") >= 0) {  // Remote use security version 2 login
#if QT_VERSION >= 0x050500
        QByteArray  dir = _isClientSide ? "S" : "C";
        if (!ArnSyncLogin::isEqualProof( pass, ArnSyncLogin::pwHashXchg2( dir, saltPeer, saltOwn, keyV2)))
            return ArnServer::LoginResult::BadPassword;

        QByteArray  fp = xsm.value("fp");
        if (!ArnSyncLogin::isEqualProof( xsm.value("passCh"),
                                         ArnSyncLogin::pwHashXchg2( dir + "B", saltPeer, saltOwn, keyV2, fp)))
            return ArnServer::LoginResult::Attack;  // Fingerprint changed on the way
        if (fp != certFingerprint())
            return ArnServer::LoginResult::Attack;  // Not the same connection
        if (_useSecurityVer < 2)
            return ArnServer::LoginResult::Attack;  // Negotiated version changed on the way
        return ArnServer::LoginResult::Ok;
#else
        return ArnServer::LoginResult::BadPassword;  // Not supported
#endif
    }

    //// Legacy login proof
    if (!ArnSyncLogin::isEqualProof( pass, ArnSyncLogin::pwHashXchg( saltPeer, saltOwn, pwHash)))
        return ArnServer::LoginResult::BadPassword;
    if (_useSecurityVer >= 2)
        return ArnServer::LoginResult::Attack;  // Negotiated version changed on the way
    return ArnServer::LoginResult::Ok;
}


void  ArnSync::logAttack( const QByteArray& fpRemote)
{
    QString  addr = _socket->peerAddress().toString();
    ArnM::errorLog( QString(tr("Detected by %1: user=%2 addr=%3 fpRemote=%4 fpLocal=%5"))
                    .arg( _isClientSide ? "client" : "server", _loginUserName, addr,
                          QString::fromLatin1( fpRemote), QString::fromLatin1( certFingerprint())),
                    ArnError::MitmDetected, _sessionHandler);
}


void  ArnSync::socketInput()
{
    _dataReadBuf.resize( int(_socket->bytesAvailable()));
    int nbytes = int(_socket->read( _dataReadBuf.data(), qint64(_dataReadBuf.size())));
    if (nbytes <= 0)  return; // No bytes / error
    if (_isClosed)  return;

    _dataReadBuf.resize( nbytes);
    _dataRemain += _dataReadBuf;
    _trafficIn  += uint( nbytes);

    QByteArray  xString;
    int pos;
    while ((pos = _dataRemain.indexOf('\n', _dataScanPos)) >= 0) {
        _dataScanPos = 0;
        if (pos > receiveLineLimit()) {
            receiveLineTooLong( pos);
            return;
        }
        // Set xString to string before \n
        xString.resize(0);
        xString.append( _dataRemain.constData(), pos);
        _dataRemain.remove(0, pos + 1);     // Set remain to string after \n

        xString.replace('\r', "");         // Remove any \r
        _commandMap.fromXString( xString); // Load command Map
        _replyMap.clear();                  // Reset reply Map

        if (Arn::debugRecInOut)  qDebug() << "Rec-in: " << xString;
        doCommands();

        if (_replyMap.size()) {
            sendXSMap( _replyMap);
            // _replySendingCount++;
            // cout << "REPLY: |" << _replyMap.toXString() << "|" << endl;
        }
    }
    _dataScanPos = _dataRemain.size();  // No \n in remain, next search starts after it
    if (_dataScanPos > receiveLineLimit())
        receiveLineTooLong( _dataScanPos);
}


int  ArnSync::receiveLineLimit()  const
{
    return (_state == State::Normal) ? _receiveLineMax : Arn::receiveLineMaxPreLogin;
}


void  ArnSync::receiveLineTooLong( int size)
{
    ArnM::errorLog( QString(tr("size=%1 limit=%2 addr=%3"))
                    .arg( size).arg( receiveLineLimit()).arg( _socket->peerAddress().toString()),
                    ArnError::RecTooLong, _sessionHandler);
    _dataRemain.clear();
    _dataScanPos = 0;
    _socket->abort();
}


void  ArnSync::doCommands()
{
    uint stat = ArnError::Ok;
    QByteArray command = _commandMap.value(0);

    if (_needEncrypted && !_socket->isEncrypted()) {
        if ((command != "ver") && (command != "Rver") && (command != "info") && (command != "Rinfo")
        &&  (command != "exit")) {
            stat = ArnError::NeedEncrypted;
        }
    }

    if (stat == ArnError::Ok) {
        /// Received commands
        if (command == "flux") {
            stat = doCommandFlux();
        }
        else if (command == "atomop") {
            stat = doCommandAtomOp();
        }
        else if (command == "event") {
            stat = doCommandEvent();
        }
        else if (command == "get") {
            stat = doCommandGet();
        }
        else if (command == "set") {
            stat = doCommandSet();
        }
        else if (command == "sync") {
            stat = doCommandSync();
        }
        else if (command == "mode") {
            stat = doCommandMode();
        }
        else if (command == "nosync") {
            stat = doCommandNoSync();
        }
        else if (command == "destroy") {  // Legacy: Obsolete, will be phased out
            stat = doCommandDelete();
        }
        else if (command == "delete") {
            stat = doCommandDelete();
        }
        else if (command == "message") {
            stat = doCommandMessage();
        }
        else if (command == "ls") {
            stat = doCommandLs();
        }
        else if (command == "info") {
            stat = doCommandInfo();
        }
        else if (command == "Rinfo") {
            stat = doCommandRInfo();
        }
        else if (command == "ver") {
            stat = doCommandVer();
        }
        else if (command == "Rver") {
            stat = doCommandRVer();
        }
        else if (command == "login") {
            stat = doCommandLogin();
        }
        else if (command == "exit") {
            _socket->disconnectFromHost();
        }
        /// Error for Server or Client
        else if (command == "err") {
            qDebug() << "REC-ERR: |" << _commandMap.toXString() << "|";
        }
        else if (command.startsWith('R'));  // No error on unhandled R-commands
        else {
            stat = ArnError::RecUnknown;
            _replyMap.add(ARNRECNAME, "err");
            _replyMap.add("data", QByteArray("Unknown record:") + command);
        }

        if (command.startsWith('R') || (command == "err")) {  // Forward all R-commands and errors
            emit replyRecord( _commandMap);
        }
    }

    if ((_replyMap.size() == 0) && (stat != ArnError::Ok)) {
        _replyMap.add(ARNRECNAME, "err");
        _replyMap.add("data", QByteArray("record:") + command +
                      " errTxt:" + ArnError::txt().getTxt( int( stat)));
    }

    if (_replyMap.size()) {
        _replyMap.add("stat", QByteArray::number( stat));
    }
}


void  ArnSync::startLogin()
{
    //// Client side
    _loginSalt1 = Arn::rand();
    XStringMap  xsm;
    xsm.addNum("demand", _isDemandLogin).addNum("salt1", _loginSalt1);
    sendLogin( 0, xsm);
    _loginNextSeq = 1;
}


void  ArnSync::loginToArn( const QString& userName, const QString& passwordHash, Arn::Allow allow)
{
    //// Client side
    _loginUserName = userName;
    _loginPwHash   = passwordHash;
    _loginKeyV2.clear();  // New credentials, new key when needed
    _allow         = allow;

    loginToArn();
}


void  ArnSync::loginToArn()
{
    //// Client side
    if (_loginUserName.isEmpty()) {  // No login wanted, only use the free paths
        startFreeSync();
        return;
    }
    if (_loginNextSeq != -2)  return;  // Not in correct seq to perform this login step

    _isFreeSync = false;  // Normal sync when login is ok

    if (_useSecurityVer >= 2)
        ensureLoginKeyV2();
    XStringMap  xsm;
    xsm.add("user", _loginUserName);
    addProofSet( xsm, _loginPwHash, _loginKeyV2, _loginSalt1, _loginSalt2);
    sendLogin( 2, xsm);
    _loginNextSeq = 3;
}


//// Client side, the stretched key is computed once per credentials (kept at retry and reconnect)
void  ArnSync::ensureLoginKeyV2()
{
    if (_loginKeyV2.isEmpty() || (_loginKeyV2Rounds != _loginKeyRounds)) {
        _loginKeyV2       = ArnSyncLogin::pwKeyV2( _loginUserName, _loginPwHash, _loginKeyRounds);
        _loginKeyV2Rounds = _loginKeyRounds;
    }
}


void  ArnSync::doLoginSeq0End()
{
    //// Server side
    _loginDelayTimer.stop();

    if (!_loginAddrKey.isEmpty()) {  // Login delay per client address
        int  waitMs = _arnLogin->loginWaitMs( _loginAddrKey);
        if (waitMs > 0) {  // Slot taken by another session from same address
            _loginDelayTimer.start( waitMs);
            return;
        }
        _arnLogin->takeLoginSlot( _loginAddrKey);
    }

    _loginSalt2 = Arn::rand();
    _loginKeyRounds = _arnLogin ? _arnLogin->keyRounds() : Arn::loginKeyRoundsDefault;
    XStringMap  xsm;
    xsm.add("demand", QByteArray::number( _isDemandLogin));
    xsm.add("salt2", QByteArray::number( _loginSalt2));
    if (_useSecurityVer >= 2)
        xsm.addNum("rounds", _loginKeyRounds);  // Key stretching rounds for the login
    sendLogin( 1, xsm);
    _loginNextSeq = 2;
}


uint  ArnSync::doCommandLogin()
{
    if (_isClientSide && (_state != State::Login)) {
        return ArnError::LoginBad;  // Not acceptable command when client is not logging in
    }

    int  seq =_commandMap.value("seq").toInt();
    if (seq && (seq != _loginNextSeq))  return ArnError::LoginBad;

    switch (seq) {
    case 0:
    {
        if (_isClientSide)  return ArnError::LoginBad;

        //// Server side
        _loginSalt1 = _commandMap.value("salt1").toUInt();
        // Failed logins from same client address delay further logins, also in other sessions.
        // Not used when login is not demanded (noLoginNets)
        _loginAddrKey = (_arnLogin && _isDemandLogin)
                      ? ArnSyncLogin::addrKey( _socket->peerAddress()) : QString();
        int  waitMs = _loginAddrKey.isEmpty() ? 0 : _arnLogin->loginWaitMs( _loginAddrKey);
        if (_loginNextSeq != 0)  // Login retry
            waitMs = qMax( waitMs, 2000);
        if (waitMs > 0) {
            _loginNextSeq = -1;  // Temporary invalid seq while loginDelay
            _loginDelayTimer.start( waitMs);  // Delayed doLoginSeq0End()
        }
        else {  // First login try without earlier failures
            doLoginSeq0End();  // Continue imediately
        }
        break;
    }
    case 1:
    {
        if (!_isClientSide)  return ArnError::LoginBad;

        //// Client side
        _loginSalt2 = _commandMap.value("salt2").toUInt();
        _loginKeyRounds = ((_useSecurityVer >= 2) && (_commandMap.indexOf("rounds") >= 0))
                        ? _commandMap.value("rounds").toInt()
                        : Arn::loginKeyRoundsDefault;  // Not used by security version 1, ignore any given
        bool  isRemoteDemandLogin = _commandMap.value("demand").toUInt() != 0;
        bool  isRoundsOk = (_useSecurityVer < 2)
                        || ((_loginKeyRounds >= _loginKeyRoundsMin) && (_loginKeyRounds <= Arn::loginKeyRoundsMax));
        if ((_isDemandLogin || isRemoteDemandLogin) && !isSecurityVerOk()) {
            _loginNextSeq = -1;  // No login with this security version, free paths still usable
            _remoteAllow = Arn::Allow::None;
            emit loginRequired(5);  // Client deny, security version not satisfied
        }
        else if ((_isDemandLogin || isRemoteDemandLogin) && !isRoundsOk) {
            _loginNextSeq = -1;  // No login with these key rounds, free paths still usable
            _remoteAllow = Arn::Allow::None;
            ArnM::errorLog( QString(tr("Login key rounds=%1 not accepted, min=%2 max=%3"))
                            .arg( _loginKeyRounds).arg( _loginKeyRoundsMin).arg( Arn::loginKeyRoundsMax),
                            ArnError::SecurityVerRefused, _sessionHandler);
            emit loginRequired(5);  // Client deny, security not satisfied
        }
        else if (_isDemandLogin || isRemoteDemandLogin) {
            _loginNextSeq = -2;  // Temporary invalid seq while login is handled by application
            _remoteAllow = Arn::Allow::None;
            emit loginRequired( _loginReqCode);
        }
        else {  // Login not needed
            _remoteAllow = Arn::Allow::All;
            startNormalSync();
            _loginNextSeq = -1;
        }
        break;
    }
    case 2:
    {
        if (_isClientSide)  return ArnError::LoginBad;

        //// Server side
        if (!_arnLogin)  return ArnError::LoginBad;
        QByteArray  userClient    = _commandMap.value("user");
        _loginUserName = QString::fromUtf8( userClient.constData(), userClient.size());

        int stat = 0;
        _allow = Arn::Allow::None;  // Deafult no access
        _loginOwnResult = ArnServer::LoginResult::BadPassword;
        const ArnSyncLogin::AccessSlot*  accSlot = _arnLogin->findAccess( userClient);
        QByteArray  keyV2;  // Only computed for a known user when version 2 is used by any side
        if (accSlot) {
            if ((_useSecurityVer >= 2) || (_commandMap.indexOf("passCh") >= 0))
                keyV2 = _arnLogin->accessKeyV2( accSlot->userName, _loginKeyRounds);
            _loginOwnResult = verifyPeer( _commandMap, accSlot->pwHash, keyV2, _loginSalt1, _loginSalt2);
        }
        if (_loginOwnResult == ArnServer::LoginResult::Attack) {
            stat = 2;  // Client knows password, but not same connection
            logAttack( _commandMap.value("fp"));
            if (!_loginAddrKey.isEmpty())  _arnLogin->loginFailed( _loginAddrKey);
            emit loginResult( _loginUserName, ArnServer::LoginResult::Attack);
        }
        else if (!isSecurityVerOk()) {  // Login not accepted with this security version
            _allow = Arn::Allow::None;
            stat   = 0;
            _loginOwnResult = ArnServer::LoginResult::Refused;
            sendMessage( MessageType::ChatPrio, "ArnServer deny, security version not satisfied");
            ArnM::errorLog( QString(tr("Login refused: user=%1 addr=%2 securityVer=%3 min=%4 remoteMin=%5"))
                            .arg( _loginUserName, _socket->peerAddress().toString())
                            .arg( _useSecurityVer).arg( _securityVerMin).arg( _remoteSecurityVerMin),
                            ArnError::SecurityVerRefused, _sessionHandler);
            emit loginResult( _loginUserName, ArnServer::LoginResult::Refused);
        }
        else if (_loginOwnResult == ArnServer::LoginResult::Ok) {
            _allow = accSlot->allow;
            stat   = 1;
        }
        else {
            if (!_loginAddrKey.isEmpty())  _arnLogin->loginFailed( _loginAddrKey);
            emit loginResult( _loginUserName, ArnServer::LoginResult::BadPassword);
        }

        XStringMap  xsm;
        xsm.add("stat", QByteArray::number( stat));
        xsm.add("allow", QByteArray::number( _allow.toInt()));
        if (stat)  // Only give own proof to a client that has proved the password
            addProofSet( xsm, accSlot->pwHash, keyV2, _loginSalt2, _loginSalt1);
        else
            xsm.add("pass", QByteArray());
        sendLogin( 3, xsm);
        _loginNextSeq = 4;
        break;
    }
    case 3:
    {
        if (!_isClientSide)  return ArnError::LoginBad;

        //// Client side
        int  statServer = _commandMap.value("stat").toInt();
        _remoteAllow = Arn::Allow::fromInt( _commandMap.value("allow").toInt());

        int  stat = 0;
        if (!statServer)
            _loginReqCode = 1;  // Server deny, login retry
        else {
            if (_commandMap.indexOf("passCh") >= 0)
                ensureLoginKeyV2();
            int  res = verifyPeer( _commandMap, _loginPwHash, _loginKeyV2, _loginSalt2, _loginSalt1);
            if (res == ArnServer::LoginResult::BadPassword)
                _loginReqCode = 2;  // Client deny, server not ok
            else if ((res == ArnServer::LoginResult::Attack) || (statServer == 2)) {
                _loginReqCode = 6;  // Client deny, man in the middle attack
                stat = 2;
                logAttack( _commandMap.value("fp"));
            }
            else
                stat = 1;  // All ok
        }
        _isPeerVerified = (stat == 1) && (_useSecurityVer >= 2) && _socket->isEncrypted()
                       && (certFingerprint() != builtInCertFingerprint());

        XStringMap  xsm;
        xsm.add("stat", QByteArray::number( stat));
        xsm.add("allow", QByteArray::number( (stat == 1) ? _allow.toInt() : 0));
        sendLogin( 4, xsm);
        _loginNextSeq = -1;

        if (stat == 1) {
            emit loginCompleted();
            startNormalSync();
        }
        else {
            startLogin();
        }
        break;
    }
    case 4:
    {
        if (_isClientSide)  return ArnError::LoginBad;

        //// Server side
        int  stat = _commandMap.value("stat").toInt();
        _remoteAllow = Arn::Allow::fromInt( _commandMap.value("allow").toInt());
        _loginNextSeq = -1;

        bool  isOwnOk = _loginOwnResult == ArnServer::LoginResult::Ok;
        bool  isOk    = (stat == 1) && isOwnOk;  // Both sides must verify ok (all versions)
        if (isOk) {
            if (!_loginAddrKey.isEmpty())  _arnLogin->loginOk( _loginAddrKey);
            emit loginResult( _loginUserName, ArnServer::LoginResult::Ok);
            emit loginCompleted();
            setState( State::Normal);
        }
        else if (stat == 2) {  // Client detected attack
            if (_loginOwnResult != ArnServer::LoginResult::Attack) {  // Not already reported
                ArnM::errorLog( QString(tr("Reported by client: user=%1 addr=%2"))
                                .arg( _loginUserName, _socket->peerAddress().toString()),
                                ArnError::MitmDetected, _sessionHandler);
                emit loginResult( _loginUserName, ArnServer::LoginResult::Attack);
            }
        }
        else if (isOwnOk) {
            emit loginResult( _loginUserName, ArnServer::LoginResult::Refused);
        }
        break;
    }
    default:
        break;
    }

    return ArnError::Ok;
}


void  ArnSync::getTraffic( quint64& in, quint64& out)  const
{
    in  = _trafficIn;
    out = _trafficOut;
}


uint  ArnSync::doCommandSync()
{
    if (_isClientSide)  return ArnError::RecNotExpected;

    QByteArray   path = _commandMap.value("path");
    QByteArray  smode = _commandMap.value("smode");
    uint        netId = _commandMap.value("id").toUInt();
    if (!_allow.isAny( _allow.ReadWrite) && !isFreePath( path))  return ArnError::OpNotAllowed;

    if (_itemNetMap.contains( netId)) {  // Item is already synced by this server session
        //// Remove old syncing item
        ArnItemNet*  itemNet = _itemNetMap.value( netId, arnNullptr);
        qDebug() << "ArnSync CommandSync Item already synced: path=" << itemNet->path();
        removeItemNetRefs( itemNet);
        delete itemNet;
    }

    bool  isCreateAllow = _allow.is( _allow.Create);
    Arn::LinkFlags  createFlag = Arn::LinkFlags::flagIf( isCreateAllow, Arn::LinkFlags::CreateAllowed);
    createFlag.set( Arn::LinkFlags::SilentError);  // Don't log remote missing paths
    ArnItemNet*  itemNet = new ArnItemNet( _sessionHandler);
    if (!itemNet->openWithFlags( path, createFlag)) {
        delete itemNet;
        return isCreateAllow ? ArnError::CreateError : ArnError::OpNotAllowed;
    }

    setupItemNet( itemNet, netId);
    itemNet->addSyncModeString( smode, false);  // SyncMode is only for the item (session), not the link

    Arn::ObjectSyncMode  syncMode = itemNet->syncMode();
    if (syncMode.is( syncMode.Monitor)) {
        setupMonitorItem( itemNet);
    }
    if (!itemNet->getModeString().isEmpty()) {   // If non default mode
        itemModeUpdater( itemNet);    // Make server send the current mode to client
    }

    bool  isBlockedValue = ((itemNet->type() == Arn::DataType::Null) && (_remoteVer[0] < 3)) ||
                           itemNet->isPipeMode() ||
                           itemNet->isFolder();
    if (!isBlockedValue && !(itemNet->isMasterAtStart())) {
        // Only send non blocked Value to non startMaster
        itemNet->setSyncFlux( true);
        itemNet->setSaveFlux( itemNet->isSaveMode());
        itemValueUpdater( ArnLinkHandle::null(), arnNullptr, itemNet); // Make server send the current value to client
    }

    return ArnError::Ok;
}


/// Can be called booth for remote and local monitoring
void  ArnSync::setupMonitorItem(ArnItemNet *itemNet)
{
    //// Activate NewItemEvent to be sent for future created posterity (also not direct children)
    itemNet->setMonitor( true);

    //// Send NewItemEvent for any existing (direct) children (also folders)
    doChildsToEvent( itemNet);
}


void  ArnSync::doChildsToEvent( ArnItemNet *itemNet)
{
    //// Send NewItemEvent for any existing direct children (also folders)
    QString  path = itemNet->path();
    QStringList  childList = itemNet->childItemsMain();
    foreach (QString childName, childList) {
        itemNet->sendNewItemMonEvent( Arn::makePath( path, childName), true);
    }
}


uint  ArnSync::doCommandMode()
{
    if (!_allow.is( _allow.ModeChange))  return ArnError::OpNotAllowed;

    uint  netId = _commandMap.value("id").toUInt();
    QByteArray  data = _commandMap.value("data");

    ArnItemNet*  itemNet = _itemNetMap.value( netId, arnNullptr);
    if (!itemNet) {
        return ArnError::NotFound;
    }

    itemNet->setModeString( data);
    return ArnError::Ok;
}


uint  ArnSync::doCommandNoSync()
{
    //// Single NoSync with id
    uint  netId = _commandMap.value("id").toUInt();
    if (netId) {
        ArnItemNet*  itemNet = _itemNetMap.value( netId, arnNullptr);
        if (!itemNet) {  // Not existing item is ok, maybe destroyed before sync
            return ArnError::Ok;
        }

        removeItemNetRefs( itemNet);
        delete itemNet;
        return ArnError::Ok;
    }

    //// Tree NoSync with path
    QString   path = _commandMap.valueString("path");
    QList<ArnItemNet*>  noSyncList;
    // qDebug() << "ArnSync-noSync: path=" << path;
    foreach (ArnItemNet* itemNet, _itemNetMap) {
        if (itemNet->path().startsWith( path)) {
            noSyncList += itemNet;
            // qDebug() << "ArnSync-noSync: Add noSyncList path=" << itemNet->path();
        }
    }
    // Make NoSync from list
    foreach (ArnItemNet* itemNet, noSyncList) {
        removeItemNetRefs( itemNet);
        delete itemNet;
    }
    return ArnError::Ok;
}


uint  ArnSync::doCommandFlux()
{
    if (!_allow.is( _allow.Write))  return ArnError::OpNotAllowed;

    uint       netId = _commandMap.value("id").toUInt();
    QByteArray  type = _commandMap.value("type");
    QByteArray  nqrx = _commandMap.value("nqrx");
    QByteArray  seq  = _commandMap.value("seq");
    QByteArray  data = _commandMap.value("data");
    qint8  echoSeq   = qint8(_commandMap.value("es", "-1").toInt());

    bool  isSyncFlux = type.contains("I");  // After sync from server/client
    bool  isSaveFlux = type.contains("S");  // Loaded persistent value
    bool  isOnlyEcho = type.contains("E");  // After sync from server/client, later from server
    bool  isNull     = type.contains("N");

    ArnLinkHandle  handleData;
    handleData.flags().set( ArnLinkHandle::Flags::FromRemote);
    if (!nqrx.isEmpty()) {
        if (nqrx != _rxCachePattern) {  // Not the last used pattern, check and compile
            _rxCachePattern = nqrx;
            _rxCache = isRemoteRegexSafe( nqrx)
                     ? QVariant( ARN_RegExp( QString::fromUtf8( nqrx.constData(), nqrx.size())))
                     : QVariant();
        }
        if (_rxCache.isValid()) {
            handleData.add( ArnLinkHandle::QueueFindRegexp, _rxCache);
        }
        else if (!_isRemoteRegexWarned) {  // Value is still used, but without overwrite
            _isRemoteRegexWarned = true;
            ArnM::errorLog( QString(tr("Remote overwrite regexp not used, pattern=")) +
                            QString::fromUtf8( nqrx.left( 80).constData()), ArnError::RemoteRegexRefused);
        }
    }
    if (!seq.isEmpty())
        handleData.add( ArnLinkHandle::SeqNo,
                        QVariant( seq.toInt()));

    ArnItemNet*  itemNet = _itemNetMap.value( netId, arnNullptr);
    if (!itemNet) {
        return ArnError::NotFound;
    }

    bool isNullBlocked       = isNull && (_clientSyncMode == Arn::ClientSyncMode::StdAutoMaster);  // Only client
    bool isEchoPipeBlocked   = isOnlyEcho && itemNet->isPipeMode();
    bool isEchoBidirBlocked  = isOnlyEcho && !isSyncFlux && itemNet->isBiDirMode() && (_remoteVer[0] >= 3);
    bool isEchoMasterBlocked = isOnlyEcho && _isClientSide && itemNet->isMaster() &&
                               !(isSyncFlux && itemNet->isIniSlave()) &&  // Temporary slave at sync
                               (!isSaveFlux || (itemNet->type() != Arn::DataType::Null));
    bool isEchoSeqBlocked    = isOnlyEcho && _isClientSide && itemNet->isEchoSeqOld( echoSeq);
    bool isValueBlocked      = isNullBlocked || isEchoPipeBlocked || isEchoBidirBlocked ||
                               isEchoMasterBlocked || isEchoSeqBlocked;
    if (!isValueBlocked) {
        if (!_isClientSide)
            itemNet->setEchoSeq( echoSeq);
        bool  isIgnoreSame = isOnlyEcho;
        itemNet->arnImport( data, isIgnoreSame, handleData);
    }
    else if (_isClientSide && isNullBlocked && isSyncFlux
         && (itemNet->type() != Arn::DataType::Null)) {
        // Server only had Null, use Client non Null
        itemNet->setSyncFlux( true);  // Part of the initial sync process
        itemValueUpdater( ArnLinkHandle::null(), arnNullptr, itemNet);  // Make client send the current value to server
    }
    return ArnError::Ok;
}


uint ArnSync::doCommandAtomOp()
{
    if (!_allow.is( _allow.Write))  return ArnError::OpNotAllowed;

    uint       netId  = _commandMap.value("id").toUInt();
    QByteArray  opStr = _commandMap.value("op");
    QByteArray  a1Str = _commandMap.value("a1");
    QByteArray  a2Str = _commandMap.value("a2");

    ArnAtomicOp  op = ArnAtomicOp::fromInt(
                ArnAtomicOp::txt().getEnumVal( opStr.constData(), ArnAtomicOp::None, ArnAtomicOp::NsCom));
    ArnItemNet*  itemNet = _itemNetMap.value( netId, arnNullptr);
    if (!itemNet) {
        // qDebug() << "doCommandAtomOp NotFound xs:" << _commandMap.toXString();
        return ArnError::NotFound;
    }
    if (!itemNet->isAtomicOpProvider())  // This is not a provider, just skip it
        return ArnError::Ok;

    switch (op) {
    case ArnAtomicOp::BitSet:
        itemNet->setBits( a1Str.toInt(), a2Str.toInt());
        break;
    case ArnAtomicOp::AddInt:
        itemNet->addValue( a1Str.toInt());
        break;
    case ArnAtomicOp::AddReal:
#ifdef ARNREAL_FLOAT
        itemNet->addValue( a1Str.toFloat());
#else
        itemNet->addValue( a1Str.toDouble());
#endif
        break;
    default:
        return ArnError::Undef;
    }

    return ArnError::Ok;
}


uint  ArnSync::doCommandEvent()
{
    //// Note: Check if _allow is ok with specific event is done later,
    //// sync has earlier accepted the path.

    uint        netId   = _commandMap.value("id").toUInt();
    QByteArray  typeStr = _commandMap.value("type");
    QByteArray  data    = _commandMap.value("data");

    int  type = ArnMonEventType::txt().getEnumVal( typeStr.constData(),
                                                   ArnMonEventType::None, ArnMonEventType::NsCom);
    ArnItemNet*  itemNet = _itemNetMap.value( netId, arnNullptr);
    if (!itemNet) {
        if (type == ArnMonEventType::ItemDeleted)  return ArnError::Ok;  // Item already deleted

        // qDebug() << "doCommandEvent NotFound xs:" << _commandMap.toXString();
        return ArnError::NotFound;
    }

    itemNet->sendMonEvent( type, data, false);
    return ArnError::Ok;
}


uint  ArnSync::doCommandSet()
{
    if (_isClientSide)  return ArnError::RecNotExpected;
    if (!_allow.is( _allow.Write))  return ArnError::OpNotAllowed;

    QByteArray  path = _commandMap.value("path");
    QByteArray  data = _commandMap.value("data");

    _replyMap.add(ARNRECNAME, "Rset").add("path", path);

    bool  isCreateAllow = _allow.is( _allow.Create);
    Arn::LinkFlags  createFlag = Arn::LinkFlags::flagIf( isCreateAllow, Arn::LinkFlags::CreateAllowed);
    createFlag.set( Arn::LinkFlags::SilentError);  // Don't log remote missing paths
    ArnItemNet  item( _sessionHandler);
    if (!item.openWithFlags( path, createFlag)) {
        return isCreateAllow ? ArnError::CreateError : ArnError::OpNotAllowed;
    }

    if (!item.isFolder()) {
        ArnLinkHandle  handleData;
        handleData.flags().set( ArnLinkHandle::Flags::FromRemote);
        item.arnImport( data, Arn::SameValue::Accept, handleData );
    }

    return ArnError::Ok;
}


uint  ArnSync::doCommandGet()
{
    if (_isClientSide)  return ArnError::RecNotExpected;

    QByteArray  path = _commandMap.value("path");
    if (!_allow.is( _allow.Read) && !isFreePath( path))  return ArnError::OpNotAllowed;

    _replyMap.add(ARNRECNAME, "Rget").add("path", path);

    // Get never creates a missing path, don't log remote missing paths
    ArnItemNet  item( _sessionHandler);
    if (!item.openWithFlags( path, Arn::LinkFlags::SilentError)) {
        return ArnError::NotFound;
    }

    QByteArray  type;
    if (item.type() == Arn::DataType::Null)  type += "N";
    if (!type.isEmpty())
        _replyMap.add("type", type);

    _replyMap.add("data", item.arnExport());
    return ArnError::Ok;
}


uint  ArnSync::doCommandLs()
{
    if (_isClientSide)  return ArnError::RecNotExpected;

    QByteArray  path = _commandMap.value("path");
    if (!_allow.is( _allow.Read) && !isFreePath( path))  return ArnError::OpNotAllowed;

    _replyMap.add(ARNRECNAME, "Rls").add("path", path);

   if (ArnM::isFolder( path)) {
        QStringList  subitems = ArnM::items( path);
        int  nItems = subitems.size();

        for (int i = 0; i < nItems; ++i) {
            _replyMap.add("item", uint(i + 1), subitems.at(i));
        }
    }
    else {
        return ArnError::NotFound;
    }

   return ArnError::Ok;
}


uint  ArnSync::doCommandDelete()
{
    if (!_allow.is( _allow.Delete))  return ArnError::OpNotAllowed;

    uint  netId    = _commandMap.value("id", "0").toUInt();

    if (netId) {
        ArnItemNet*  itemNet = _itemNetMap.value( netId, arnNullptr);
        if (!itemNet) {  // Not existing item is ok, maybe destroyed before this
            return ArnError::Ok;
        }

        itemNet->setDisable();  // Defunc the item to prevent sending destroy record (MW: problem with twin)
        itemNet->destroyLink();
    }
    else {
        QByteArray  path = _commandMap.value("path");
        if (path.isEmpty())  return ArnError::NotFound;

        emit xcomDelete( path);
    }

    return ArnError::Ok;
}


uint  ArnSync::doCommandMessage()
{
    int         type = _commandMap.value("type").toInt();
    QByteArray  data = _commandMap.value("data");

    emit messageReceived( type, data);

    return ArnError::Ok;
}


uint  ArnSync::doCommandInfo()
{
    if (_isClientSide)  return ArnError::RecNotExpected;

    //// Server
    //// Note: Check if _allow is ok with specific info
    int         type = _commandMap.value("type").toInt();
    QByteArray  data = _commandMap.value("data");

    XStringMap xmIn( data);
    XStringMap xmOut;

    switch (type) {
    //// Public info types
    case Arn::InfoType::Custom:
        xmOut.add( _customMap);
        break;
    //// Internal info types
    case InfoType::EncryptAsk: {
        _remoteEncryptPol = Arn::EncryptPolicy::fromInt( xmIn.value("encryptPol").toInt());
        setRemoteSecurityVer( xmIn);
        xmOut.addNum("encryptPol", _encryptPol.toInt());
        addSecurityVer( xmOut);
        int chPol = checkEncryptPolicy();
        if (chPol >= 0) {  // Encryption policy satisfied
            _needEncrypted = chPol > 0;
        }
        break;
    }
    case InfoType::EncryptReq: {
        bool clientEncrypt = xmIn.value("encrypt").toInt() != 0;
        bool serverEncrypt = _needEncrypted && _hasLocalCert  // Refuse if no certificate
                          && isSecurityVerOk();  // Refuse if security version not accepted
        xmOut.addNum("encrypt", serverEncrypt);

        if (clientEncrypt && serverEncrypt) {  // Encryption accepted by server & client
            // qDebug() << "Starting server encryption soon";
            QTimer::singleShot( 0, this, SLOT(doStartServerEncryption()));
        }
        break;
    }
    case InfoType::FreePaths:
        xmOut.addValues( _freePathTab);
        break;
    case InfoType::WhoIAm:
        _remoteWhoIAm = data;
        xmOut.fromXString( _whoIAm);
        break;
    default:;
        // Not supported info-type, send empty data reply.
        // Client will ask all internal types it support. That chain shall not be broken.
    }

    emit infoReceived( type);

    _replyMap.add(ARNRECNAME, "Rinfo").add("type", QByteArray::number( type));
    _replyMap.add("data", xmOut.toXString());
    return ArnError::Ok;
}


uint  ArnSync::doCommandRInfo()
{
    if (!_isClientSide)  return ArnError::RecNotExpected;

    //// Client
    if (_state == State::Info) {
        int         type = _commandMap.value("type").toInt();
        QByteArray  data = _commandMap.value("data");

        doInfoInternal( type, data);

        emit infoReceived( type);
    }

    return ArnError::Ok;
}


uint  ArnSync::doCommandVer()
{
    if (_isClientSide)  return ArnError::RecNotExpected;

    //// Server
    setRemoteVerOnce( _commandMap.value("ver", "1.0"));  // ver key only after version 1.0
    if (_needEncrypted && (_remoteVer[0] < 5)) {  // Client can't handle needed encryption
        sendMessage( MessageType::ChatPrio, "ArnServer deny, encryption policy not satisfied");
        sendMessage( MessageType::KillRequest);  // Request client to disconnect
    }
    else if (_state == State::Init) {
        if (_remoteVer[0] >= 2)
            setState( State::Login);
        else
            setState( State::Normal);  // Just in case, this should not be reached ...
    }

    _replyMap.add(ARNRECNAME, "Rver").add("type", "ArnNetSync").add("ver", ARNSYNCVER);
    return ArnError::Ok;
}


uint  ArnSync::doCommandRVer()
{
    if (!_isClientSide)  return ArnError::RecNotExpected;

    //// Client
    if (_state == State::Version) {
        setRemoteVerOnce( _commandMap.value("ver", "1.0"));  // ver key only after version 1.0
        if (_remoteVer[0] >= 2) {
            setState( State::Info);
            _curInfoType = InfoType::Start;
            doInfoInternal( InfoType::Start);
        }
        else if (!_isDemandLogin) {  // Old server do not support login, Ok
            _remoteAllow = Arn::Allow::All;
            startNormalSync();
        }
        else {  // Old server do not support login, Fail
            setState( State::Login);
            emit loginRequired(3);
        }
    }

    return ArnError::Ok;
}


bool  ArnSync::isDemandLogin()  const
{
    return _isDemandLogin;
}


void  ArnSync::setDemandLogin( bool isDemandLogin)
{
    _isDemandLogin = isDemandLogin;
}


void  ArnSync::addFreePath( const QString& path)
{
    if (!_freePathTab.contains( path))
        _freePathTab += path;
}


QStringList  ArnSync::freePaths()  const
{
    return _freePathTab;
}


void  ArnSync::connectStarted()
{
    if (!_isConnectStarted) {  // First since last closed state
        _isConnectStarted = true;
        clearAllQueues();
    }
}


void  ArnSync::connected()
{
    if (!_isClientSide)  return;  // Only client side

    _isClosed         = false;
    _isConnected      = true;
    _remoteVer[0]     = 0;  // Mark not set
    _remoteVer[1]     = 0;
    _remoteAllow      = Arn::Allow::None;
    _remoteEncryptPol = Arn::EncryptPolicy::Refuse;  // Default legacy, encryption not available remote
    _remoteSecurityVerMin = 1;  // Default legacy
    _remoteSecurityVerMax = 1;  // Default legacy
    _useSecurityVer       = 1;
    _needEncrypted    = false;
    _isFreeSync       = false;
    _isPeerVerified   = false;
    _isRemoteRegexWarned = false;
    _dataRemain.clear();  // No leftover partial line from the previous connection
    _dataScanPos      = 0;

    setState( State::Version);
    XStringMap  xsm;
    xsm.add(ARNRECNAME, "ver").add("type", "ArnNetSync").add("ver", ARNSYNCVER);
    sendXSMap( xsm);
}


void  ArnSync::onEncrypted()
{
    // qDebug() << "OnEncrypted prot=" << _socket->sessionProtocol() << "cipher=" << _socket->sessionCipher().name();
    if (!checkEncryptedSession()) {
        ArnM::errorLog( QString(tr("Encrypted session not satisfying security version ")) +
                        QString::number( _useSecurityVer), ArnError::NeedEncrypted);
        if (_isClientSide)
            emit loginRequired(5);  // Client deny, encryption policy not satisfied
        _socket->abort();
        return;
    }

    if (_isClientSide) {
        doInfoInternal( InfoType::EncryptRdy);
    }
}


void ArnSync::onSslErrors( const QList<QSslError>& errors)
{
    // qDebug() << "OnSslErrors: len=" << errors.size();
    foreach (const QSslError& err, errors) {
        if (err.error() != QSslError::HostNameMismatch) {
            qDebug() << "SslError: " << int(err.error()) << err.errorString();
        }
    }
}


void  ArnSync::doStartServerEncryption()
{
    // qDebug() << "Starting server encryption prot=" << _socket->protocol();
    if (!applySecurityVer()) {
        _socket->abort();
        return;
    }
    _socket->startServerEncryption();
}


void  ArnSync::doStartClientEncryption()
{
    // qDebug() << "Starting client encryption prot=" << _socket->protocol();
    if (!applySecurityVer()) {
        emit loginRequired(5);  // Client deny, encryption policy not satisfied
        _socket->abort();
        return;
    }
    _socket->startClientEncryption();
}


void  ArnSync::disConnected()
{
    // qDebug() << "Disconnected";
    _isConnected = false;
    _isSending   = false;

    if (_isClientSide) {  // Client
        if (_isClosed) {
            clearAllQueues();
        }
        foreach (ArnItemNet* itemNet, _itemNetMap) {
            itemNet->onConnectStop();
        }
    }
    else {  // Server
        //// Make a list of netId to AutoDestroy
        QList<uint>  destroyList;
        foreach (ArnItemNet* itemNet, _itemNetMap) {
            if (itemNet->isAutoDestroy()) {
                destroyList += itemNet->netId();
                // qDebug() << "Server-disconnect: destroyList path=" << itemNet->path();
            }
        }
        //// Destroy from list, twins dissapears in pair
        foreach (uint netId, destroyList) {
            ArnItemNet* itemNet = _itemNetMap.value( netId, 0);
            if (itemNet) {  // if this itemNet still exist
                // qDebug() << "Server-disconnect: Destroy path=" << itemNet->path();
                itemNet->destroyLink( true);  // The itemNet will be destroyed (gblobally)
            }
        }

        deleteLater();
    }
}


void  ArnSync::removeItemNetRefs( ArnItemNet* itemNet)
{
    if (!itemNet)  return;

    int s;
    s = _itemNetMap.remove( itemNet->netId());
    // qDebug() << "... remove from itemMap num=" << s;
    s = _syncQueue.removeAll( itemNet);
    // qDebug() << "... remove from syncQueue num=" << s;
    s = _modeQueue.removeAll( itemNet);
    // qDebug() << "... remove from modeQueue num=" << s;
    s = _fluxItemQueue.removeAll( itemNet);
    // qDebug() << "... remove from fluxQueue num=" << s;
    ++s;  // Gets rid of warning
}


void  ArnSync::doArnMonEvent( int type, const QByteArray& data, bool isLocal, ArnItemNet* itemNet)
{
    if (!itemNet) {
        ArnM::errorLog( QString(tr("Can't get ArnItemNet sender for doArnEvent")),
                            ArnError::Undef);
        return;
    }
    //// Note: Check if _allow is ok with specific event,
    //// sync has earlier accepted the path


    if (isLocal) {  // Local events are always sent to remote side
        //_remoteAllow = Arn::Allow::All;  // Test
        if (_remoteAllow.is( _allow.Read)
        || (isFreePath( (*_toRemotePathCB)( _sessionHandler, itemNet->path()))))
        {
            eventToFluxQue( itemNet->netId(), type, data);
            // Allow ok, as this item has been aproved by sync
        }
        //_remoteAllow = Arn::Allow::None;
    }

    if (type == ArnMonEventType::MonitorStart) {
        if (Arn::debugMonitorTest)  qDebug() << "ArnMonitor-Test: monitorStart Event";
        // Allow ok, as this item has been aproved by sync

        Arn::ObjectSyncMode  syncMode = itemNet->syncMode();
        if (isLocal && _isClientSide) {  // Client Side
            itemNet->addSyncMode( syncMode.Monitor, true);  // Will demand monitor if resynced (e.g. server restart)
        }
        else if (!isLocal && !_isClientSide && !syncMode.is( syncMode.Monitor)) {  // Server side
            setupMonitorItem( itemNet);  // Item will function as a Monitor
            itemNet->addSyncMode( syncMode.Monitor, false);  // Indicate is Monitor, prevent duplicate setup
        }
    }
    if (type == ArnMonEventType::MonitorReStart) {
        if (Arn::debugMonitorTest)  qDebug() << "ArnMonitor-Test: monitorReStart Event";
        // Allow ok, as this item has been aproved by sync

        if (!isLocal && !_isClientSide) {  // Server side
            //// Send NewItemEvent for any existing direct children (also folders)
            doChildsToEvent( itemNet);
        }
    }
}


void  ArnSync::doInfoInternal( int infoType, const QByteArray& data)
{
    //// Only client
    XStringMap  xmIn( data);
    XStringMap  xmOut;  // Tobe used later

    if (infoType != _curInfoType) {  // Not ok sequence
        // qDebug() << "doInfoInternal: Not ok sequence, infoType is=" << infoType << "be=" << _curInfoType;
        emit loginRequired(4);  // Client deny, server bad negotiate sequence
        return;
    }

    switch (infoType) {
    case InfoType::Start:  // Starting point after versions has exchanged
        if (_remoteVer[0] >= 5) {
            setState( State::Info);
            _curInfoType = InfoType::EncryptAsk;
            xmOut.addNum("encryptPol", _encryptPol.toInt());
            addSecurityVer( xmOut);
            sendInfo( _curInfoType, xmOut.toXString());
        }
        else {
            int chPol = checkEncryptPolicy();
            if (chPol >= 0) {  // Encryption policy satisfied
                _curInfoType = InfoType::FreePaths;
                sendInfo( _curInfoType);
            }
            else {  // Encryption policy not satisfied
                emit loginRequired(5);  // Client deny, encryption policy not satisfied
            }
        }
        break;
    case InfoType::EncryptAsk: {
        _remoteEncryptPol = Arn::EncryptPolicy::fromInt( xmIn.value("encryptPol").toInt());
        setRemoteSecurityVer( xmIn);
        int chPol = checkEncryptPolicy();
        if ((chPol > 0) && !isSecurityVerOk()) {  // Security version not accepted
            emit loginRequired(5);  // Client deny, encryption policy not satisfied
        }
        else if (chPol >= 0) {  // Encryption policy satisfied
            _needEncrypted = chPol > 0;
            if (_needEncrypted) {
                _curInfoType = InfoType::EncryptReq;
                xmOut.addNum( "encrypt", 1);
                sendInfo( _curInfoType, xmOut.toXString());
            }
            else {
                _curInfoType = InfoType::FreePaths;
                sendInfo( _curInfoType);
            }
        }
        else {  // Encryption policy not satisfied
            emit loginRequired(5);  // Client deny, encryption policy not satisfied
        }
        break;
    }
    case InfoType::EncryptReq: {
        bool serverEncrypt = xmIn.value( "encrypt").toInt() != 0;
        if (serverEncrypt && _needEncrypted) {  // Encryption accepted by server & client
            _curInfoType = InfoType::EncryptRdy;
            doStartClientEncryption();
        }
        else {  // Encryption not accepted by server or logic mismatch
            emit loginRequired(5);  // Client deny, server not accepting encrypt
        }
        break;
    }
    case InfoType::EncryptRdy:  // Starting point after encryption is active
        _curInfoType = InfoType::FreePaths;
        sendInfo( _curInfoType);
        break;
    case InfoType::FreePaths:
        _freePathTab = xmIn.values();
        _curInfoType = InfoType::WhoIAm;
        sendInfo( _curInfoType, _whoIAm);
        break;
    case InfoType::WhoIAm:
        _remoteWhoIAm = data;

        setState( State::Login);
        _loginReqCode = 0;
        startLogin();
        break;
    default:
        break;
    }
}


void  ArnSync::addToFluxQue( const ArnLinkHandle& handleData, const QByteArray* valueData,
                             ArnItemNet* itemNet)
{
    if (!itemNet)  return;

    if (itemNet->isPipeMode()) {
        if (!_isConnectStarted)  return;

        if (itemNet->isOnlyEcho()
        || (itemNet->type() == Arn::DataType::Null)
        ||   (!_remoteAllow.is( _allow.Write)
          && (_isClientSide || !isFreePath( itemNet->path()))))
        {
            // qDebug() << "Flux skip pipe echo: path=" << itemNet->path() << " data=" << itemNet->arnExport()
            //          << "itemId=" << itemNet->itemId();
            itemNet->resetDirtyValue();  // Arm for more updates
            return;  // Don't send any Echo or Null to a Pipe or not allowed op on remote side
        }

        FluxRec*  fluxRec = getFreeFluxRec();
        fluxRec->xString += makeFluxString( itemNet, handleData, valueData);
        fluxRec->pipeNetId = itemNet->netId();
        itemNet->resetDirtyValue();

        if (handleData.has( ArnLinkHandle::QueueFindRegexp)) {
            ARN_RegExp  rx( handleData.valueRef( ArnLinkHandle::QueueFindRegexp).ARN_ToRegExp());
            // qDebug() << "AddFluxQueue Pipe QOW: rx=" << rx.pattern();
            int i;
            for (i = 0; i < _fluxPipeQueue.size(); ++i) {
                FluxRec*&  fluxRecQ = _fluxPipeQueue[i];
                if (fluxRecQ->pipeNetId != fluxRec->pipeNetId)  continue;  // Only same pipe
                if (!fluxRecQ->hasData) {  // Extract data once, match the value without export code
                    _syncMap.fromXString( fluxRecQ->xString);
                    quint8  code;
                    QByteArray  raw;
                    ArnBasicItem::arnExportDecode( _syncMap.value("data"), code, raw);
                    fluxRecQ->data    = QString::fromUtf8( raw.constData(), raw.size());
                    fluxRecQ->hasData = true;
                }
                if (rx.indexIn( fluxRecQ->data) >= 0) {  // Match
                    // qDebug() << "AddFluxQueue Pipe QOW match: old:"
                    //          << fluxRecQ->xString << "  new:" << fluxRec->xString;
                    _fluxRecPool += fluxRecQ;  // Free item to be replaced
                    fluxRecQ = fluxRec;
                    i = -1;  // Mark match
                    break;
                }
            }
            if (i >= 0) {  // No match
                // qDebug() << "AddFluxQueue Pipe QOW nomatch:"
                //          << fluxRec->xString;
                enqueuePipe( fluxRec);
            }
        }
        else {  // Normal Pipe
            // qDebug() << "AddFluxQueue Pipe:"
            //          << fluxRec->xString;
            enqueuePipe( fluxRec);
        }
    }
    else {  // Normal Item
        if (_isClosed)  return;

        bool isEchoBidirBlocked  = itemNet->isOnlyEcho() && itemNet->isBiDirMode() &&
                                   !itemNet->isSyncFlux();
        bool isEchoMasterBlocked = !_isClientSide && itemNet->isMaster() && itemNet->isOnlyEcho() &&
                                   !itemNet->isSyncFlux();
        bool isRemAllowBlocked   = !_remoteAllow.is( _allow.Write)
                                   && (_isClientSide || !isFreePath( itemNet->path()));
        if (isEchoBidirBlocked || isEchoMasterBlocked || isRemAllowBlocked) {
            itemNet->resetDirtyValue();  // Arm for more updates
            return;  // Don't send
        }

        itemNet->setQueueNum( ++_queueNumCount);
        _fluxItemQueue.enqueue( itemNet);
    }

    if (!_isSending) {
        sendNext();
    }
}


void  ArnSync::eventToFluxQue( uint netId, int type, const QByteArray& data)
{
    if (!netId)  return;  // Not valid id, item was disabled
    if (!_isConnectStarted)  return;

    const char*  typeStr = ArnMonEventType::txt().getTxt( type, ArnMonEventType::NsCom);
    FluxRec*  fluxRec = getFreeFluxRec();
    _syncMap.clear();
    _syncMap.add(ARNRECNAME, "event");
    _syncMap.add("id", QByteArray::number( netId));
    _syncMap.add("type", typeStr);
    _syncMap.add("data", data);
    fluxRec->xString += _syncMap.toXString();
    enqueuePipe( fluxRec);

    if (!_isSending) {
        sendNext();
    }
}


void  ArnSync::atomicOpToFluxQue( int op, const QVariant& arg1, const QVariant& arg2, const ArnItemNet* itemNet)
{
    if (!itemNet)  return;
    if (!_isConnectStarted)  return;
    if (_isFreeSync)  return;  // Free paths are read only

    const char*  opStr = ArnAtomicOp::txt().getTxt( op, ArnAtomicOp::NsCom);
    FluxRec*  fluxRec = getFreeFluxRec();
    _syncMap.clear();
    _syncMap.add(ARNRECNAME, "atomop").add("id", QByteArray::number( itemNet->netId()));
    _syncMap.add("op", opStr);
    if (!arg1.isNull())
        _syncMap.add("a1", arg1.toString());
    if (!arg2.isNull())
        _syncMap.add("a2", arg2.toString());
    fluxRec->xString += _syncMap.toXString();
    enqueuePipe( fluxRec);

    if (!_isSending) {
        sendNext();
    }
}


void  ArnSync::destroyToFluxQue( ArnItemNet* itemNet)
{
    if (itemNet->isDisable())  return;
    if (!_isConnectStarted)  return;
    if (!_remoteAllow.is( _allow.Delete))  return;

    ArnLink::RetireType  rt = ArnLink::RetireType::fromInt( itemNet->retireType());
    if ((rt == rt.Tree) || (rt == rt.None))  return;  // Not handled here ...

    bool  isGlobal = (rt == rt.LeafGlobal) || !_isClientSide;  // Server allways Global destroy leaf
    FluxRec*  fluxRec = getFreeFluxRec();
    _syncMap.clear();
    const char*  delCmd = (_remoteVer[0] >= 2) ? "delete" : "destroy";
    _syncMap.add(ARNRECNAME, isGlobal ? delCmd : "nosync")
            .add("id", QByteArray::number( itemNet->netId()));
    fluxRec->xString += _syncMap.toXString();
    enqueuePipe( fluxRec);

    if (!_isSending) {
        sendNext();
    }
}


ArnSync::FluxRec*  ArnSync::getFreeFluxRec()
{
    FluxRec*  fluxRec;

    if (_fluxRecPool.empty()) {
        fluxRec = new FluxRec;
    }
    else {
        fluxRec = _fluxRecPool.takeLast();
    }
    fluxRec->xString.resize(0);
    fluxRec->queueNum  = ++_queueNumCount;
    fluxRec->pipeNetId = 0;
    fluxRec->hasData   = false;
    fluxRec->data.clear();

    return fluxRec;
}


//// Add to pipe queue, the oldest records are dropped when the queue is full
void  ArnSync::enqueuePipe( FluxRec* fluxRec)
{
    while (_fluxPipeQueue.size() >= _pipeQueueMax) {
        _fluxRecPool += _fluxPipeQueue.dequeue();
        if (!_isPipeQueueOverflow) {  // Log once until the queue has been empty
            _isPipeQueueOverflow = true;
            ArnM::errorLog( QString(tr("Pipe queue full, dropping oldest, max=")) +
                            QString::number( _pipeQueueMax), ArnError::PipeQueueOverflow);
        }
    }
    _fluxPipeQueue.enqueue( fluxRec);
}


void  ArnSync::addToModeQue( ArnItemNet* itemNet)
{
    if (_isClosed)  return;
    if (!itemNet)  return;

    if (!_remoteAllow.is( _allow.ModeChange)
    && (_isClientSide || !isFreePath( itemNet->path())))
    {
        itemNet->resetDirtyMode();  // Arm for new mode update
        return;
    }

    _modeQueue.enqueue( itemNet);

    if (!_isSending) {
        sendNext();
    }
}


void  ArnSync::sendNext()
{
    _isSending = false;

    if (!_isConnected || !_socket->isValid())  return;
    // Before login only free paths are synced. Server has only accepted such items, client must have started it
    bool  isFreeSync = (_state == State::Login) && (!_isClientSide || _isFreeSync);
    if ((_state != State::Normal) && !isFreeSync) {
        if (_isClosed)
            closeFinal();
        return;
    }

    ArnItemNet*  itemNet;

    forever {  // Loop until one entity is sent, closed items are skipped (no recursion)
        if (!_syncQueue.isEmpty()) {
            itemNet = _syncQueue.dequeue();
            if (sendSyncItem( itemNet))  break;
        }
        else if (!_modeQueue.isEmpty()) {
            itemNet = _modeQueue.dequeue();
            bool  isSent = sendModeItem( itemNet);
            itemNet->resetDirtyMode();
            if (isSent)  break;
        }
        else {  // Flux queues - send entity with lowest queue number
            const qint32  relEmpty = std::numeric_limits<qint32>::max();  // Distance for an empty queue
            quint32  itemQueueNum = _fluxItemQueue.isEmpty() ? _queueNumDone + relEmpty : _fluxItemQueue.head()->queueNum();
            quint32  pipeQueueNum = _fluxPipeQueue.isEmpty() ? _queueNumDone + relEmpty : _fluxPipeQueue.head()->queueNum;
            // Unsigned wrap-safe, signed distance from last sent (negative = queued before last sent)
            qint32  itemQueueRel = qint32( itemQueueNum - _queueNumDone);
            qint32  pipeQueueRel = qint32( pipeQueueNum - _queueNumDone);

            if ((itemQueueRel < relEmpty) || (pipeQueueRel < relEmpty)) { // At least 1 flux queue not empty
                if (itemQueueRel < pipeQueueRel) {  // Item flux queue
                    _queueNumDone = itemQueueNum;

                    itemNet = _fluxItemQueue.dequeue();
                    bool  isSent = sendFluxItem( itemNet);
                    itemNet->resetDirtyValue();
                    if (isSent)  break;
                }
                else {  // Pipe flux queue
                    _queueNumDone = pipeQueueNum;

                    FluxRec*  fluxRec = _fluxPipeQueue.dequeue();
                    _fluxRecPool += fluxRec;
                    if (_fluxPipeQueue.isEmpty())
                        _isPipeQueueOverflow = false;
                    send( fluxRec->xString);
                    break;
                }
            }
            else {  // Nothing more to send
                if (_isClosed)
                    closeFinal();
                return;
            }
        }
    }
    _isSending = true;  // Only when something was written, bytesWritten() will call sendNext()
}


QByteArray  ArnSync::makeFluxString( const ArnItemNet* itemNet, const ArnLinkHandle& handleData,
                                     const QByteArray* valueData)
{
    QByteArray  type;
    if (itemNet->isSyncFlux())                   type += "I";
    if (itemNet->isOnlyEcho())                   type += "E";
    if (itemNet->isSaveFlux())                   type += "S";
    if (itemNet->type() == Arn::DataType::Null)  type += "N";

    _syncMap.clear();
    _syncMap.add(ARNRECNAME, "flux").add("id", QByteArray::number( itemNet->netId()));

    if (!type.isEmpty())
        _syncMap.add("type", type);
    qint8  echoSeq = itemNet->echoSeq();
    if (echoSeq >= 0)
        _syncMap.addNum("es", int(echoSeq));

    if (handleData.has( ArnLinkHandle::QueueFindRegexp))
        _syncMap.add("nqrx", handleData.valueRef( ArnLinkHandle::QueueFindRegexp).ARN_ToRegExp().pattern());
    else if (handleData.has( ArnLinkHandle::SeqNo))
        _syncMap.add("seq", QByteArray::number( handleData.valueRef( ArnLinkHandle::SeqNo).toInt()));

    _syncMap.add("data", valueData ? *valueData : itemNet->arnExport());

    return _syncMap.toXString();
}


bool  ArnSync::sendFluxItem( const ArnItemNet* itemNet)
{
    if (!itemNet || !itemNet->isOpen())  return false;  // Not sent, caller takes next

    send( makeFluxString( itemNet, ArnLinkHandle::null(), arnNullptr));
    return true;
}


bool  ArnSync::sendSyncItem( ArnItemNet* itemNet)
{
    if (!itemNet  ||  !itemNet->isOpen())  return false;  // Not sent, caller takes next

    _syncMap.clear();
    _syncMap.add(ARNRECNAME, "sync");
    _syncMap.add("path", (*_toRemotePathCB)( _sessionHandler, itemNet->path()));
    _syncMap.add("id", QByteArray::number( itemNet->netId()));
    QByteArray  smode = itemNet->getSyncModeString();
    if (!smode.isEmpty()) {
        _syncMap.add("smode", smode);
    }

    if (Arn::debugShareObj)  qDebug() << "Send sync: localPath=" << itemNet->path()
                                      << ", " << _syncMap.toXString();
    sendXSMap( _syncMap);
    return true;
}


bool  ArnSync::sendModeItem( ArnItemNet* itemNet)
{
    if (!itemNet  ||  !itemNet->isOpen())  return false;  // Not sent, caller takes next

    _syncMap.clear();
    _syncMap.add(ARNRECNAME, "mode");
    _syncMap.add("id", QByteArray::number( itemNet->netId()));
    _syncMap.add("data", itemNet->getModeString());
    sendXSMap( _syncMap);
    return true;
}


void  ArnSync::customEvent( QEvent* ev)
{
    // Is setup as ArnEvent handler for ArnItemNet
    // Selected handler must finish with ArnBasicItemEventHandler::defaultEvent( ev).

    int  evIdx = ev->type() - ArnEvent::baseType();
    switch (evIdx) {
    case ArnEvent::Idx::ValueChange:
    {
        ArnEvValueChange*  e = static_cast<ArnEvValueChange*>( ev);
        ArnItemNet*  itemNet = static_cast<ArnItemNet*>( static_cast<ArnBasicItem*>( e->target()));
        if (!itemNet)  break;  // No target, deleted/closed ...

        quint32  sendId = e->sendId();
        bool  isBlocked = itemNet->isBlock( sendId);
        // qDebug() << "ArnSync ArnEvValueChange: inItemPath=" << itemNet->path()
        //          << " blockedUpdate=" << isBlocked;
        if (isBlocked)  // Update was initiated from this Item, it can be blocked (e.g. client)
            break;

        itemNet->addIsOnlyEcho( sendId);
        if (_isClientSide) {  // Client non echo
            itemNet->nextEchoSeq();
            itemNet->setSyncFlux( false);
        }
        else if (!itemNet->isOnlyEcho()) {  // Server non echo
            itemNet->resetEchoSeq();
            itemNet->setSyncFlux( false);
            itemNet->setSaveFlux( e->handleData().flags().is( ArnLinkHandle::Flags::FromPersist));
        }
        itemValueUpdater( e->handleData(), e->valueData(), itemNet);
        break;
    }
    case ArnEvent::Idx::AtomicOp:
    {
        ArnEvAtomicOp*  e = static_cast<ArnEvAtomicOp*>( ev);
        ArnItemNet*  itemNet = static_cast<ArnItemNet*>( static_cast<ArnBasicItem*>( e->target()));
        if (!itemNet)  break;  // No target, deleted/closed ...

        // qDebug() << "ArnSync ArnEvAtomicOp: inItemPath=" << itemNet->path()
        //          << " op=" << e->op().toString();
        atomicOpToFluxQue( e->op(), e->arg1(), e->arg2(), itemNet);
        break;
    }
    case ArnEvent::Idx::ModeChange:
    {
        ArnEvModeChange*  e = static_cast<ArnEvModeChange*>( ev);
        ArnItemNet*  itemNet = static_cast<ArnItemNet*>( static_cast<ArnBasicItem*>( e->target()));
        if (!itemNet)  break;  // No target, deleted/closed ...

        // qDebug() << "ArnSync ArnEvModeChange: path=" << e->path() << " mode=" << e->mode()
        //          << " inItemPath=" << itemNet->path();
        if (!itemNet->isFolder())
            itemModeUpdater( itemNet);
        break;
    }
    case ArnEvent::Idx::Monitor:
    {
        ArnEvMonitor*  e = static_cast<ArnEvMonitor*>( ev);
        ArnItemNet*  itemNet = static_cast<ArnItemNet*>( static_cast<ArnBasicItem*>( e->target()));
        if (!itemNet)  break;  // No target, deleted/closed ...

        // qDebug() << "ArnSync Ev Monitor: type=" << ArnMonEventType::txt().getTxt( e->monEvType())
        //          << " data=" << e->data() << " isLocal=" << e->isLocal()
        //          << " isMon=" << itemNet->isMonitor() << " target=" << itemNet->path();
        if (e->sessionHandler() == _sessionHandler)  // Event is for this session
            doArnMonEvent( e->monEvType(), e->data(), e->isLocal(), itemNet);
        break;
    }
    case ArnEvent::Idx::Retired:
    {
        ArnEvRetired*  e = static_cast<ArnEvRetired*>( ev);
        ArnItemNet*  itemNet = static_cast<ArnItemNet*>( static_cast<ArnBasicItem*>( e->target()));
        if (!itemNet)  break;  // No target, deleted/closed ...

        if (itemNet->isMonitor()) {
            QString  destroyPath = e->isBelow() ? e->startPath() : itemNet->path();
            // qDebug() << "ArnSync Ev Retired: path=" << destroyPath << " inPath=" << itemNet->path();
            doArnMonEvent( ArnMonEventType::ItemDeleted, destroyPath.toUtf8(), true, itemNet);
        }

        if (!e->isBelow()) {  // Retire is to this item
            if (Arn::debugLinkDestroy)  qDebug() << "itemRemove: netId=" << itemNet->netId() << " path=" << itemNet->path();
            removeItemNetRefs( itemNet);
            destroyToFluxQue( itemNet);  // This queue contains text not the itemNet
            delete itemNet;
            e->setTarget( arnNullptr);  // Target is now deleted
        }
        break;
    }
    default:
        break;
    }

    ArnBasicItemEventHandler::defaultEvent( ev);
}
