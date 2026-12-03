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

#ifndef ARNCOMPAT_HPP
#define ARNCOMPAT_HPP

#include "ArnInc/ArnLib_global.hpp"

#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0)
  #include <QRegularExpression>
  #include <QRecursiveMutex>
  #if defined (QT_GUI_LIB)
    #include <QRegularExpressionValidator>
  #endif
  #define ARN_RegExp   ArnRegExp
  #define ARN_RegExpValidator   QRegularExpressionValidator
  #define ARN_ToRegExp  toRegularExpression
  #define ARN_RecursiveMutex    QRecursiveMutex
  #define ARN_ModeRecursiveMutex
  #define ARN_SIZETYPE  qsizetype

//! QRegExp like api for QRegularExpression
/*! indexIn() stores the match used by cap(), as QRegExp does. An instance must not be
 *  shared between threads when matching.
 */
class ARNLIBSHARED_EXPORT ArnRegExp : public QRegularExpression
{
public:
    ArnRegExp();
    ArnRegExp( const QString& pattern);
    ArnRegExp( const QRegularExpression& re);

    int  indexIn( const QString& str)  const;
    QString  cap( int nth)  const;

private:
    mutable QRegularExpressionMatch  _regMatch;
};

#else
  #include <QRegExp>
  #include <QMutex>
  #if (QT_VERSION >= QT_VERSION_CHECK( 5, 0, 0)) && defined (QT_GUI_LIB)
    #include <QRegExpValidator>
  #endif
  #define ARN_RegExp   QRegExp
  #define ARN_RegExpValidator   QRegExpValidator
  #define ARN_ToRegExp  toRegExp
  #define ARN_RecursiveMutex    QMutex
  #define ARN_ModeRecursiveMutex    QMutex::Recursive
  #define ARN_SIZETYPE  int
#endif

#include <QVariant>
#include <QMetaType>
#include <QDataStream>

//! \cond ADV
//// Meta type and variant helpers, same call for Qt4/5/6 (no Qt6 deprecated api)
namespace Arn {

//! Type id from type name, 0 = unknown type
inline int  metaTypeId( const char* typeName)
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0)
    return QMetaType::fromName( typeName).id();
#else
    return QMetaType::type( typeName);
#endif
}

//! Type name from type id, null = unknown type
inline const char*  metaTypeName( int typeId)
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0)
    return QMetaType( typeId).name();
#else
    return QMetaType::typeName( typeId);
#endif
}

inline bool  variantConvert( QVariant& v, int typeId)
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0)
    return v.convert( QMetaType( typeId));
#else
    return v.convert( QVariant::Type( typeId));
#endif
}

inline bool  canConvertToString( const QVariant& v)
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0)
    return v.canConvert( QMetaType::fromType<QString>());
#else
    return v.canConvert( QVariant::String);
#endif
}

//! Default (or copy) constructed variant of type id
inline QVariant  variantOfType( int typeId)
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0)
    return QVariant( QMetaType( typeId));
#else
    return QVariant( QVariant::Type( typeId));
#endif
}

//! Create a copy of _copy_, or a value initialized (e.g. 0 for int) instance when _copy_ is null
inline void*  metaTypeCreate( int typeId, const void* copy = arnNullptr)
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0)
    return QMetaType( typeId).create( copy);
#else
    QVariant  def;
    if (!copy) {  // Qt4/5 create() leaves basic types (int ...) uninitialized, copy a default value
        def  = QVariant( QVariant::Type( typeId));
        copy = def.constData();
    }
#  if QT_VERSION >= QT_VERSION_CHECK( 5, 0, 0)
    return QMetaType::create( typeId, copy);
#  else
    return QMetaType::construct( typeId, copy);
#  endif
#endif
}

inline void  metaTypeDestroy( int typeId, void* data)
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0)
    QMetaType( typeId).destroy( data);
#else
    QMetaType::destroy( typeId, data);
#endif
}

inline bool  metaTypeLoad( QDataStream& stream, int typeId, void* data)
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0)
    return QMetaType( typeId).load( stream, data);
#else
    return QMetaType::load( stream, typeId, data);
#endif
}

inline bool  metaTypeSave( QDataStream& stream, int typeId, const void* data)
{
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0)
    return QMetaType( typeId).save( stream, data);
#else
    return QMetaType::save( stream, typeId, data);
#endif
}

}  // Arn::
//! \endcond

#endif // ARNCOMPAT_HPP
