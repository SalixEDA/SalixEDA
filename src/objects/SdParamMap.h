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

  Reading is performed by the non-virtual paramGet(), which looks through
  the local table, computed variables and (in derived classes) the inherited
  parameter chain. Derived classes expose their inheritance sources by
  overriding paramHierarchyProvider().

*/
#ifndef SDPARAMMAP_H
#define SDPARAMMAP_H

#include "library/SdStringMap.h"

#include <QSet>
#include <functional>

class SdUndo;

class SdParamMap
  {
  protected:
    SdStringMap mParamTable; //!< Local parameter table storing key-value pairs

    //!
    //! \brief paramGetLocal Read parameter from the own local table only
    //!
    bool paramGetLocal( const QString &key, QString &val ) const
      {
      auto it = mParamTable.constFind( key );
      if( it == mParamTable.constEnd() )
        return false;
      val = it.value();
      return true;
      }

    //!
    //! \brief paramGetVariable Return computed (not stored) parameter
    //! \return                 true if the key is a computed parameter of this object
    //!
    virtual bool paramGetVariable( const QString &key, QString &val ) const
      { Q_UNUSED(key) Q_UNUSED(val) return false; }

    //!
    //! \brief paramHierarchyProvider Enumerate parameter providers (excluding this)
    //!                               in descending priority order.
    //! \param fun                    Called for each provider. Returning true stops
    //!                               the walk and makes this function return true.
    //! \return                       true if fun() returned true for some provider
    //!
    virtual bool paramHierarchyProvider( std::function<bool(const SdParamMap *map)> fun ) const
      { Q_UNUSED(fun) return false; }

    //!
    //! \brief paramGetInherited Look for parameter in sources other than this object
    //! \return                  true if the key is found
    //!
    bool paramGetInherited( const QString &key, QString &val ) const
      {
      return paramHierarchyProvider( [key,&val]( const SdParamMap *map ) -> bool {
        return map->paramGetLocal( key, val ) || map->paramGetVariable( key, val );
        } );
      }

    //!
    //! \brief paramCleanInherited Remove from map the pairs which exactly repeat
    //!                            an inherited parameter
    //!
    SdStringMap paramCleanInherited( const SdStringMap &map ) const
      {
      SdStringMap result;
      for( auto i = map.cbegin(); i != map.cend(); ++i ) {
        QString inherited;
        if( paramGetInherited( i.key(), inherited ) && inherited == i.value() )
          continue;
        result.insert( i.key(), i.value() );
        }
      return result;
      }


    //!
    //! \brief paramDeleteFromChildren Clear keys in all local tables of all children
    //! \param keys                    Set of keys
    //! \param undo                    Undo system
    //!
    virtual void paramDeleteFromChildren( const QSet<QString> &keys, SdUndo *undo )
      { Q_UNUSED(keys); Q_UNUSED(undo); }

  public:
    //!
    //! \brief paramGet Read parameter with respect to variables and inheritance
    //! \param key      Key of the parameter
    //! \param val      Destination for the value
    //! \return         true if the parameter is found (val may be empty)
    //!
    bool               paramGet( const QString &key, QString &val ) const
      {
      return paramGetLocal( key, val )
          || paramGetVariable( key, val )
          || paramGetInherited( key, val );
      }

    //!
    //! \brief paramTableGetInherited Collect inherited parameters from the hierarchy
    //! \return                       Table where the most priority source wins
    //!
    SdStringMap        paramTableGetInherited() const
      {
      SdStringMap result;
      paramHierarchyProvider( [&result]( const SdParamMap *map ) -> bool {
        //First source wins, so insert only keys not collected yet
        const SdStringMap &table = map->paramTableGet();
        for( auto i = table.cbegin(); i != table.cend(); ++i )
          if( !result.contains( i.key() ) )
            result.insert( i.key(), i.value() );
        return false;
        } );
      return result;
      }

    //!
    //! \brief paramSet Set parameter value in the local table
    //!                 Values equal to inherited ones are not stored
    //!
    void               paramSet( const QString &key, const QString &val, SdUndo *undo );

    //!
    //! \brief paramDelete Delete parameter from the local table
    //!
    void               paramDelete( const QString &key, SdUndo *undo );

    //!
    //! \brief paramDelete Delete parameter's set from the local table
    //! \param keys        Set of parameters
    //! \param undo        Undo system
    //!
    void               paramDelete( const QSet<QString> &keys, SdUndo *undo );

    //!
    //! \brief paramTableGet Get the full local parameter table
    //!
    const SdStringMap &paramTableGet() const { return mParamTable; }

    //!
    //! \brief paramTable Compatibility wrapper over paramTableGet()
    //!
    const SdStringMap &paramTable() const { return paramTableGet(); }

    //!
    //! \brief paramTableSet Replace the full local parameter table
    //!                      Values equal to inherited ones are not stored
    //!
    void               paramTableSet( const SdStringMap &map, SdUndo *undo );

    //!
    //! \brief clearInherited Remove from the local table all parameters which
    //!                       exactly repeat inherited ones. Intended for
    //!                       upgrading projects created before inheritance support.
    //!
    void               clearInherited( SdUndo *undo );

    //!
    //! \brief setDirtyFlagForParamMap Mark the owner state as modified after parameter changes
    //!
    virtual void       setDirtyFlagForParamMap() = 0;

    //!
    //! \brief invalidParamNames Names of system parameters which must not be edited
    //!
    static const QSet<QString> &invalidParamNames();
  };

#endif // SDPARAMMAP_H
