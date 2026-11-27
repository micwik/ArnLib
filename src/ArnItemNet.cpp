// Copyright (C) 2010-2022 Michael Wiklund.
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

#include "ArnItemNet.hpp"
#include "ArnLink.hpp"
#include "ArnInc/ArnMonEvent.hpp"
#include "ArnInc/ArnEvent.hpp"
#include "ArnInc/XStringMap.hpp"
#include "ArnInc/ArnLib.hpp"
#include <QCoreApplication>
#include <QThread>
#include <QTimer>
#include <QDebug>


void  ArnItemNet::init()
{
    _netId      = 0;
    _queueNum   = 0;
    _dirty      = false;
    _dirtyMode  = false;
    _disable    = false;
    _isMonitor  = false;
    _blockEcho  = false;
    _iniMaster  = false;
    _iniSlave   = false;
    _syncFlux   = false;
    _saveFlux   = false;
    _curEchoSeq = -1;
    _updateCountStop = 0;

    setUncrossed();
    setIgnoreSameValue( false);
}


ArnItemNet::ArnItemNet( void* sessionHandler)
{
    init();
    _sessionHandler = sessionHandler;
}


ArnItemNet::~ArnItemNet()
{
#if 0
    if (path() == "/") {
        qDebug() << "ArnItemNet destruct root: eventH=" << eventHandler() << " sessionH=" << _sessionHandler
                 << " isMon=" << _isMonitor << " netId=" << _netId
                 << " itemNet=" << this;
    }
#endif
}


bool  ArnItemNet::openWithFlags( const QString& path, Arn::LinkFlags linkFlags)
{
#if 0
    if (path == "/") {
        qDebug() << "ArnItemNet open root: eventH=" << eventHandler() << " sessionH=" << _sessionHandler
                 << " isMon=" << _isMonitor << " netId=" << _netId
                 << " itemNet=" << this;
    }
#endif

    return ArnBasicItem::openWithFlags( path, linkFlags);
}


void  ArnItemNet::setNetId( uint netId)
{
    _netId = netId;
}


uint  ArnItemNet::netId()  const
{
    return _netId;
}


void*  ArnItemNet::sessionHandler()  const
{
    return _sessionHandler;
}


void  ArnItemNet::addSyncModeString( const QByteArray& smode, bool linkShare)
{
    Arn::ObjectSyncMode  syncMode;

    setIniMaster(                       smode.contains("ima"));
    setIniSlave(                        smode.contains("isl"));
    bool isMaster                     = smode.contains("mas");
    isMaster |= _iniSlave;  // Implicitly is Master when iniSlave
    syncMode.set( syncMode.Master,      isMaster);
    syncMode.set( syncMode.AutoDestroy, smode.contains("autodestroy"));
    syncMode.set( syncMode.Monitor,     smode.contains("mon"));

    addSyncMode( syncMode, linkShare);
}


QByteArray  ArnItemNet::getSyncModeString()  const
{
    QByteArray  smode;
    Arn::ObjectSyncMode  syncMode = ArnBasicItem::syncMode();

    if (_iniSlave)                            smode += "isl ";
    else if (syncMode.is( syncMode.Master))   smode += "master ";  // Can be "mas" for remoteVer >= 3.0
    else if (_iniMaster)                      smode += "ima ";

    if  (syncMode.is( syncMode.AutoDestroy))  smode += "autodestroy ";
    if  (syncMode.is( syncMode.Monitor))      smode += "mon ";

    return smode.trimmed();
}


Arn::ObjectMode  ArnItemNet::stringToObjectMode( const QByteArray& modeString)
{
    Arn::ObjectMode  mode;
    if (modeString.contains('P'))  mode.set( mode.Pipe);
    if (modeString.contains('V'))  mode.set( mode.BiDir);  // Legacy
    if (modeString.contains('B'))  mode.set( mode.BiDir);
    if (modeString.contains('S'))  mode.set( mode.Save);

    return mode;
}


QByteArray  ArnItemNet::ObjectModeToString( Arn::ObjectMode mode)
{
    QByteArray  modeString;
    if (mode.is( mode.Pipe))   modeString += "P";
    if (mode.is( mode.BiDir))  modeString += "B";
    if (mode.is( mode.Save))   modeString += "S";

    return modeString;
}


void  ArnItemNet::setModeString( const QByteArray& modeString)
{
    Arn::ObjectMode  mode = stringToObjectMode( modeString);
    addMode( mode);
}


QByteArray  ArnItemNet::getModeString()  const
{
    Arn::ObjectMode  mode = getMode();
    return ObjectModeToString( mode);
}


/// Must be threaded
void  ArnItemNet::sendNewItemMonEvent( const QString& path, bool isOld)
{
    int  type = isOld ? ArnMonEventType::ItemFound : ArnMonEventType::ItemCreated;
    sendMonEvent( type, path.toUtf8(), true);
}


/// Must be threaded
void  ArnItemNet::sendMonEvent( int type, const QByteArray& data, bool isLocal)
{
    ArnEvMonitor  ev( type, data, isLocal, _sessionHandler);
    sendArnEventLink( &ev);
}


void  ArnItemNet::setBlockEcho( bool blockEcho)
{
    _blockEcho = blockEcho;
}


void  ArnItemNet::setDisable( bool disable)
{
    _disable = disable;
}


bool  ArnItemNet::isDisable()  const
{
    return _disable;
}


bool  ArnItemNet::isMonitor() const
{
    return _isMonitor;
}


void  ArnItemNet::setMonitor( bool isMonitor)
{
    _isMonitor = isMonitor;
}


void  ArnItemNet::setQueueNum( quint32 num)
{
    _queueNum = num;
}


quint32  ArnItemNet::queueNum()  const
{
    return _queueNum;
}


void  ArnItemNet::nextEchoSeq()
{
    _curEchoSeq = (_curEchoSeq + 1) % 100;
}


void ArnItemNet::resetEchoSeq()
{
    _curEchoSeq = -1;
}


void  ArnItemNet::setEchoSeq( qint8 echoSeq)
{
    _curEchoSeq = echoSeq;
}


qint8  ArnItemNet::echoSeq()  const
{
    return isBiDirMode() ? -1 : _curEchoSeq;
}


bool  ArnItemNet::isEchoSeqOld( qint8 receivedEchoSeq)
{
    if ((_curEchoSeq < 0) || (receivedEchoSeq < 0))  return false;
    return receivedEchoSeq != _curEchoSeq;
}


void  ArnItemNet::resetDirtyValue()
{
    _dirty     = false;
    _iniMaster = false;
    _iniSlave  = false;
    _syncFlux  = false;
    _saveFlux  = false;
    resetOnlyEcho();
}


void  ArnItemNet::resetDirtyMode()
{
    _dirtyMode = false;
}


bool  ArnItemNet::isDirtyValue()  const
{
    return _dirty;
}


bool  ArnItemNet::isDirtyMode()  const
{
    return _dirtyMode;
}


bool  ArnItemNet::isLeadValueUpdate()
{
    if (_dirty)  return false;

    _dirty = true;
    return true;
}


bool  ArnItemNet::isLeadModeUpdate()
{
    if (_dirtyMode)  return false;

    _dirtyMode = true;
    return true;
}


bool  ArnItemNet::isBlock( quint32 sendId)
{
    return (_blockEcho && (sendId == itemId()));  // Update was initiated from this Item, it can be blocked ...
}


void  ArnItemNet::setIniMaster( bool iniMaster)
{
    _iniMaster =  iniMaster;
    _iniSlave &= !iniMaster;
}


void  ArnItemNet::setIniSlave( bool iniSlave)
{
    _iniSlave   =  iniSlave;
    _iniMaster &= !iniSlave;
}


bool  ArnItemNet::isMasterAtStart()  const
{
    return !_iniSlave && (_iniMaster || isMaster());
}


void  ArnItemNet::setSyncFlux( bool isSyncFlux)
{
    _syncFlux = isSyncFlux;
}


bool  ArnItemNet::isSyncFlux()  const
{
    return _syncFlux;
}


void  ArnItemNet::setSaveFlux( bool saveFlux)
{
    _saveFlux = saveFlux;
}


bool  ArnItemNet::isSaveFlux()  const
{
    return _saveFlux;
}


quint32  ArnItemNet::localUpdateSinceStop()  const
{
    return localUpdateCount() - _updateCountStop;
}


void  ArnItemNet::onConnectStop()
{
    _updateCountStop = localUpdateCount();
}


void  ArnItemNet::arnEvent( QEvent* ev, bool isAlienThread)
{
    //// Must support threaded
    //// Monitor data is read first: from an alien thread the event is handed off (posted) by
    //// ArnBasicItem::arnEvent() and can then be deleted by the receiving thread at any time.
    //// From an alien thread this runs while the link is locked, the monitor send below locks
    //// the same link again (recursive link mutex).
    int  evIdx = ev->type() - ArnEvent::baseType();
    int  monType = -1;  // No monitor event to send
    QString  monPath;
    Arn::ObjectMode  monMode;
    if (_isMonitor && ArnEvent::isArnEvent( ev->type())) {
        if (evIdx == ArnEvent::Idx::LinkCreate) {
            ArnEvLinkCreate*  e = static_cast<ArnEvLinkCreate*>( ev);
            if (e->isLastLink()) {
                monType = ArnMonEventType::ItemCreated;
                monPath = e->path();
            }
        }
        else if (evIdx == ArnEvent::Idx::ModeChange) {
            ArnEvModeChange*  e = static_cast<ArnEvModeChange*>( ev);
            monType = ArnMonEventType::ItemModeChg;
            monPath = e->path();
            monMode = e->mode();
        }
    }

    ArnBasicItem::arnEvent( ev, isAlienThread);
    if (!isAlienThread && ArnEvent::isArnEvent( ev->type())) {  // Event is still ours
        ArnEvent* e = static_cast<ArnEvent*>( ev);
        if (!e->target())  return;  // This ArnItemNet has been deleted
    }

    //// Only for a Monitor
    if (monType == ArnMonEventType::ItemCreated) {
        // qDebug() << "ArnItemNet Mon create: path=" << monPath << " inPath=" << path();
        sendNewItemMonEvent( monPath);
    }
    else if (monType == ArnMonEventType::ItemModeChg) {
        Arn::XStringMap  xsm;
        xsm.add("path", monPath).add("mode", ObjectModeToString( monMode));
        // qDebug() << "ArnItemNet Mode change: data=" << xsm.toXString() << " inPath=" << path();
        sendMonEvent( ArnMonEventType::ItemModeChg, xsm.toXString(), true);
    }
}



ArnItemNetEar::ArnItemNetEar( QObject* parent)
    : ArnItem( parent)
{
    _reopenTries  = 0;
    _isAutoReopen = false;
}


void  ArnItemNetEar::setAutoReopen( bool isAutoReopen)
{
    _isAutoReopen = isAutoReopen;
}


/// The destroyed link can still be retired (an item in another thread not closed yet), try later
void  ArnItemNetEar::doReopen()
{
    if (isOpen() || _reopenPath.isEmpty())  return;

    Arn::LinkFlags  flags;
    flags.set( flags.CreateAllowed).set( flags.SilentError);
    if (openWithFlags( _reopenPath, flags)) {
        if (Arn::debugLinkDestroy)  qDebug() << "ArnItemNetEar reopened: path=" << _reopenPath;
        _reopenTries = 0;
        return;
    }
    ++_reopenTries;
    QTimer::singleShot( _reopenTries < 20 ? 50 : 1000, this, SLOT(doReopen()));
}


void  ArnItemNetEar::customEvent( QEvent* ev)
{
    // An inhibited event (target cleared at close) is stale, only the base handling
    if (ArnEvent::isArnEvent( ev->type()) && !static_cast<ArnEvent*>( ev)->target())
        return ArnItem::customEvent( ev);

    int  evIdx = ev->type() - ArnEvent::baseType();
    switch (evIdx) {
    case ArnEvent::Idx::LinkCreate:
    {
        ArnEvLinkCreate*  e = static_cast<ArnEvLinkCreate*>( ev);
        if (e->isLastLink() && e->isFolder()) {
            // qDebug() << "ArnItemNetEar create tree: path=" << e->path();
            emit arnTreeCreated( e->path());
        }
        break;
    }
    case ArnEvent::Idx::Retired:
    {
        ArnEvRetired*  e = static_cast<ArnEvRetired*>( ev);
        QString  destroyPath = e->isBelow() ? e->startPath() : path();
        if (Arn::debugLinkDestroy)  qDebug() << "ArnItemNetEar retired: path=" << destroyPath
                                             << " isGlobal=" << e->isGlobal()
                                             << "inPath=" << path();
        if (e->isStartFolder()) {
            emit arnTreeDestroyed( destroyPath, e->isGlobal());
        }
        if (_isAutoReopen && !e->isBelow() && isOpen()) {  // This link is destroyed, the ear is closed below
            _reopenPath  = path();
            _reopenTries = 0;
            QTimer::singleShot( 0, this, SLOT(doReopen()));
        }
        break;
    }
    default:;
    }

    return ArnItem::customEvent( ev);
}
