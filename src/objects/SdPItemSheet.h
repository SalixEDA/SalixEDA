/*
Project "Electronic schematic and pcb CAD"
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev S.

Web
  www.SalixEDA.org

Description
  Graphical schematic sheet presentation
*/
#ifndef SDPITEMSHEET_H
#define SDPITEMSHEET_H

#include "SdProjectItem.h"

#define SD_TYPE_SHEET "Sheet"

#define SD_SHEET_INDEX_PARAM "{sindex}" //Sheet index in sheet parameters table

class SdPItemPlate;
class SdGraphNetWire;

class SdPItemSheet : public SdProjectItem
  {
    int         mSheetIndex; //!< Sheet index
  public:
    SdPItemSheet();

    //get net by its name
    bool                   isNetPresent( const QString name );

    //Rename net. Both simple rename and union two nets
    void                   netRename( const QString oldName, const QString newName, SdUndo *undo );

    //Information about wire segment moving to make connection to pin
    void                   netWirePlace( SdGraphNetWire *wire, SdUndo *undo );

    //Information about wire segment delete to remove connection from pin
    void                   netWireDelete(SdGraphNetWire *wire, SdUndo *undo );

    //Get net name in point
    bool                   getNetFromPoint( SdPoint p, QString &dest );

    //Get visual sheet index
    int                    getSheetIndex() const
      {
      QString val;
      paramGet( QString(SD_SHEET_INDEX_PARAM), val );
      return val.toInt();
      }

    //Set visual sheet index
    void                   setSheetIndex( int index, SdUndo *undo ) { paramSet( QString(SD_SHEET_INDEX_PARAM), QString::number( index ), undo ); }

    //Get plate from point. Plate may be default pcb or pcb of area
    SdPItemPlate          *getPlate( SdPoint p );

    //Accumulate to selector element linked with point and net name
    void                   accumLinked( SdPoint a, SdPoint b, const QString netName, SdSelector *selector, SdUndo *undo );

    // SdObject interface
  public:
    virtual QString        getType() const override;
    virtual SdClass        getClass() const override;
    virtual void           detach(SdUndo *undo) override;

    // SdProjectItem interface
  public:
    virtual QString        getIconName() const override;
    virtual quint64        getAcceptedObjectsMask() const override;

    //!
    //! \brief postInsertObjects Post-operations after inserting objects
    //! \param offset            Object offset
    //! \param dest              Selector containing the inserted objects (copies of the original objects)
    //!
    virtual void           postInsertObjects( SdPoint offset, SdSelector *dest ) override;

  protected:
    //!
    //! \brief paramGetVariable Computed parameters
    //! \param key              Key of parameter
    //! \param val              Result value of parameter
    //! \return                 true if parameter found
    //!
    virtual bool           paramGetVariable( const QString &key, QString &val ) const override;

    friend class SdPasCadImport;

  };

using SdPItemSheetSdp = SdPtr<SdPItemSheet>;

#endif // SDPITEMSHEET_H
