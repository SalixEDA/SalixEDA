/*
Project "Electronic schematic and pcb CAD"
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev S.

Web
  www.SalixEDA.org

Description
  SdParamMap - base class providing a local parameter table (key-value string map)
  with undo support. Derived classes must implement setDirtyFlagForParamMap()
  to mark the owner state as modified when parameters change.

*/
#include "SdParamMap.h"
#include "SdUndo.h"



//!
//! \brief paramSet Set parameter value in the local table
//!                 A value which exactly repeats an inherited one is not stored
//!
void SdParamMap::paramSet(const QString &key, const QString &val, SdUndo *undo)
  {
  paramDeleteFromChildren( {key}, undo );

  QString inherited;
  const bool sameInherited = paramGetInherited( key, inherited ) && inherited == val;

  auto it = mParamTable.constFind( key );
  if( sameInherited ) {
    //Stored copy is now redundant
    if( it == mParamTable.constEnd() )
      return;
    if( undo != nullptr )
      undo->stringMapItem( &mParamTable, key );
    mParamTable.erase( it );
    return;
    }

  if( it != mParamTable.constEnd() && it.value() == val )
    return;

  if( undo != nullptr )
    undo->stringMapItem( &mParamTable, key );
  mParamTable.insert( key, val );
  }





//!
//! \brief paramDelete Delete parameter from the local table
//!
void SdParamMap::paramDelete(const QString &key, SdUndo *undo)
  {
  const QSet<QString> keys( {key} );
  paramDelete( keys, undo );
  }




//!
//! \brief paramDelete Delete parameter's set from the local table
//! \param keys        Set of parameters
//! \param undo        Undo system
//!
void SdParamMap::paramDelete(const QSet<QString> &keys, SdUndo *undo)
  {
  paramDeleteFromChildren( keys, undo );

  bool isComplexUndo = keys.count() > 4;
  if( isComplexUndo ) {
    if( undo != nullptr )
      undo->prop( &mParamTable ).post( [this]() { setDirtyFlagForParamMap(); } );
    }

  for( const QString &key : keys ) {
    auto it = mParamTable.constFind( key );
    if( it == mParamTable.constEnd() )
      continue;
    if( !isComplexUndo && undo != nullptr )
      undo->stringMapItem( &mParamTable, key );
    mParamTable.erase( it );
    }
  }





//!
//! \brief paramTableSet Replace the full local parameter table
//!                      Pairs which repeat inherited parameters are dropped
//!
void SdParamMap::paramTableSet(const SdStringMap &map, SdUndo *undo)
  {
  const QList<QString> keyList( map.keys() );
  const QSet<QString> keys( keyList.constBegin(), keyList.constEnd() );
  paramDeleteFromChildren( keys, undo );

  const SdStringMap clean = paramCleanInherited( map );
  if( undo != nullptr )
    undo->prop( &mParamTable ).post( [this]() { setDirtyFlagForParamMap(); } );
  mParamTable = clean;
  setDirtyFlagForParamMap();
  }





//!
//! \brief clearInherited Remove from the local table all parameters which exactly
//!                       repeat inherited ones
//!
void SdParamMap::clearInherited(SdUndo *undo)
  {
  const SdStringMap clean = paramCleanInherited( mParamTable );
  if( clean.count() == mParamTable.count() )
    return;
  if( undo != nullptr )
    undo->prop( &mParamTable ).post( [this]() { setDirtyFlagForParamMap(); } );
  mParamTable = clean;
  setDirtyFlagForParamMap();
  }





//!
//! \brief invalidParamNames Names of system parameters which must not be edited
//!
const QSet<QString> &SdParamMap::invalidParamNames()
  {
  static const QSet<QString> names {
    QStringLiteral("FILE_NAME")
    };
  return names;
  }
