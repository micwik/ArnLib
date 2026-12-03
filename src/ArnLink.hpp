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

#ifndef ARNLINK_HPP
#define ARNLINK_HPP

#include "ArnInc/ArnLib_global.hpp"
#include "ArnInc/ArnLinkHandle.hpp"
#include "ArnInc/Arn.hpp"
#include "ArnInc/ArnCoreItem.hpp"
#include "ArnInc/MQFlags.hpp"
#include "ArnInc/ArnCompat.hpp"
#include <QObject>
#include <QString>
#include <QVariant>
#include <QAtomicInt>
#include <QMutex>

struct ArnLinkValue;
class ArnEvent;
class ArnLink;

typedef QList<ArnLink*>  ArnLinkList;
typedef QList<ArnCoreItem*>  ArnCoreItemList;


//! \cond ADV
class ArnLink
{
    friend class ArnM;

public:
    struct RetireType {
        enum E {  // Warning limited number (ArnLink stores in bitfield)
            None,
            LeafLocal,
            LeafGlobal,
            Tree
        };
        MQ_DECLARE_ENUM( RetireType)
    };

    ~ArnLink();

    void  setValue( int value, int sendId = 0, bool useUncrossed = false);
    void  setValue( ARNREAL value, int sendId = 0, bool useUncrossed = false);
    void  setValue( const QString& value, int sendId = 0, bool useUncrossed = false,
                    const ArnLinkHandle& handleData = ArnLinkHandle::null());
    void  setValue( const QByteArray& value, int sendId = 0, bool useUncrossed = false,
                    const ArnLinkHandle& handleData = ArnLinkHandle::null());
    void  setValue( const QVariant& value, int sendId = 0, bool useUncrossed = false,
                    const ArnLinkHandle& handleData = ArnLinkHandle::null());
    void  setIgnoredValue( const ArnLinkHandle& handleData = ArnLinkHandle::null());

    void  setBits( int mask, int value, int sendId = 0, bool useUncrossed = false);
    void  addValue( int value, int sendId = 0, bool useUncrossed = false);
    void  addValue( ARNREAL value, int sendId = 0, bool useUncrossed = false);

    int  toInt( bool* isOk = arnNullptr);
    ARNREAL  toReal( bool* isOk = arnNullptr);
    QString  toString( bool* isOk = arnNullptr);
    QByteArray  toByteArray( bool* isOk = arnNullptr);
    QVariant  toVariant( bool* isOk = arnNullptr);

    Arn::DataType  type();

    QString  linkPath( Arn::NameF nameF = Arn::NameF::EmptyOk);
    QString  linkName( Arn::NameF nameF = Arn::NameF());
    uint  linkId()  const;
    bool  isFolder();

    void  sendArnEvent( ArnEvent* ev);
    void  addSyncMode( Arn::ObjectSyncMode syncMode);
    Arn::ObjectSyncMode  syncMode();
    Arn::ObjectMode  getMode();
    bool  isBiDirMode();
    void  setPipeMode( bool isPipeMode, bool alsoSetTwin = true);
    bool  isPipeMode();
    void  setSaveMode( bool isSaveMode);
    bool  isSaveMode();
    void  setAtomicOpProvider( bool isProvider);
    bool  isAtomicOpProvider()  const;
    bool  isProvider()  const;
    bool  isThreaded()  const;
    bool  isRetired();
    uint  retireType();
    ArnLink*  twinLink();
    ArnLink*  valueLink();
    ArnLink*  providerLink();
    ArnLink*  holderLink( bool useUncrossed);
    QString  twinName();
    bool  subscribe( ArnCoreItem* subscriber);
    bool  unsubscribe( ArnCoreItem* subscriber);
    void  deref();
    int  refCount();
    quint32 localUpdateCount();

    QString  objectName()  const;
    ArnLink*  parent()  const;
    const ArnLinkList&  children()  const;

    ARN_RecursiveMutex*  getMutex()  const;


protected:
    //// Will never be inherited, this section is separated for use by friend ArnM
    ArnLink( ArnLink* parent, const QString& name, Arn::LinkFlags flags);
    void  setupEnd( const QString& path, Arn::ObjectSyncMode syncMode, Arn::LinkFlags flags);
    void  setParent( ArnLink* parent);
    void  doModeChanged();
    ArnLink*  findLink( const QString& name);
    void  ref();
    void  setRefCount( int count);
    void  decZeroRefs();
    bool  isLastZeroRef();
    void  setRetired( RetireType retireType);
    void  doRetired( ArnLink* startLink, bool isGlobal);
    void  setThreaded();  // Only used in main thread
    void  lock();
    void  unlock();
    static QObject*  arnM( QObject* inArnM = arnNullptr);

    ArnLink*  _twin;   // Used for bidirectional functionality. Set once (ArnM::addTwin,
                       // both locked), then stable until destruction, read without lock

private:
    void  resetHave();
    void  needInt( bool* isOk = arnNullptr);
    void  needReal( bool* isOk = arnNullptr);
    void  doValueChanged( int sendId, const QByteArray* valueData = arnNullptr,
                          const ArnLinkHandle& handleData = ArnLinkHandle::null());
    void  sendEventsInThread( ArnEvent* ev, const ArnCoreItemList& recipients);
    void  sendEventsDirRoot( ArnEvent* ev, ArnLink* startLink);
    void  sendEventArnM( ArnEvent* ev);

    // Source for unique id to all ArnLink ..
    static QAtomicInt  _idCount;

    ARN_RecursiveMutex*  _mutex;  // Recursive: an alien thread ArnItemNet monitor sends on the same link
    ArnLinkValue*  _val;
    ArnCoreItemList*  _subscribeTab;
    ArnLink*  _parent;
    QString  _objectName;
    ArnLinkList*  _children;

    quint32  _id;
    volatile qint32  _refCount;

    volatile quint8   _syncMode;

    volatile quint8  _type;
    volatile quint8  _zeroRefCount;

    bool  _hasBeenSetup : 1;
    bool  _isFolder : 1;
    bool  _isProvider : 1;
    bool  _isAtomicOpProvider : 1;

    volatile bool  _isPipeMode : 1;
    volatile bool  _isSaveMode : 1;

    volatile bool  _isRetired : 1;
    volatile uint  _retireType : 2;

    volatile bool  _haveInt : 1;
    volatile bool  _haveReal : 1;
    volatile bool  _haveString : 1;
    volatile bool  _haveByteArray : 1;
    volatile bool  _haveVariant : 1;
};
//! \endcond

#endif // ARNLINK_HPP
