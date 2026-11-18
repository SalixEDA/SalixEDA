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
#include "library/SdLibraryStorage.h"
#include "SdProjectItem.h"
#include "SdCopyMapProject.h"
#include "SdGraphIdent.h"
#include "SdGraphValue.h"
#include "SdProject.h"
#include "SdPulsar.h"
#include "SdPoint.h"
#include "SdGraph.h"
#include "SdUtil.h"
#include "Sd3dGraph.h"
#include "SdJsonIO.h"
#include "SdContext.h"
#include "SdConverterView.h"
#include "SdEnvir.h"

#include <QDateTime>
#include <QPainter>
#include <QDebug>


SdProjectItem::SdProjectItem() :
  SdContainerFile(),
  mAuto(true),
  mTreeItem(nullptr)
  {

  }






QString SdProjectItem::getToolTip() const
  {
  if( !isEditEnable() ) {
    if( mThereNewer )
      return QObject::tr("There new object. Use upgrade menu. '%1'").arg( getExtendTitle() );
    if( isPublic() )
      return QObject::tr("Object locked and public. Unlock to edit. '%1'").arg( getExtendTitle() );
    return QObject::tr("Object locked. Unlock to edit. '%1'").arg( getExtendTitle() );
    }
  return getExtendTitle();
  }





void SdProjectItem::setTitle(const QString title, const QString undoTitle)
  {
  SdUndo *undo = getUndo();
  if( undo != nullptr ) {
    if( !undoTitle.isEmpty() )
      undo->begin( undoTitle, this, false );
    undo->projectItemInfo( this, &mTitle, &mAuthorKey, &mFileUid, &mEditEnable, &mIsPublic );
    }

  titleSet( title );
  SdPulsar::sdPulsar->emitRenameItem( this );
  }




void SdProjectItem::setUnicalTitle(const QString undoTitle)
  {
  int test = 1;
  QString title = mTitle;
  do {
    title = mTitle;
    title.append( QString("(%1)").arg(test++) );
    }
  while( SdLibraryStorage::instance()->cfObjectContains( headerUid( getType(), title, getDefaultAuthor() ) ) );
  setTitle( title, undoTitle );
  }







SdProject *SdProjectItem::getProject() const
  {
  return dynamic_cast<SdProject*>( getParent() );
  }




SdUndo *SdProjectItem::getUndo() const
  {
  SdProject *prj = getProject();
  if( prj ) return prj->getUndo();
  return nullptr;
  }






//Set editEnable flag. Return copy object when object editing is prohibited
SdProjectItem *SdProjectItem::setEditEnable( bool edit, const QString undoTitle )
  {
  //if( edit == mEditEnable ) return this;
  //mThereNewer = false;
  SdUndo *undo = getUndo();
  if( !undoTitle.isEmpty() && undo )
    undo->begin( undoTitle, this, false );
  if( mEditEnable ) {
    if( !edit ) {
      //Disable edit.
      undo->projectItemInfo( this, &mTitle, &mAuthorKey, &mFileUid, &mEditEnable, &mIsPublic );

      mEditEnable = edit;
      mIsPublic   = false;
      //Update object version and author creation
      updateAuthorAndHash();
      updateCreationTime();
      //Write object to local library
      SdLibraryStorage::instance()->cfObjectInsert( this );
      //Upgrade item through project
      //getProject()->upgradeProjectItem( this, undo );
      }
    //For each open projects perform check and mark newer objects
    SdProject::projectListNewerCheckAndMark();
    }
  else {
    if( edit ) {
      //Enable edit
      //Test if object is used
      if( getProject() && (getProject()->isUsed( this ) || isAnotherAuthor()) ) {
        //Object is used. Create new one
        SdCopyMapProject copyMap( getProject() );
        SdProjectItem *item = dynamic_cast<SdProjectItem*>( copy( copyMap, false ) );
        item->updateAuthorAndHash();
        item->updateCreationTime();
        item->mEditEnable = true;
        item->mIsPublic   = false;
        //Insert item to project
        getProject()->insertChild( item, undo );
        return item;
        }
      mEditEnable = edit;
      mIsPublic   = false;
      updateCreationTime();
      }
    }
  //To update time send signal
  SdPulsar::sdPulsar->emitRenameItem( this );
  return this;
  }





void SdProjectItem::publicSet()
  {
  SdContainerFile::publicSet();
  if( isPublic() ) {
    //For each open projects perform check and mark newer objects
    SdProject::projectListNewerCheckAndMark();

    SdPulsar::sdPulsar->emitRenameItem( this );
    }
  }






//Find ident
SdGraphIdent *SdProjectItem::findIdent() const
  {
  SdGraphIdent *ident = nullptr;
  forEachConst( dctIdent, [&ident] (SdObject *obj) -> bool {
    ident = dynamic_cast<SdGraphIdent*>(obj);
    return ident == nullptr;
    });
  return ident;
  }




//Find value
SdGraphValue *SdProjectItem::findValue() const
  {
  SdGraphValue *value = nullptr;
  forEachConst( dctValue, [&value] (SdObject *obj) -> bool {
    value = dynamic_cast<SdGraphValue*>(obj);
    return value == nullptr;
    });
  return value;
  }




//Get over rect
SdRect SdProjectItem::getOverRect(SdClass classMask)
  {
  //Collect fit rect
  SdRect fit;
  forEach( classMask, [&fit](SdObject *obj) {
    SdPtrConst<SdGraph> graph(obj);
    if( graph.isValid() ) {
      if( fit.isEmpty() )
        fit = graph->getOverRect();
      else
        fit.grow( graph->getOverRect() );
      }
    return true;
    } );

  return fit;
  }






SdRect SdProjectItem::getVisibleOverRect(SdClass classMask)
  {
  //Collect fit rect
  SdRect fit;
  forEach( classMask, [&fit](SdObject *obj) {
    SdPtrConst<SdGraph> graph(obj);
    if( graph.isValid() && graph->isVisible() ) {
      if( fit.isEmpty() )
        fit = graph->getOverRect();
      else
        fit.grow( graph->getOverRect() );
      }
    return true;
    } );

  return fit;
  }








//Object visual (graphical) identificator
SdGraphIdent *SdProjectItem::identGet()
  {
  //Find ident if present
  SdGraphIdent *ident = findIdent();

  //If not found then create default
  if( ident == nullptr )
    return identCreate();
  return ident;
  }




SdGraphIdent *SdProjectItem::identCreate()
  {
  SdGraphIdent *ident;
  if( getClass() & (dctPart | dctPlate) )
    ident = new SdGraphIdent( SdPoint(), SdRect(), sdGlobalProp->mPartIdentProp );
  else
    ident = new SdGraphIdent( SdPoint(), SdRect(), sdGlobalProp->mSymIdentProp );
  SdProject *prj = getProject();
  if( prj == nullptr )
    insertChild( ident, nullptr );
  else
    insertChild( ident, prj->getUndo() );
  return ident;
  }




SdGraphValue *SdProjectItem::valueGet()
  {
  //Find ident if present
  SdGraphValue *value = findValue();

  //If not found then create default
  if( value == nullptr )
    return valueCreate();
  return value;
  }




SdGraphValue *SdProjectItem::valueCreate()
  {
  SdGraphValue *value;
  if( getClass() & (dctPart | dctPlate) )
    value = new SdGraphValue( SdPoint(), SdRect(), sdGlobalProp->mPartValueProp );
  else
    value = new SdGraphValue( SdPoint(), SdRect(), sdGlobalProp->mSymValueProp );
  SdProject *prj = getProject();
  if( prj == nullptr )
    insertChild( value, nullptr );
  else
    insertChild( value, prj->getUndo() );
  return value;
  }





void SdProjectItem::setOrigin(const SdPoint org, SdUndo *undo)
  {
  if( undo ) {
    undo->begin( QObject::tr("Origin position changed"), this, false );
    undo->prop( &mOrigin );
    }
  mOrigin = org;
  }





//Delete all item objects
void SdProjectItem::clear()
  {
  deleteAll( getUndo() );
  }




//Set layers usage
void SdProjectItem::setLayerUsage()
  {
  forEach( dctAll, [] (SdObject *obj) ->bool {
    SdPtr<SdGraph> graph(obj);
    if( graph )
      graph->setLayerUsage();
    return true;
    });
  }




//Delete object if it is mAuto=true and no more reference to it
void SdProjectItem::autoDelete(SdUndo *undo)
  {
  if( mAuto && getProject() ) {
    if( !getProject()->isUsed( this ) )
      deleteObject( undo );
    }
  }




//Draw 3d model
void SdProjectItem::draw3d(QOpenGLFunctions_2_0 *f)
  {
  //Draw all 3d objects
  forEach( dct3D, [f] ( SdObject *obj ) ->bool {
    SdPtrConst<Sd3dGraph> obj3d(obj);
    if( obj3d.isValid() )
      obj3d->draw3d( f );
    return true;
    } );
  }






void SdProjectItem::insertObjects(SdPoint offset, SdSelector *sour, SdUndo *undo, SdSelector *dest, bool next)
  {
  preInsertObjects( offset, sour );

  SdCopyMapProject copyMap( getProject() );
  QTransform map( QTransform::fromTranslate(offset.x(),offset.y())  );
  sour->forEach( dctAll, [this, dest, undo, map, next, &copyMap ] (SdGraph *obj) ->bool {
    if( obj != nullptr && (obj->getClass() & getAcceptedObjectsMask()) ) {

      if( obj->getClass() == dctIdent && findIdent() != nullptr )
        //Ident already present in item, preserve insertion
        return true;
      if( obj->getClass() == dctValue && findValue() != nullptr )
        //Value already present in item, presereve isertion
        return true;

      SdGraph *cp = copyMap.copyClass<SdGraph>( obj, next );
      Q_ASSERT( cp != nullptr );
      cp->select( dest );
      cp->transform( map, SdPvAngle{} );
      insertChild( cp, undo );
      }
    return true;
    });

  postInsertObjects( offset, dest );
  }











//!
//! \brief json Overloaded function to write object content into json writer
//!             Overrided function
//! \param js   Json writer
//!
void SdProjectItem::json(SdJsonWriter &js) const
  {
  js.jsonBool( QStringLiteral("Auto"),        mAuto );
  js.jsonPoint( QStringLiteral("Origin"),     mOrigin );
  SdContainerFile::json( js );
  }



//!
//! \brief json Overloaded function to read object content from json reader
//!             Overrided function
//! \param js   Json reader
//!
void SdProjectItem::json( const SdJsonReader &js )
  {
  js.jsonBool( QStringLiteral("Auto"),        mAuto );
  js.jsonPoint( QStringLiteral("Origin"),     mOrigin );
  SdContainerFile::json( js );
  }



//!
//! \brief cloneFrom Overrided function. We copy object from source
//! \param src       Source of object from which copy must be made
//! \param copyMap   Structure for mapping copying substitutes
//! \param next      Make simple or next copy. Next copy available not for all objects.
//!                  For example: pin name A23 with next copy return A24
//!
void SdProjectItem::cloneFrom(const SdObject *src, SdCopyMap &copyMap, bool next)
  {
  SdContainerFile::cloneFrom( src, copyMap, next );
  SdPtrConst<SdProjectItem> sour(src);
  if( sour.isValid() ) {
    mAuto       = true;
    mOrigin     = sour->mOrigin;
    }
  }





//!
//! \brief drawImage     Build illustration
//! \param width         Width of illustration image
//! \param height        Height of illustration image
//! \param currentLayers Use current layers settings or default
//! \return              Image of illustration
//!
QImage SdProjectItem::drawImage(int width, int height, bool currentLayers)
  {
  QStringList visibleLayers;
  QStringList editableLayers;
  SdEnvir::instance()->layerVisibleGet( visibleLayers, editableLayers );

  if( !currentLayers ) {
    QStringList allLayers( {LID0_COMMON,LID0_NET,LID0_NET_NAME,LID0_BUS,LID0_AREA,LID0_FORM,LID0_NAVI,
                           LID0_PCB,LID0_HOLE,LID0_COMPONENT,LID0_PIN_NAME,LID0_PIN_NUMBER,LID0_IDENT,LID0_VALUE,
                           LID0_COMPONENT LID1_TOP,LID0_IDENT LID1_TOP,LID0_COMPONENT LID1_BOT,LID0_IDENT LID1_BOT,
                           LID0_WIRE LID1_TOP, LID0_POLYGON LID1_TOP, LID0_PAD LID1_TOP,LID0_WIRE LID1_BOT, LID0_POLYGON LID1_BOT, LID0_PAD LID1_BOT});
    SdEnvir::instance()->layerVisibleSet( allLayers, allLayers );
    }

  //Collect fit rect
  SdRect fit;
  forEach( dctAll, [&fit](SdObject *obj) {
    SdPtrConst<SdGraph> graph(obj);
    if( graph.isValid() && graph->isVisible() ) {
      //qDebug() << graph->getOverRect();
      if( fit.isEmpty() )
        fit = graph->getOverRect();
      else
        fit.grow( graph->getOverRect() );
      }
    return true;
    } );


  if( fit.width() > 10 && fit.height() > 10 ) {
    //There objects, draw them

    //Calculate scale
    double scale = static_cast<double>(width) / static_cast<double>(fit.width());
    double scaleY = static_cast<double>(height) / static_cast<double>(fit.height());
    if( scale > scaleY ) scale = scaleY;

    //Image for draw on
    QImage image( width, height, QImage::Format_ARGB32 );
    image.fill(Qt::white);

    //Painter and context
    QPainter painter( &image );
    SdContext context( SdPoint(1000,1000), &painter, this );
    context.setShowFields( false );
    //View converter
    SdConverterView cv( QSize(width,height), fit.center(), scale, false );
    context.setConverter( &cv );

    //Draw
    draw( &context );

    if( !currentLayers )
      SdEnvir::instance()->layerVisibleSet( visibleLayers, editableLayers );

    return image;
    }

  if( !currentLayers )
    SdEnvir::instance()->layerVisibleSet( visibleLayers, editableLayers );
  return QImage{};
  }






//!
//! \brief paramHierarchyProvider Enumerate parameter providers (excluding this)
//!                               in descending priority order.
//! \param fun                    Called for each provider. Returning true stops
//!                               the walk and makes this function return true.
//! \return                       true if fun() returned true for some provider
//!
bool SdProjectItem::paramHierarchyProvider(std::function<bool (const SdParamMap *)> fun) const
  {
  SdProject *prj = getProject();
  return prj != nullptr && fun( prj );
  }



