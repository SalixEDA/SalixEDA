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
//! \brief paramSet Set parameter value
//!                 1. Common parameter changes are propagated to all parts of the
//!                    distributed component
//!                 2. Value is set in the own local table
//!                 A value which exactly repeats an inherited one is not stored
//!
void SdParamMap::paramSet(const QString &key, const QString &val, SdUndo *undo)
  {
  //Propagate common parameter changes to all parts of the distributed component
  SdStringMap common({{key,val}});
  //common.insert( key, val );
  commonParamTableSet( common, this, undo, true );

  //Set parameter in the own local table
  paramSetLocal( key, val, undo );
  }



//!
//! \brief paramSetLocal Set parameter value in the own local table
//!                      A value which exactly repeats an inherited one is not stored
//!
void SdParamMap::paramSetLocal(const QString &key, const QString &val, SdUndo *undo)
  {
  paramDeleteFromChildren( {key}, undo );

  QString inherited;
  const bool sameInherited = paramGetInherited( key, inherited ) && inherited == val;

  auto it = mParamTable.find( key );
  if( sameInherited ) {
    //Stored copy is now redundant
    if( it == mParamTable.end() )
      return;
    if( undo != nullptr )
      undo->stringMapItem( &mParamTable, key );
    mParamTable.erase( it );
    setDirtyFlagForParamMap();
    return;
    }

  if( it != mParamTable.end() && it.value() == val )
    //New param is same as previous, so we do nothing
    return;

  if( undo != nullptr )
    undo->stringMapItem( &mParamTable, key );
  mParamTable.insert( key, val );
  setDirtyFlagForParamMap();
  }







//!
//! \brief commonParamTableSet Update common parameters of all parts of the distributed
//!                             component. Default implementation does nothing.
//!
void SdParamMap::commonParamTableSet( const SdStringMap &map, SdParamMap *initiator, SdUndo *undo, bool isRoot )
  {
  if( !isRoot && initiator != this ) {
    for( auto iter = map.cbegin(); iter != map.cend(); ++iter )
      paramSetLocal( iter.key(), iter.value(), undo );
    }
  }



//!
//! \brief commonParamDelete Delete common keys from all parts of the distributed
//!                          component. Default implementation does nothing.
//!
void SdParamMap::commonParamDelete(const QStringList &keys, SdParamMap *initiator, SdUndo *undo, bool isRoot )
  {
  if( !isRoot && initiator != this ) {
    paramDeleteLocal( keys, undo );
    }
  }





//!
//! \brief paramDelete Delete parameter from the local table
//!
void SdParamMap::paramDelete(const QString &key, SdUndo *undo)
  {
  QStringList keys({key});
  paramDelete( keys, undo );
  }




//!
//! \brief paramDelete Delete parameter's set
//!                 1. Common parameter deletions are propagated to all parts of the
//!                    distributed component
//!                 2. Keys are deleted from the own local table
//! \param keys        Set of parameters
//! \param undo        Undo system
//!
void SdParamMap::paramDelete(const QStringList &keys, SdUndo *undo)
  {
  //Propagate common parameter deletions to all parts of the distributed component
  commonParamDelete( keys, this, undo, true );

  //Delete keys from the own local table
  paramDeleteLocal( keys, undo );
  }



//!
//! \brief paramDeleteLocal Delete parameter's set from the own local table
//! \param keys        Set of keys
//! \param undo        Undo system
//!
void SdParamMap::paramDeleteLocal(const QStringList &keys, SdUndo *undo)
  {
  paramDeleteFromChildren( keys, undo );

  bool isComplexUndo = keys.count() > 4;
  if( isComplexUndo ) {
    if( undo != nullptr )
      undo->prop( &mParamTable ).post( [this]() { setDirtyFlagForParamMap(); } );
    }

  bool isDirty = false;
  for( const QString &key : keys ) {
    auto it = mParamTable.find( key );
    if( it == mParamTable.end() )
      continue;
    if( !isComplexUndo && undo != nullptr )
      undo->stringMapItem( &mParamTable, key );
    mParamTable.erase( it );
    isDirty = true;
    }

  if( isDirty )
    setDirtyFlagForParamMap();
  }





//!
//! \brief paramTableSet Replace the full local parameter table
//!                      1. Common parameter changes are propagated to all parts of the
//!                         distributed component
//!                      2. The own local table is replaced
//!                      Pairs which repeat inherited parameters are dropped
//!
void SdParamMap::paramTableSet(const SdStringMap &map, SdUndo *undo)
  {
  //Propagate common parameter changes to all parts of the distributed component
  commonParamTableSet( map, this, undo, true );

  //Replace the own local table
  paramDeleteFromChildren( map.keys(), undo );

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
