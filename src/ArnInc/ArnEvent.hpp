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

#ifndef ARNEVENT_HPP
#define ARNEVENT_HPP

#include "ArnInc/Arn.hpp"
#include "ArnInc/MQFlags.hpp"
#include "ArnInc/ArnCompat.hpp"
#include <QEvent>
#include <QString>
#include <QVariant>

class ArnLink;
class ArnLinkHandle;
class ArnEvent;
class QMutex;


class ArnEventIdx {
    Q_GADGET
    Q_ENUMS(E)
public:
    enum E {
        QtEvent     = -1,
        ValueChange = 0,
        AtomicOp,
        LinkCreate,
        ModeChange,
        Monitor,
        Retired,
        ZeroRef,
        RefChange,
        //! Max index
        N
    };
    MQ_DECLARE_ENUMTXT( ArnEventIdx)
};

class ArnAtomicOp {
    Q_GADGET
    Q_ENUMS(E)
public:
    enum E {
        None = 0,
        BitSet,
        AddInt,
        AddReal,
        //! Max index
        N
    };
    MQ_DECLARE_ENUMTXT( ArnAtomicOp)

    enum NS {NsEnum, NsCom};
    MQ_DECLARE_ENUM_NSTXT(
        { NsCom, BitSet,    "bs" },
        { NsCom, AddInt,    "+i" },
        { NsCom, AddReal,   "+r" },
        { NsCom, MQ_NSTXT_FILL_MISSING_FROM( NsEnum) }
    )
};


class ARNLIBSHARED_EXPORT ArnEvent : public QEvent
{
    void*  _target;
    ARN_RecursiveMutex*  _targetMutex;
    ArnEvent*  _targetNextPending;
    ArnEvent**  _targetPendingChain;

    void*  _spare;  // Can be used later as d-ptr

public:
    typedef ArnEventIdx  Idx;

    ArnEvent( QEvent::Type type);
    virtual  ~ArnEvent();

    static int  baseType( int setVal = -1);
    static bool  isArnEvent( int evType);
    static int  toIdx( QEvent::Type type);
    static QString  toString( QEvent::Type type);

    int  toIdx()  const;
    QString  toString()  const;

    virtual ArnEvent*  makeHeapClone() = 0;

    inline void*  target()  const
    { return _target;}

    void  setTarget( void* target);
    void  setTargetPendingChain( ArnEvent** targetPendingChain = arnNullptr);
    void  setTargetMutex( ARN_RecursiveMutex* targetMutex);
    void  inhibitPendingChain();

protected:
    ArnEvent*  copyOpt( const ArnEvent* other);
};


//! Link has been created
/*! The event carries copies of the link data (no link pointer), as a copy posted to another
 *  thread can be handled after the link is deleted.
 */
class ArnEvLinkCreate : public ArnEvent
{
    QString  _path;
    bool  _isFolder;
    bool  _isLastLink;

public:
    ArnEvLinkCreate( const QString& path, ArnLink* arnLink, bool isLastLink);
    ArnEvLinkCreate( const QString& path, bool isFolder, bool isLastLink);
    static QEvent::Type  type();
    virtual ArnEvent*  makeHeapClone();

    inline const QString&  path()  const
    { return _path;}

    inline bool  isFolder()  const
    { return _isFolder;}

    inline bool  isLastLink()  const
    { return _isLastLink;}
};


class ArnEvModeChange : public ArnEvent
{
    QString  _path;
    uint  _linkId;
    Arn::ObjectMode  _mode;

public:
    ArnEvModeChange( const QString& path, uint linkId, Arn::ObjectMode mode);
    static QEvent::Type  type();
    virtual ArnEvent*  makeHeapClone();

    inline const QString&  path()  const
    { return _path;}

    inline uint  linkId()  const
    { return _linkId;}

    inline Arn::ObjectMode  mode()  const
    { return _mode;}
};


class ArnEvMonitor : public ArnEvent
{
    int  _monEvType;
    QByteArray  _data;
    bool  _isLocal;
    void*  _sessionHandler;

public:
    ArnEvMonitor( int monEvType, const QByteArray& data, bool isLocal, void* sessionHandler);
    static QEvent::Type  type();
    virtual ArnEvent*  makeHeapClone();

    inline int  monEvType()  const
    { return _monEvType;}

    inline const QByteArray&  data()  const
    { return _data;}

    inline bool  isLocal()  const
    { return _isLocal;}

    inline void*  sessionHandler()  const
    { return _sessionHandler;}
};


//! Link is retired (destroyed)
/*! The event carries copies of the start link data (no link pointer), as a copy posted to
 *  another thread can be handled after the start link is deleted.
 */
class ArnEvRetired : public ArnEvent
{
    QString  _startPath;
    bool  _isStartFolder;
    bool  _isBelow;
    bool  _isGlobal;

public:
    ArnEvRetired( ArnLink* startLink, bool isBelow, bool isGlobal);
    ArnEvRetired( const QString& startPath, bool isStartFolder, bool isBelow, bool isGlobal);
    static QEvent::Type  type();
    virtual ArnEvent*  makeHeapClone();

    //! Path of the link where the destroy started
    inline const QString&  startPath()  const
    { return _startPath;}

    //! The destroy started at a folder (tree destroy)
    inline bool  isStartFolder()  const
    { return _isStartFolder;}

    inline bool  isBelow()  const
    { return _isBelow;}

    inline bool  isGlobal()  const
    { return _isGlobal;}
};


class ArnEvZeroRef : public ArnEvent
{
    ArnLink*  _arnLink;

public:
    ArnEvZeroRef( ArnLink* arnLink);
    static QEvent::Type  type();
    virtual ArnEvent*  makeHeapClone();

    inline ArnLink*  arnLink()  const
    { return _arnLink;}
};


class ArnEvValueChange : public ArnEvent
{
    int  _sendId;
    const QByteArray*  _valueData;
    const ArnLinkHandle*  _handleData;

public:
    ArnEvValueChange( int sendId, const QByteArray* valueData, const ArnLinkHandle& handleData);
    virtual  ~ArnEvValueChange();
    static QEvent::Type  type();
    virtual ArnEvent*  makeHeapClone();

    inline int  sendId()  const
    { return _sendId;}

    inline const QByteArray*  valueData()  const
    { return _valueData;}

    inline const ArnLinkHandle&  handleData()  const
    { return *_handleData;}
};


class ArnEvAtomicOp : public ArnEvent
{
public:
    typedef ArnAtomicOp  Op;

private:
    Op  _op;
    QVariant  _arg1;
    QVariant  _arg2;

public:
    ArnEvAtomicOp( int op, const QVariant& arg1, const QVariant& arg2);
    virtual  ~ArnEvAtomicOp();
    static QEvent::Type  type();
    virtual ArnEvent*  makeHeapClone();

    inline const Op&  op()  const
    { return _op;}

    inline const QVariant&  arg1()  const
    { return _arg1;}

    inline const QVariant&  arg2()  const
    { return _arg2;}
};


class ArnEvRefChange : public ArnEvent
{
    int  _refStep;

public:
    ArnEvRefChange( int refStep);
    virtual  ~ArnEvRefChange();
    static QEvent::Type  type();
    virtual ArnEvent*  makeHeapClone();

    inline int  refStep()  const
    { return _refStep;}
};

#endif // ARNEVENT_HPP
