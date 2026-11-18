/*
Project "Electronic schematic and pcb CAD"
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev S.

Web
  www.SalixEDA.org

Description
  QMap<QString,QString> with utils
*/
#ifndef SDSTRINGMAP_H
#define SDSTRINGMAP_H

#include <QtGlobal>
#include <QString>
#include <QMap>
#include <QHash>

using SdStringMap = QMap<QString,QString>;

using SdStringHash = QHash<QString,QString>;


//!
//! \brief sdStringMapToMap Convert string hash into sorted string map
//!                         Use it for displaying params in a stable key order
//! \param hash             Hash to convert
//! \return                 Map with the same key/value pairs sorted by key
//!
inline QMap<QString,QString> sdStringMapToMap( const QHash<QString,QString> &hash )
  {
  QMap<QString,QString> map;
  for( const auto &[key,value] : hash.asKeyValueRange() )
    map.insert( key, value );
  return map;
  }


//!
//! \brief sdStringMapToMap Return string map as is
//!                         Overload for the case when SdStringMap is a QMap
//! \param map              Map to convert
//! \return                 The same map
//!
inline QMap<QString,QString> sdStringMapToMap( const QMap<QString,QString> &map )
  {
  return map;
  }


#endif // SDSTRINGMAP_H
