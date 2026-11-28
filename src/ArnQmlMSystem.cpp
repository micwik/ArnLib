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

#include "ArnInc/ArnQmlMSystem.hpp"
#include <QFile>
#include <QUrl>
#include <QTextStream>
#include <QDebug>


namespace Arn {

//// A "file:" url gives its local file, anything else is used as a local file path
static QString  localFilePath( const QString& path)
{
    if (path.startsWith("file:", Qt::CaseInsensitive))
        return QUrl( path).toLocalFile();
    return path;
}


QmlMFileIO::QmlMFileIO( QObject* parent)
    : QObject( parent)
{
}


QString  QmlMFileIO::read()
{
    QString  path = localFilePath( _path);
    if (path.isEmpty()) {
        emit error("Invalid fileName=" + _path);
        return QString();
    }

    QFile  file( path);
    QString  fileContent;
    if (file.open(QIODevice::ReadOnly)) {
        QString  line;
        QTextStream  ts( &file);
        do {
            line = ts.readLine();
            fileContent += ((fileContent.size() > 0) && !line.isNull()) ? "\n" : "";
            fileContent += line;
         } while (!line.isNull());

        file.close();
    }
    else {
        emit error("Can't' open file, path=" + path);
        return QString();
    }
    return fileContent;
}


bool  QmlMFileIO::write( const QString& data)
{
    QString  path = localFilePath( _path);
    if (path.isEmpty())
        return false;

    QFile  file( path);
    if (!file.open(QFile::WriteOnly | QFile::Truncate))
        return false;

    QTextStream out( &file);
    out << data;
    out.flush();
    bool  isOk = (out.status() == QTextStream::Ok);  // E.g. disk full

    file.close();

    return isOk && (file.error() == QFile::NoError);
}


QByteArray  QmlMFileIO::readBytes()
{
    QString  path = localFilePath( _path);
    if (path.isEmpty()) {
        emit error("Invalid fileName=" + _path);
        return QByteArray();
    }

    QFile  file( path);
    QByteArray  fileContent;
    if (file.open( QIODevice::ReadOnly) ) {
        fileContent = file.readAll();
        file.close();
    }
    else {
        emit error("Can't' open file, path=" + path);
        return QByteArray();
    }
    return fileContent;
}


bool  QmlMFileIO::writeBytes( const QByteArray& data)
{
    QString  path = localFilePath( _path);
    if (path.isEmpty())
        return false;

    QFile  file( path);
    if (!file.open(QFile::WriteOnly | QFile::Truncate))
        return false;

    bool  isOk = (file.write( data) == data.size()) && file.flush();  // E.g. disk full

    file.close();

    return isOk && (file.error() == QFile::NoError);
}


QString  QmlMFileIO::path()
{
    return _path;
}


void  QmlMFileIO::setPath( const QString& path)
{
    _path = path;
    emit pathChanged( path);
}

}
