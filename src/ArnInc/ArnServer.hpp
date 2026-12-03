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

#ifndef ARNSERVER_HPP
#define ARNSERVER_HPP

#include "ArnLib_global.hpp"
#include "Arn.hpp"
#include "MQFlags.hpp"
#include "XStringMap.hpp"
#include <QObject>
#include <QHostAddress>
#include <QMap>
#include <QStringList>

class ArnServerPrivate;
class ArnSync;
class ArnSyncLogin;
class ArnItemNetEar;
class ArnServer;
class QTcpServer;
class QSslSocket;
class QSslCertificate;
class QSslKey;


class ArnServerSession : public QObject
{
    Q_OBJECT
public:
    ArnServerSession( QSslSocket* socket, ArnServer* arnServer);

    QSslSocket*  socket()  const;
    Arn::XStringMap  remoteWhoIAm()  const;
    QString  loginUserName()  const;
    Arn::Allow  getAllow()  const;
    void  sendMessage( int type, const QByteArray& data = QByteArray());
    bool  getTraffic( quint64& in, quint64& out)  const;

signals:
    void  infoReceived( int type);
    void  loginCompleted();
    void  messageReceived( int type, const QByteArray& data);
    void  loginResult( const QString& user, const QHostAddress& addr, int result);

private slots:
    void  shutdown();
    void  doDestroyArnTree( const QString& path, bool isGlobal);
    void  onCommandDelete( const QString& path);
    void  doSyncStateChanged( int state);
    void  doLoginResult( const QString& user, int result);

private:
    QSslSocket*  _socket;
    ArnServer*  _arnServer;
    ArnSync*  _arnNetSync;
    ArnItemNetEar*  _arnNetEar;
};


//! Class for making an _Arn Server_.
/*!
[About Sharing Arn Data Objects](\ref gen_shareArnobj)

<b>Example usage</b> \n \code
    // In class declare
    ArnServer*  _server;

    // In class code
    _server = new ArnServer( ArnServer::Type::NetSync, this);
    _server->start();
\endcode
*/
class ARNLIBSHARED_EXPORT ArnServer : public QObject
{
    Q_OBJECT
    Q_DECLARE_PRIVATE(ArnServer)

public:
    struct Type {
        enum E {
            NetSync
        };
        MQ_DECLARE_ENUM( Type)
    };

    //! Result of a client login attempt, see loginResult()
    struct LoginResult {
        enum E {
            //! Login ok
            Ok          = 0,
            //! Unknown user or wrong password
            BadPassword = 1,
            //! Man in the middle attack, the client knows the password but the connection differs
            Attack      = 2,
            //! Security version not accepted, or the client did not accept the server
            Refused     = 3
        };
        MQ_DECLARE_ENUM( LoginResult)
    };

    //! Create an Arn _server_ object
    /*! \param[in] serverType For now only _NetSync_ is available.
     *  \param[in] parent
     */
    ArnServer( Type serverType, QObject *parent = arnNullptr);

    ~ArnServer();

    //! Start the Arn _server_
    /*! \param[in] port is the server port,
     *                  -1 gives Arn::defaultTcpPort, 0 gives [dynamic port](\ref gen_dynamicPort)
     *  \param[in] listenAddr is the interface address to listen for connections (default any)
     *  \note Only one start per ArnServer object, a start when already started is refused (error logged).
     *        A failed start (e.g. port in use) can be retried.
     */
    void  start( int port = -1, QHostAddress listenAddr = QHostAddress::Any);

    //! Port number of the Arn _server_
    /*! \retval is the port number.
     */
    int  port();

    //! Address of the interface used to listening for connections to the Arn _server_
    /*! \retval is the address (which usually is QHostAddress::Any).
     *  \see start()
     */
    QHostAddress  listenAddress();

    //! Add an access entry
    /*! This adds an entry to build an access table for the server. This access table
     *  restricts the operations of connected clients. Each client refer to one entry
     *  by its userName.
     *  Each entry must have a unique userName. Any equal userName is making the entry
     *  being replaced by the last added one.
     *  The password can be in clear text or a Hashed password which can be generated
     *  by ArnClient::passwordHash() (see also ArnBrowser Settings).
     *  \param[in] userName
     *  \param[in] password in clear text or Hashed
     *  \param[in] allow have flags defining allowed basic operations (write, delete ...).
     *             Write implies Read, as synced objects send their values back.
     */
    void  addAccess( const QString& userName, const QString& password, Arn::Allow allow);

    //! Get servers demand for login
    /*! If any of server or client demand login, it must be used.
     *  \retval true if server demand login.
     *  \see setDemandLogin()
     */
    bool  isDemandLogin()  const;

    //! Set servers demand for login
    /*! If any of server or client demand login, it must be used.
     *  \param[in] isDemandLogin true if server demand login.
     *  \see isDemandLogin()
     */
    void  setDemandLogin( bool isDemandLogin);

    //! Set the nets not demanding login
    /*! The net can be "localhost", "localnet", "any" or a subnet using syntax from
     *  QHostAddress::parseSubnet(). The "localnet" matches direct adresses on all of the
     *  available interfaces. The "any" will effectively turn off setDemandLogin().
     *  The "localhost" (also part of "localnet") matches IPv6 ::1 and IPv4 127.0.0.0/8.
     *  Entries that are not valid are logged (ArnError::Warning) and ignored.
     *  \param[in] noLoginNets is the list of no login nets,
     *                         e.g ("localhost" "192.168.1.0/255.255.255.0").
     *  \see noLoginNets()
     *  \see isDemandLoginNet()
     *  \see QHostAddress::parseSubnet()
     */
    void  setNoLoginNets( const QStringList& noLoginNets);

    //! Get the nets not demanding login
    /*! \return the nets not demanding login.
     *  \see setNoLoginNets()
     */
    QStringList  noLoginNets()  const;

    //! Return if a host address demands login
    /*! \param[in] remoteAddr is the tested host address.
     *  \retval false if the host address belongs to any net not demanding login
     *  \see setNoLoginNets()
     */
    bool  isDemandLoginNet( const QHostAddress& remoteAddr)  const;

    //! Set the server demand for encryption (policy)
    /*! Sets the policy for use of encryption from  server perspective.
     *  This must be used before connection is started.
     *  Default is Arn::EncryptPolicyPreferNo.
     *  \param[in] pol is the policy for encryption.
     */
    void  setEncryptPolicy( const Arn::EncryptPolicy& pol);

    //! Get the server demand for encryption (policy)
    /*! \return the policy for encryption.
     *  \see setEncryptPolicy()
     */
    Arn::EncryptPolicy  encryptPolicy()  const;

    //! Set the server lowest accepted security version
    /*! The used security version is negotiated as the highest version supported by
     *  both server and client. If this version is lower than the lowest accepted version
     *  of either side, the encryption and the login are refused, also when the connection
     *  is not encrypted. Sessions from noLoginNets (no login) use version 1 as lowest, and
     *  free paths are still readable without login.
     *
     *  This must be used before connection is started.
     *  Default is 1 (lowest). The value is limited to the range 1 to Arn::securityVerMax.
     *  \param[in] ver is the lowest accepted security version.
     *  \see Arn::securityVerMax
     */
    void  setSecurityVerMin( int ver);

    //! Get the server lowest accepted security version
    /*! \return the lowest accepted security version.
     *  \see setSecurityVerMin()
     */
    int  securityVerMin()  const;

    //! Set the key stretching rounds for the security version 2 login
    /*! The login key is stretched by PBKDF2-HMAC-SHA256, which makes guessing the
     *  password from a captured login slow. More rounds give slower guessing, but
     *  also a slower login: about 2.7 ms per 1000 rounds on a desktop PC, once per login
     *  at the client and once per user at the server.
     *
     *  The rounds are sent to the client at login start. A client accepts them from its
     *  lowest accepted rounds (default Arn::loginKeyRoundsDefault) up to Arn::loginKeyRoundsMax,
     *  otherwise the login is refused (client loginRequired() with code 5).
     *  The rounds can be raised at the server only, but lowering them below the default
     *  also needs ArnClient::setLoginKeyRoundsMin() at the clients.
     *
     *  Default is Arn::loginKeyRoundsDefault (10000). The value is limited to the range 1 to
     *  Arn::loginKeyRoundsMax. Security version 1 is not affected.
     *  \param[in] rounds is the key stretching rounds.
     *  \see ArnClient::setLoginKeyRoundsMin()
     */
    void  setLoginKeyRounds( int rounds);

    //! Get the key stretching rounds for the security version 2 login
    /*! \return the key stretching rounds.
     *  \see setLoginKeyRounds()
     */
    int  loginKeyRounds()  const;

    //! Set the highest received line size after login
    /*! Each received record (line) is limited in size, to stop a peer from filling the
     *  memory. This limit applies when the session is in normal state, i.e. after login
     *  or at once when no login is needed. Before that a fixed limit of
     *  Arn::receiveLineMaxPreLogin (1 MB) is used.
     *  When a limit is exceeded, the error is logged (ArnError::RecTooLong) and the
     *  connection is closed. Only new sessions get a changed value.
     *
     *  Default is Arn::receiveLineMaxDefault (64 MB). The value is limited to the range
     *  Arn::receiveLineMaxPreLogin to Arn::receiveLineMaxLimit (1 GB).
     *  \param[in] size is the highest received line size in bytes.
     *  \see ArnClient::setReceiveLineMax()
     */
    void  setReceiveLineMax( int size);

    //! Get the highest received line size after login
    /*! \return the highest received line size in bytes.
     *  \see setReceiveLineMax()
     */
    int  receiveLineMax()  const;

    //! Set the highest number of queued pipe records for each session
    /*! Pipe values (and other records like events and deletes) are queued while waiting
     *  to be sent to a client. When the client is slow, the queue grows.
     *  When the queue is full, the oldest record is dropped and the error is logged
     *  (ArnError::PipeQueueOverflow), once until the queue has been empty.
     *  Only new sessions get a changed value.
     *
     *  Default is Arn::pipeQueueMaxDefault (100000). Lowest value is 1.
     *  \param[in] count is the highest number of queued pipe records.
     *  \see ArnClient::setPipeQueueMax()
     */
    void  setPipeQueueMax( int count);

    //! Get the highest number of queued pipe records for each session
    /*! \return the highest number of queued pipe records.
     *  \see setPipeQueueMax()
     */
    int  pipeQueueMax()  const;

    //! Set an own (unique) server certificate instead of the built-in certificate
    /*! An own certificate makes security version 2 protect against man in the middle
     *  attacks: the login of each client is bound to the certificate, so a man in the
     *  middle can't relay the login. Clients need no setting, they don't store anything.
     *
     *  The protection applies when:
     *  - The connection uses login (not for noLoginNets).
     *  - At least server or client uses Arn::EncryptPolicy::MustHave.
     *
     *  With an own certificate, the login (and encryption) must use security version 2,
     *  also when the connection is not encrypted. The encryption policy, noLoginNets and
     *  free paths are applied as usual.
     *  Detected attacks are reported by loginResult() and ArnM::errorLog() with
     *  ArnError::MitmDetected.
     *
     *  The key is created once, e.g:
     *  \code
     *  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -days 36500 \
     *    -subj "/CN=ArnServer" -keyout arnserver.key.pem -out arnserver.cert.pem
     *  \endcode
     *  This must be used before connection is started.
     *  \param[in] cert is the server certificate.
     *  \param[in] key is the private key of the certificate.
     *  \see loadSslCertificate()
     *  \see hasOwnCertificate()
     */
    void  setSslCertificate( const QSslCertificate& cert, const QSslKey& key);

    //! Load an own (unique) server certificate from PEM files
    /*! \param[in] certFile is the certificate file.
     *  \param[in] keyFile is the private key file (RSA, EC or DSA, not encrypted).
     *  \retval false if the files can't be read or are not valid.
     *  \see setSslCertificate()
     */
    bool  loadSslCertificate( const QString& certFile, const QString& keyFile);

    //! Is an own (unique) server certificate used
    /*! \retval true if an own certificate is set.
     *  \see setSslCertificate()
     */
    bool  hasOwnCertificate()  const;

    //! Add a new "freePath"
    /*! A freePath can be used even if not logged in to an ArnServer that demands login.
     *  Also all children below freePath is free to use. Usage is restricted to read
     *  operations and alike from ArnServer to ArnClient.
     *  Setting a freePath at ArnServer gives the actual permision for read usage.
     *  All wanted freePaths must be added before ArnServer is started.
     *  \param[in] path is the freePath, eg "/Local/Sys/Legal/".
     *  \see freePaths()
     */
    void  addFreePath( const QString& path);

    //! Returns current list of freePaths.
    /*! The list of freePaths is used to give permision for read uasge of the paths.
     *  \return the freePath list.
     *  \see addFreePath()
     */
    QStringList  freePaths()  const;

    //! Set servers human readable identification information
    /*! This is used to identify the server.
     *  Standard keys to use are: Contact, Location, Description.
     *
     *  <b>Example usage</b> \n \code
     *  Arn::XStringMap  xsm;
     *  xsm.add("Contact",     "arn@arnas.se");
     *  xsm.add("Location",    "The Longhouse");
     *  xsm.add("Description", "Bring connection and integration to the people");
     *  _arnServer->setWhoIAm( xsm);
     *  \endcode
     *  \param[in] whoIAmXsm contains the information.
     *  \see remoteWhoIAm()
     */
    void  setWhoIAm( const Arn::XStringMap& whoIAmXsm);

    //! \cond ADV
    ArnSyncLogin*  arnLogin()  const;
    ArnServerSession*  getSession()  const;
    QByteArray  whoIAm()  const;
    int  securityVerMinUsed()  const;
    QSslCertificate  sslCertificate()  const;
    QSslKey  sslPrivateKey()  const;
    //! \endcond

signals:
    //! \cond ADV
    void  newSession();
    //! \endcond

    //! Signal emitted for each client login attempt
    /*! Can be used for logging, detecting password guessing and man in the middle attacks.
     *
     *  Failed logins (BadPassword or Attack) delay further logins from the same client
     *  address, also in new connections, see \ref gen_loginDelay "Login delay".
     *  \param[in] user is the user name given by the client.
     *  \param[in] addr is the address of the client.
     *  \param[in] result is the result of the login, see ArnServer::LoginResult.
     *  \see setSslCertificate()
     */
    void  loginResult( const QString& user, const QHostAddress& addr, int result);

    //! \cond ADV

protected:
    ArnServer( ArnServerPrivate& dd, QObject* parent);
    ArnServerPrivate* const  d_ptr;
    //! \endcond

private slots:
    void tcpConnection();

private:
};

#endif // ARNSERVER_HPP
