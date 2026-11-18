/*
Project "Electronic schematic and pcb CAD"
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev S.

Web
  www.SalixEDA.org

Description
  Base for all project items
*/

#ifndef SDPROJECTITEM_H
#define SDPROJECTITEM_H

#include "SdContainerFile.h"
#include "SdPoint.h"
#include "SdSelector.h"
#include "SdPvStratum.h"

#include <QString>
#include <QOpenGLFunctions_2_0>


class SdProject;
class QTreeWidgetItem;
class SdGraphIdent;
class SdGraphValue;
class SdWEditorGraph;

class SdProjectItem : public SdContainerFile
  {
    bool                   mAuto;       //!< True if item inserted automatic as reference from other item
  protected:
    SdPoint                mOrigin;     //!< Origin for object
  public:
    QTreeWidgetItem       *mTreeItem;   //!< Correspond visual tree item
    QTreeWidgetItem       *m3dTreeItem; //!< Correspond visual tree item for 3d view (if present)

    SdProjectItem();

    //Information
    QString                getToolTip() const;
    SdProject             *getProject() const;
    SdUndo                *getUndo() const;
    virtual SdPvStratum    getStratum() const { return SdPvStratum(stmThrough); }
    //Set information and editing status
    void                   setTitle(const QString title, const QString undoTitle );
    void                   setUnicalTitle( const QString undoTitle );
    //Set editEnable flag. When needed - creation new object perhaps
    SdProjectItem         *setEditEnable(bool edit , const QString undoTitle);

    //!
    //! \brief publicSet Mark object as public
    //!
    virtual void           publicSet() override;

    //Get over rect
    SdRect                 getOverRect( SdClass classMask = dctAll );
    SdRect                 getVisibleOverRect( SdClass classMask = dctAll );

    //Object visual (graphical) identificator
    SdGraphIdent          *identGet();
    SdGraphIdent          *identCreate();

    //Object visual (graphical) value
    SdGraphValue          *valueGet();
    SdGraphValue          *valueCreate();


    //Origin point
    SdPoint                getOrigin() const { return mOrigin; }
    void                   setOrigin( const SdPoint org, SdUndo *undo );

    //Delete all item objects
    void                   clear();

    //Set layers usage
    virtual void           setLayerUsage();

    //Status creation flag for project.
    void                   setHand() { mAuto = false; }
    bool                   isAuto() const { return mAuto; }
    //Delete object if it is mAuto=true and no more reference to it
    void                   autoDelete( SdUndo *undo );

    virtual QString        getIconName() const = 0;
    virtual bool           is3dAllowed() const { return false; }
    virtual void           draw3d( QOpenGLFunctions_2_0 *f );
    virtual quint64        getAcceptedObjectsMask() const = 0;
    void                   insertObjects(SdPoint offset, SdSelector *sour, SdUndo *undo, SdSelector *dest, bool next );

    //!
    //! \brief preInsertObjects Preparatory operations before inserting objects
    //! \param offset           Object offset
    //! \param sour             Selector containing the objects to be inserted
    //!
    virtual void           preInsertObjects( SdPoint offset, SdSelector *sour ) { Q_UNUSED(offset); Q_UNUSED(sour); }

    //!
    //! \brief postInsertObjects Post-operations after inserting objects
    //! \param offset            Object offset
    //! \param dest              Selector containing the inserted objects (copies of the original objects)
    //!
    virtual void           postInsertObjects( SdPoint offset, SdSelector *dest ) { Q_UNUSED(offset); Q_UNUSED(dest); }

    //!
    //! \brief json Overloaded function to write object content into json writer
    //!             Overrided function
    //! \param js   Json writer
    //!
    virtual void           json( SdJsonWriter &js ) const override;

    //!
    //! \brief json Overloaded function to read object content from json reader
    //!             Overrided function
    //! \param js   Json reader
    //!
    virtual void           json( const SdJsonReader &js ) override;

    //!
    //! \brief cloneFrom Overrided function. We copy object from source
    //! \param src       Source of object from which copy must be made
    //! \param copyMap   Structure for mapping copying substitutes
    //! \param next      Make simple or next copy. Next copy available not for all objects.
    //!                  For example: pin name A23 with next copy return A24
    //!
    virtual void           cloneFrom( const SdObject *src, SdCopyMap &copyMap, bool next ) override;

    //!
    //! \brief drawImage     Build illustration
    //! \param width         Width of illustration image
    //! \param height        Height of illustration image
    //! \param currentLayers Use current layers settings or default
    //! \return              Image of illustration
    //!
    virtual QImage         drawImage( int width, int height, bool currentLayers ) override;


    //!
    //! \brief paramHierarchyProvider Enumerate parameter providers (excluding this)
    //!                               in descending priority order.
    //! \param fun                    Called for each provider. Returning true stops
    //!                               the walk and makes this function return true.
    //! \return                       true if fun() returned true for some provider
    //!
    virtual bool           paramHierarchyProvider( std::function<bool(const SdParamMap *map)> fun ) const override;


  protected:
    //Find ident
    SdGraphIdent          *findIdent() const;

    //Find value
    SdGraphValue          *findValue() const;

  };

typedef SdProjectItem *SdProjectItemPtr;

#endif // SDPROJECTITEM_H
