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

#ifndef ARNSYNCLOGIN_HPP
#define ARNSYNCLOGIN_HPP

#include "ArnInc/Arn.hpp"
#include <QMap>
#include <QHash>
#include <QElapsedTimer>

class QHostAddress;


//! \cond ADV
class ArnSyncLogin
{
public:
    struct AccessSlot {
        QString  userName;
        QString  pwHash;  // Hashed Password
        Arn::Allow  allow;
        QByteArray  keyV2;  // Cached security version 2 login key, empty = not computed
        int  keyV2Rounds;   // Key stretching rounds of the cached key
        AccessSlot() : keyV2Rounds(0)  {}
    };

    ArnSyncLogin();

    void  addAccess( const QString& userName, const QString& password, Arn::Allow allow);
    const AccessSlot*  findAccess( const QString& userName);
    QByteArray  accessKeyV2( const QString& userName, int rounds);
    void  setKeyRounds( int rounds);
    int  keyRounds()  const;

    static QByteArray  pwHashXchg( uint saltA, uint saltB, const QString& password);
    static QByteArray  pwHashXchg2( const QByteArray& label, uint saltA, uint saltB,
                                    const QByteArray& keyV2, const QByteArray& fp = QByteArray());
    static QByteArray  pwKeyV2( const QString& userName, const QString& pwHash, int rounds);
    static QByteArray  pbkdf2Sha256( const QByteArray& pw, const QByteArray& salt, int rounds, int dkLen);
    static QString  passwordHash( const QString& password);
    static bool  isPwHash( const QString& password);
    static bool  isEqualProof( const QByteArray& a, const QByteArray& b);

    //// Login delay per client address (server side), shared by all sessions
    static QString  addrKey( const QHostAddress& addr);
    int  loginWaitMs( const QString& key);
    void  takeLoginSlot( const QString& key);
    void  loginFailed( const QString& key);
    void  loginOk( const QString& key);
    void  setLoginDelayTiming( int stepMs, int maxMs, int forgetMs, int failsBeforeGrow);

private:
    struct FailSlot {
        int  fails;
        qint64  lastFail;
        qint64  nextSlot;
        FailSlot() : fails(0), lastFail(0), nextSlot(0)  {}
    };

    qint64  now();
    int  stepMs( int fails)  const;
    FailSlot*  findFailSlot( const QString& key);
    void  purgeFailTab();

    QMap<QString,AccessSlot>  _accessTab;
    QHash<QString,FailSlot>  _failTab;
    QElapsedTimer  _clock;
    int  _delayStepMs;
    int  _delayMaxMs;
    int  _delayForgetMs;
    int  _delayFailsBeforeGrow;
    int  _keyRounds;
};
//! \endcond

#endif // ARNSYNCLOGIN_HPP
