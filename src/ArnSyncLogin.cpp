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

#include "ArnSyncLogin.hpp"
#include "ArnInc/ArnLib.hpp"
#include <QCryptographicHash>
#if QT_VERSION >= 0x050500
# include <QMessageAuthenticationCode>
#endif
#include <QHostAddress>
#include <QString>
#include <QDebug>

#define ARN_LOGINFAIL_TABMAX  4096


ArnSyncLogin::ArnSyncLogin()
{
    _delayStepMs          = 2000;
    _delayMaxMs           = 60000;
    _delayForgetMs        = 15 * 60 * 1000;
    _delayFailsBeforeGrow = 10;
    _keyRounds            = Arn::loginKeyRoundsDefault;
    _clock.start();
}


void  ArnSyncLogin::addAccess( const QString& userName, const QString& password, Arn::Allow allow)
{
    AccessSlot  accessSlot;
    accessSlot.userName = userName;
    accessSlot.pwHash   = isPwHash( password) ? password : passwordHash( password);
    accessSlot.allow    = allow;
    if (allow.is( allow.Write))
        accessSlot.allow.set( allow.Read);  // Write implies Read, synced objects send values back

    _accessTab.insert( userName, accessSlot);
}


const ArnSyncLogin::AccessSlot*  ArnSyncLogin::findAccess( const QString& userName)
{
    if (!_accessTab.contains( userName))  return 0;

    return &_accessTab[ userName];
}


//// Security version 2 login key for a user, computed at first use and then cached
QByteArray  ArnSyncLogin::accessKeyV2( const QString& userName, int rounds)
{
    if (!_accessTab.contains( userName))  return QByteArray();

    AccessSlot&  slot = _accessTab[ userName];
    if (slot.keyV2.isEmpty() || (slot.keyV2Rounds != rounds)) {
        slot.keyV2       = pwKeyV2( userName, slot.pwHash, rounds);
        slot.keyV2Rounds = rounds;
    }
    return slot.keyV2;
}


//// Key stretching rounds sent to clients at login start (server side)
void  ArnSyncLogin::setKeyRounds( int rounds)
{
    _keyRounds = qBound( 1, rounds, Arn::loginKeyRoundsMax);
}


int  ArnSyncLogin::keyRounds()  const
{
    return _keyRounds;
}


QByteArray ArnSyncLogin::pwHashXchg(uint saltA, uint saltB, const QString& password)
{
    QByteArray  pwSalted = password.toUtf8()
                         + "." + QByteArray::number( saltA, 16)
                         + "." + QByteArray::number( saltB, 16);

    QCryptographicHash  hasher( QCryptographicHash::Sha1);
    hasher.addData( pwSalted);
    return hasher.result().toHex();
}


//// Login proof for security version 2, HMAC-SHA256 keyed by the stretched password key (pwKeyV2)
//// label is direction & type of proof, fp is the server certificate fingerprint (can be empty)
QByteArray  ArnSyncLogin::pwHashXchg2( const QByteArray& label, uint saltA, uint saltB,
                                       const QByteArray& keyV2, const QByteArray& fp)
{
#if QT_VERSION >= 0x050500
    QByteArray  msg = label
                    + "." + QByteArray::number( saltA, 16)
                    + "." + QByteArray::number( saltB, 16)
                    + "." + fp;

    if (keyV2.isEmpty())  return QByteArray();  // No key, never matches a valid proof
    return QMessageAuthenticationCode::hash( msg, keyV2, QCryptographicHash::Sha256).toHex();
#else
    Q_UNUSED(label)  Q_UNUSED(saltA)  Q_UNUSED(saltB)  Q_UNUSED(keyV2)  Q_UNUSED(fp)
    return QByteArray();  // Not supported, never matches a valid proof
#endif
}


//// Security version 2 login key, the hashed password stretched to make offline guessing slow
QByteArray  ArnSyncLogin::pwKeyV2( const QString& userName, const QString& pwHash, int rounds)
{
    return pbkdf2Sha256( pwHash.toUtf8(), "ArnLib.v2:" + userName.toUtf8(), rounds, 32);
}


//// PBKDF2 with HMAC-SHA256 (RFC 8018), empty result when not supported (Qt < 5.5)
QByteArray  ArnSyncLogin::pbkdf2Sha256( const QByteArray& pw, const QByteArray& salt, int rounds, int dkLen)
{
#if QT_VERSION >= 0x050500
    QMessageAuthenticationCode  mac( QCryptographicHash::Sha256, pw);
    QByteArray  dk;
    for (quint32 block = 1; dk.size() < dkLen; ++block) {
        QByteArray  blockNr( 4, 0);
        blockNr[0] = char( (block >> 24) & 0xff);
        blockNr[1] = char( (block >> 16) & 0xff);
        blockNr[2] = char( (block >>  8) & 0xff);
        blockNr[3] = char(  block        & 0xff);

        mac.reset();
        mac.addData( salt);
        mac.addData( blockNr);
        QByteArray  u = mac.result();
        QByteArray  t = u;
        for (int i = 1; i < rounds; ++i) {
            mac.reset();
            mac.addData( u);
            u = mac.result();
            for (int j = 0; j < t.size(); ++j)
                t[j] = char( t.at(j) ^ u.at(j));
        }
        dk += t;
    }
    return dk.left( dkLen);
#else
    Q_UNUSED(pw)  Q_UNUSED(salt)  Q_UNUSED(rounds)  Q_UNUSED(dkLen)
    return QByteArray();
#endif
}


QString  ArnSyncLogin::passwordHash( const QString& password)
{
    QCryptographicHash  hasher( QCryptographicHash::Sha1);
    hasher.addData( password.toUtf8());
    QByteArray  pwHashed = hasher.result().toBase64();
    pwHashed.chop(1);  // Remove filler "="
    pwHashed = "{" + pwHashed + "}";
    return QString::fromLatin1( pwHashed.constData(), pwHashed.size());
}


bool  ArnSyncLogin::isPwHash( const QString& password)
{
    return password.startsWith("{") && password.endsWith("}");
}



//// Compare login proofs in constant time (no early exit on first difference)
bool  ArnSyncLogin::isEqualProof( const QByteArray& a, const QByteArray& b)
{
    if (a.size() != b.size())  return false;

    uchar  diff = 0;
    for (int i = 0; i < a.size(); ++i)
        diff |= uchar( a.at(i) ^ b.at(i));
    return diff == 0;
}


//// Key for the login delay table: IPv4 address, or IPv6 /64 network
QString  ArnSyncLogin::addrKey( const QHostAddress& addr)
{
#if QT_VERSION >= 0x050000
    bool  isIpv4 = false;
    quint32  ipv4 = addr.toIPv4Address( &isIpv4);  // Also IPv4-mapped IPv6
    if (isIpv4)
        return QHostAddress( ipv4).toString();
#else
    if (addr.protocol() == QAbstractSocket::IPv4Protocol)
        return addr.toString();
#endif
    if (addr.protocol() != QAbstractSocket::IPv6Protocol)
        return addr.toString();

    Q_IPV6ADDR  ipv6 = addr.toIPv6Address();
    QByteArray  net( reinterpret_cast<const char*>( &ipv6[0]), 8);  // The /64 network
    return QString::fromLatin1( net.toHex()) + "::/64";
}


//// Wait time before the next login from this address may start, 0 = now
int  ArnSyncLogin::loginWaitMs( const QString& key)
{
    FailSlot*  slot = findFailSlot( key);
    if (!slot || (slot->fails == 0))  return 0;

    qint64  wait = slot->nextSlot - now();
    return wait > 0 ? int( wait) : 0;
}


//// A login from this address starts now, next one must wait a step
void  ArnSyncLogin::takeLoginSlot( const QString& key)
{
    FailSlot*  slot = findFailSlot( key);
    if (!slot || (slot->fails == 0))  return;  // No failures, no delay

    slot->nextSlot = now() + stepMs( slot->fails);
}


void  ArnSyncLogin::loginFailed( const QString& key)
{
    FailSlot*  slot = findFailSlot( key);
    if (!slot) {
        if (_failTab.size() >= ARN_LOGINFAIL_TABMAX)
            purgeFailTab();
        slot = &_failTab[ key];
    }

    qint64  t = now();
    ++slot->fails;
    slot->lastFail = t;
    slot->nextSlot = qMax( slot->nextSlot, t + stepMs( slot->fails));
}


void  ArnSyncLogin::loginOk( const QString& key)
{
    _failTab.remove( key);
}


//// Only for test, defaults: 2000, 60000, 900000, 10
void  ArnSyncLogin::setLoginDelayTiming( int stepMs, int maxMs, int forgetMs, int failsBeforeGrow)
{
    _delayStepMs          = stepMs;
    _delayMaxMs           = maxMs;
    _delayForgetMs        = forgetMs;
    _delayFailsBeforeGrow = failsBeforeGrow;
}


qint64  ArnSyncLogin::now()
{
    return _clock.elapsed();
}


//// Fixed step until failsBeforeGrow, then doubled for each further failure up to max
int  ArnSyncLogin::stepMs( int fails)  const
{
    qint64  step = _delayStepMs;
    for (int i = _delayFailsBeforeGrow; (i < fails) && (step < _delayMaxMs); ++i)
        step *= 2;
    return int( qMin( step, qint64( _delayMaxMs)));
}


//// Find slot for address, a slot without failure for forgetMs is removed
ArnSyncLogin::FailSlot*  ArnSyncLogin::findFailSlot( const QString& key)
{
    QHash<QString,FailSlot>::iterator  i = _failTab.find( key);
    if (i == _failTab.end())  return arnNullptr;

    if (now() - i.value().lastFail > _delayForgetMs) {
        _failTab.erase( i);
        return arnNullptr;
    }
    return &i.value();
}


//// Table is full: remove forgotten slots, if still full remove the slot with oldest failure
void  ArnSyncLogin::purgeFailTab()
{
    qint64  t = now();
    QHash<QString,FailSlot>::iterator  i = _failTab.begin();
    while (i != _failTab.end()) {
        if (t - i.value().lastFail > _delayForgetMs)
            i = _failTab.erase( i);
        else
            ++i;
    }
    if (_failTab.size() < ARN_LOGINFAIL_TABMAX)  return;

    QString  oldestKey;
    qint64  oldestFail = t + 1;
    for (i = _failTab.begin(); i != _failTab.end(); ++i) {
        if (i.value().lastFail < oldestFail) {
            oldestFail = i.value().lastFail;
            oldestKey  = i.key();
        }
    }
    _failTab.remove( oldestKey);
}
