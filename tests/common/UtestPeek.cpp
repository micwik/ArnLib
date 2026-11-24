// Test-only access to ArnLib internals for regression tests.
// This is the only test file using "#define private public". It is compiled into the
// test programs only, never into ArnLib. Keep it small, prefer public api in tests.

#include <QtCore>
#include <QtNetwork>
#include <limits>
#define private public
#define protected public
#include <ArnInc/ArnBasicItem.hpp>
#include <ArnInc/ArnClient.hpp>
#include "ArnLink.hpp"
#include "ArnSync.hpp"
#include "private/ArnClient_p.hpp"
#undef private
#undef protected
#include "UtestCommon.hpp"


namespace UtPeek {

bool  remoteRegexSafe( const QByteArray& pattern)
{
    return ArnSync::isRemoteRegexSafe( pattern);
}


//// For each link from the item link to the root: true if it has a mutex
QList<bool>  linkChainHasMutex( ArnBasicItem* item)
{
    QList<bool>  ret;
    for (ArnLink* link = item->_link; link; link = link->_parent)
        ret += (link->_mutex != nullptr);
    return ret;
}


void  linkSetThreaded( ArnBasicItem* item)
{
    item->_link->setThreaded();
}


bool  linkIsMaster( ArnBasicItem* item)
{
    return item->_link && item->_link->syncMode().is( Arn::ObjectSyncMode::Master);
}


QSslConfiguration  clientSslConf( ArnClient* client)
{
    return client->d_ptr->_socket->sslConfiguration();
}


//// Data (without export code) of each record in the client pipe send queue
QStringList  clientPipeQueueData( ArnClient* client)
{
    ArnSync*  sync = client->d_ptr->_arnNetSync;
    QStringList  ret;
    for (int i = 0; i < sync->_fluxPipeQueue.size(); ++i) {
        Arn::XStringMap  xsm( sync->_fluxPipeQueue.at(i)->xString);
        QByteArray  data = xsm.value("data");
        if (!data.isEmpty() && (uchar( data.at(0)) < 32))  data.remove( 0, 1);  // Export code
        ret += QString::fromUtf8( data);
    }
    return ret;
}


//// Set the client queue numbers close to wrap
void  clientQueueNumNearMax( ArnClient* client)
{
    ArnSync*  sync = client->d_ptr->_arnNetSync;
    quint32  v = std::numeric_limits<quint32>::max() - 3;
    sync->_queueNumCount = v;
    sync->_queueNumDone  = v;  // Nothing pending, last sent = current
}

}  // UtPeek::
