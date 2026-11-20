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

  For a distributed component (SdGraphPartImp and its sections SdGraphSymImp)
  every part keeps its own copy of common parameters and personal parameters
  in its local table mParamTable. Changes to common parameters are propagated
  to all parts of the component by virtual commonParamTableSet() and
  commonParamDelete() functions, which are called from paramSet(),
  paramTableSet() and paramDelete() with isRoot=true.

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
    bool              paramGetLocal( const QString &key, QString &val ) const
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
    virtual bool       paramGetVariable( const QString &key, QString &val ) const
      { Q_UNUSED(key) Q_UNUSED(val) return false; }


    //!
    //! \brief paramHierarchyProvider Enumerate parameter providers (excluding this)
    //!                               in descending priority order.
    //! \param fun                    Called for each provider. Returning true stops
    //!                               the walk and makes this function return true.
    //! \return                       true if fun() returned true for some provider
    //!
    virtual bool       paramHierarchyProvider( std::function<bool(const SdParamMap *map)> fun ) const
      { Q_UNUSED(fun) return false; }


    //!
    //! \brief paramGetInherited Look for parameter in sources other than this object
    //! \return                  true if the key is found
    //!
    bool               paramGetInherited( const QString &key, QString &val ) const
      {
      return paramHierarchyProvider( [key,&val]( const SdParamMap *map ) -> bool {
        return map->paramGetLocal( key, val ) || map->paramGetVariable( key, val );
        } );
      }


    //!
    //! \brief paramCleanInherited Remove from map the pairs which exactly repeat
    //!                            an inherited parameter
    //!
    SdStringMap        paramCleanInherited( const SdStringMap &map ) const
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
    virtual void       paramDeleteFromChildren( const QStringList &keys, SdUndo *undo )
      { Q_UNUSED(keys); Q_UNUSED(undo); }


    //!
    //! \brief paramSetLocal Set parameter value in the own local table
    //!                      Values equal to inherited ones are not stored
    //! \param key           Parameter key
    //! \param val           Parameter value
    //! \param undo          Undo system
    //!
    void               paramSetLocal( const QString &key, const QString &val, SdUndo *undo );


    //!
    //! \brief paramDeleteLocal Delete parameter's set from the own local table
    //! \param keys                    Set of keys
    //! \param undo                    Undo system
    //!
    void               paramDeleteLocal( const QStringList &keys, SdUndo *undo );


    //!
    //! \brief commonParamTableSet Update common parameters of all parts of the distributed
    //!                             component. Default implementation does nothing.
    //! \param map                     Common parameters to apply
    //! \param initiator               Part which initiated the change
    //! \param undo                    Undo system
    //! \param isRoot                  true when the change is initiated on this object,
    //!                                false when received from another part
    //!
    virtual void       commonParamTableSet( const SdStringMap &map, SdParamMap *initiator, SdUndo *undo, bool isRoot );


    //!
    //! \brief commonParamDelete Delete common keys from all parts of the distributed
    //!                          component. Default implementation does nothing.
    //! \param keys                    Keys of common parameters
    //! \param initiator               Part which initiated the deletion
    //! \param undo                    Undo system
    //! \param isRoot                  true when the deletion is initiated on this object,
    //!                                false when received from another part
    //!
    virtual void       commonParamDelete( const QStringList &keys, SdParamMap *initiator, SdUndo *undo, bool isRoot );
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
    void               paramDelete( const QStringList &keys, SdUndo *undo );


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
