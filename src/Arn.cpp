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

#include "ArnInc/Arn.hpp"
#include "ArnInc/ArnLib.hpp"
#include "ArnInc/ArnCompat.hpp"
#include <QUuid>
#include <QStringList>
#include <qnumeric.h>  // <QtNumeric> does not exist in Qt4
#include <limits>
#if QT_VERSION >= QT_VERSION_CHECK( 5, 10, 0)
  #include <QRandomGenerator>
#endif



namespace Arn {

const QString  pathLocal           = "/Local/";  // Must be absolute (full) path
const QString  pathLocalSys        = "Sys/";
const QString  pathDiscover        = "Sys/Discover/";
const QString  pathDiscoverThis    = "Sys/Discover/This/";
const QString  pathDiscoverConnect = "Sys/Discover/Connect/";
const QString  pathServer          = "Sys/Server/";
const QString  pathServerSessions  = "Sys/Server/Sessions/";


QString  convertName( const QString& name, NameF nameF)
{
    bool  isFolderMarked = name.endsWith('/');
    QString  baseName = name.left( name.size() - int( isFolderMarked));  // remove any foldermark

    QString  retVal = convertBaseName( baseName, nameF);
    if (isFolderMarked && !nameF.is(( nameF.NoFolderMark)))
        retVal += '/';  // Restore previous foldermark

    return retVal;
}


#ifndef DOXYGEN_SKIP
QString  convertBaseName( const QString& name, NameF nameF)
{
    QString  retVal("");

    if (name.isEmpty() && !nameF.is( nameF.EmptyOk))
        retVal = '@';
    else if ((name != "@") || !nameF.is( nameF.EmptyOk))
        retVal = name;

    return retVal;
}
#endif


QString  fullPath( const QString& path)
{
    if (path.startsWith('/'))  return path;

    return Arn::pathLocal + path;
}


QString  itemName( const QString& path)
{
    int  from = path.endsWith('/') ? -2 : -1;
    int  pos = path.lastIndexOf('/', from);

    if (pos < 0)  return path;
    return Arn::convertName( path.mid( pos + 1));
}


QString  childPath( const QString& parentPath, const QString& posterityPath)
{
    QString  parentPath_ = parentPath;
    if (!parentPath_.endsWith('/'))  parentPath_ += '/';
    if (!posterityPath.startsWith( parentPath_))  return QString();  // Null, posterity not belonging tp parent

    int  i = posterityPath.indexOf('/', parentPath_.size());
    if (i >= 0)  // The child part has folder(s)
        return posterityPath.left(i + 1);
    else
        return posterityPath;
}


QString  changeBasePath( const QString& oldBasePath, const QString& newBasePath, const QString& path)
{
    QString  oldBasePath_ = oldBasePath;
    if (!oldBasePath_.endsWith('/'))  oldBasePath_ += '/';
    QString  newBasePath_ = newBasePath;
    if (!newBasePath_.endsWith('/'))  newBasePath_ += '/';

    if (newBasePath_ == oldBasePath_)  return path;  // No change wanted
    if (!path.startsWith( oldBasePath_))  return path;  // Path not belonging tp old base path

    return newBasePath_ + path.mid( oldBasePath_.size());
}


QString  makePath( const QString& parentPath, const QString& itemName)
{
    QString  parentPath_ = parentPath;
    if (!parentPath_.endsWith('/'))  parentPath_ += '/';

    return parentPath_ + Arn::convertName( itemName, Arn::NameF::EmptyOk);
}


QString  addPath( const QString& parentPath, const QString& childRelPath, Arn::NameF nameF)
{
    QString  retPath = parentPath;
    if (!retPath.endsWith('/'))
        retPath += '/';
    retPath += childRelPath;

    return convertPath( retPath, nameF);
}


QString  convertPath( const QString& path, Arn::NameF nameF)
{
    nameF.set( nameF.NoFolderMark, false);  // Foldermark '/' must be ...
    if (nameF.is( nameF.Relative))
        nameF.set( nameF.EmptyOk, false);   // Relative implicates no emty links

    QString  retPath;
    if (!nameF.is( nameF.Relative))
        retPath += '/';  // Start of absolute path

    QString  pathNorm = path.trimmed();
    bool  isFolder = pathNorm.isEmpty() || pathNorm.endsWith("/");
    if (isFolder && !pathNorm.isEmpty())
        pathNorm.resize( pathNorm.size() - 1);  // Remove '/' at end  (Also root become "")

    QStringList  linkNames = pathNorm.split("/");
    bool needSeparator = false;

    for (int i = 0; i < linkNames.size(); i++) {
        QString  linkName = linkNames.at(i);
        if (linkName.isEmpty()  &&  i == 0)  // If link is root, go for next link
            continue;
        if (needSeparator)
            retPath += '/';  // Add link separator

        retPath += Arn::convertName( linkName, nameF);
        needSeparator = true;
    }
    if (isFolder && !pathNorm.isEmpty())  // Folder that is not root
        retPath += '/';  // Add folder mark

    return retPath;
}


QString  parentPath( const QString& path)
{
    QString  retPath = path;
    if (retPath.endsWith("/"))
        retPath.chop(1);
    if (!retPath.contains("/"))  return QString();  // Can't give a valid parent

    retPath.resize( retPath.lastIndexOf("/") + 1);
    return retPath;
}


QString  twinPath( const QString& path)
{
    if (path.endsWith('/'))  return path;  // Can't return twin for a folder

    if (path.endsWith('!'))  return path.left( path.size() - 1);
    return path + '!';
}


QString  providerPathIf( const QString& path, bool giveProviderPath)
{
    return (giveProviderPath == isProviderPath( path)) ? path : twinPath( path);
}


bool  isFolderPath( const QString& path)
{
    return path.endsWith('/');
}


bool  isProviderPath( const QString& path)
{
    return path.endsWith('!');
}


QString  uuidPath( const QString& path)
{
    QUuid  uuid = QUuid::createUuid();
    bool  isProvider = Arn::isProviderPath( path);

    QString  retVal = providerPathIf( path, false);  // Allways Requester path (no "!")
    retVal += uuid.toString();
    retVal = providerPathIf( retVal, isProvider);  // Restore original "!"

    return retVal;
}


QString  makeHostWithInfo( const QString& host, const QString& info)
{
    return host + ((info.isEmpty() || info == host) ? QString()
                                                    : ("  [" + info + "]"));
}


QString  hostFromHostWithInfo( const QString& hostWithInfo)
{
    QString  retVal = hostWithInfo;
    int  pos = retVal.indexOf(" ");
    if (pos >= 0)
        retVal.resize( pos);

    return retVal;
}


//// Truncated toward zero and clamped to the int range, NaN gives 0 and not ok
static int  realToIntD( double real, bool* isOk)
{
    bool  isNan = qIsNaN( real);
    if (isOk)
        *isOk = !isNan;
    if (isNan)
        return 0;
    if (real >= double( std::numeric_limits<int>::max()))
        return std::numeric_limits<int>::max();
    if (real <= double( std::numeric_limits<int>::min()))
        return std::numeric_limits<int>::min();
    return int( real);
}


int  realToInt( ARNREAL real, bool* isOk)
{
    return realToIntD( double( real), isOk);
}


//// Integer text, else real text as realToInt() (T is QByteArray or QString)
template <typename T>
static int  textToIntT( const T& txt, bool* isOk)
{
    bool  isOk2;
    int  retVal = txt.toInt( &isOk2);
    if (!isOk2) {  // Not integer text, try real text (as double, no float rounding of the text)
        double  real = txt.toDouble( &isOk2);
        retVal = isOk2 ? realToIntD( real, &isOk2) : 0;
    }
    if (isOk)
        *isOk = isOk2;
    return retVal;
}


int  textToInt( const QByteArray& txt, bool* isOk)
{
    return textToIntT( txt, isOk);
}


int  textToInt( const QString& txt, bool* isOk)
{
    return textToIntT( txt, isOk);
}


bool  isNullPtr( const void* ptr)
{
    return ptr == arnNullptr;
}


uint rand()
{
#if QT_VERSION >= QT_VERSION_CHECK( 5, 10, 0)
    return  QRandomGenerator::system()->generate();  // Cryptographically secure (OS source)
#else
    return qrand();  // Weak, see doc/int/improve_2026.md L8
#endif

}

}  // Arn::

