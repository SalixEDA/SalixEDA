/*
Project "Electronic schematic and pcb CAD"
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev S.

Web
  www.SalixEDA.org

Description
*/
#ifndef SDKICAD_H
#define SDKICAD_H

#include "import/SdScanerSe.h"

#include <QPolygon>

inline constexpr int SdKiCadFpScale = 1000;
inline constexpr int SdKiCadFpAngleScale = 1000;


/*


struct SdKiCadPointWithAngle : public SdKiCadValidable
  {
    QPointF mPoint;           //!< 2d point
    double  mAngle   = 0;     //!< Angle of rotation

    void scan( SdScanerKiCad *scaner )
      {
      mPoint.setX( scaner->tokenNeedValueDouble() );
      mPoint.setY( scaner->tokenNeedValueDouble() );
      mAngle = scaner->tokenNeedValueDouble();
      scaner->tokenNeedClose();
      mPresent = true;
      }
  };





struct SdKiCadSdPointWithAngle : public SdKiCadValidable
  {
    QPoint mPoint;           //!< 2d point
    int    mAngle   = 0;     //!< Angle of rotation

    void scan( SdScanerKiCad *scaner )
      {
      mPoint.setX( scaner->tokenNeedCoord() );
      mPoint.setY( scaner->tokenNeedCoord() );
      mAngle = scaner->tokenNeedAngle();
      scaner->tokenNeedClose();
      mPresent = true;
      }
  };


*/














struct SdKiCadYesNo : public SdSeSelector<SdKiCadYesNo>
  {
    SdKiCadYesNo( bool v ) : SdSeSelector<SdKiCadYesNo>(v ? 1 : 0) {}

    inline static const SdSeSelectorMap selectorMap = {
      { "yes", 1 },
      { "no",  0 }
    };

    bool isYes() const { return selector() == 1; }
  };





struct SdKiCadStrokeType : public SdSeSelector<SdKiCadStrokeType>
  {
    enum {
      typeNone,
      typeSolid,
      typeDashed,
      typeDotted,
      typeDashDot,
      typeDashDotDot,
    };

    inline static const SdSeSelectorMap selectorMap = {
      { "none",         typeNone },
      { "solid",        typeSolid },
      { "dashed",       typeDashed },
      { "dotted",       typeDotted },
      { "dash_dot",     typeDashDot },
      { "dash_dot_dot", typeDashDotDot }
    };
  };



struct SdKiCadFillType : public SdSeSelector<SdKiCadFillType>
  {
    enum {
      typeNone,
      typeSolid
    };

    inline static const SdSeSelectorMap selectorMap = {
      { "none",  typeNone },
      { "solid", typeSolid }
    };
  };



struct SdKiCadFpAttr : public SdSeSelector<SdKiCadFpAttr>
  {
    bool mExcludedFromPosFiles = false;
    bool mExcludedFromBom      = false;
    enum {
      fpaNone,
      fpaSmd,
      fpaTroughHole,
      fpaBoardOnly
    };
    inline static const QMap<QString,int> selectorMap = {
      { "none",         fpaNone },
      { "smd",          fpaSmd },
      { "through_hole", fpaTroughHole },
      { "board_only",   fpaBoardOnly }
    };

    inline static const SdSeTokenMap<SdKiCadFpAttr> tokenMap =
    {
      { "excluded_from_pos_files", sdSeParseFlag<SdKiCadFpAttr, &SdKiCadFpAttr::mExcludedFromPosFiles> },
      { "excluded_from_bom",       sdSeParseFlag<SdKiCadFpAttr, &SdKiCadFpAttr::mExcludedFromBom> },
    };

  };





struct SdKiCadStroke : public SdSeGroup<SdKiCadStroke>
  {
    SdSeIntScaled<SdKiCadFpScale> mWidth;
    SdKiCadStrokeType             mType;

    inline static SdSeTokenMap<SdKiCadStroke> tokenMap = {
      { "width", sdSeParse<SdKiCadStroke,&SdKiCadStroke::mWidth> },
      { "type",  sdSeParse<SdKiCadStroke,&SdKiCadStroke::mType> }
    };

    bool isValid() const { return mWidth.isValid() && mType.isValid(); }
  };





struct SdKiCadFpTextAt : public SdSeGroup<SdKiCadFpTextAt>
  {
    int mPosX;
    int mPosY;
    int mAngle    = 0;
    int mUnlocked = -1;

    inline static const SdSeSerialList<SdKiCadFpTextAt> serialList = {
      sdSeScanIntScaled<SdKiCadFpTextAt, &SdKiCadFpTextAt::mPosX, SdKiCadFpScale >,
      sdSeScanIntScaled<SdKiCadFpTextAt, &SdKiCadFpTextAt::mPosY, SdKiCadFpScale >,
      sdSeScanIntScaled<SdKiCadFpTextAt, &SdKiCadFpTextAt::mAngle, SdKiCadFpAngleScale, SdSeOptional >,
      sdSeScanSelector<SdKiCadFpTextAt, &SdKiCadFpTextAt::mUnlocked, SdSeOptional>( {"unlocked"} )
    };
  };

struct SdKiCadFpTextSize : public SdSeGroupValidable<SdKiCadFpTextSize>
  {
    int mSizeW;
    int mSizeH;

    inline static const SdSeSerialList<SdKiCadFpTextSize> serialList = {
      sdSeScanIntScaled<SdKiCadFpTextSize, &SdKiCadFpTextSize::mSizeW, SdKiCadFpScale >,
      sdSeScanIntScaled<SdKiCadFpTextSize, &SdKiCadFpTextSize::mSizeH, SdKiCadFpScale >,
      };
  };

struct SdKiCadFpTextFont : public SdSeGroup<SdKiCadFpTextFont>
  {
    SdKiCadFpTextSize             mSize;
    SdSeIntScaled<SdKiCadFpScale> mThickness;
    SdSeDouble                    mWidth = 1.0;
    SdKiCadYesNo                  mItalic = false;
    bool                          mBold = false;

    inline static const SdSeTokenMap<SdKiCadFpTextFont> tokenMap = {
      {"size",      sdSeParse<SdKiCadFpTextFont, &SdKiCadFpTextFont::mSize>},
      {"thickness", sdSeParse<SdKiCadFpTextFont, &SdKiCadFpTextFont::mThickness>},
      {"width",     sdSeParse<SdKiCadFpTextFont, &SdKiCadFpTextFont::mWidth>},
      {"italic",    sdSeParse<SdKiCadFpTextFont, &SdKiCadFpTextFont::mItalic>},
      //Flags
      {"bold",      sdSeParseFlag<SdKiCadFpTextFont, &SdKiCadFpTextFont::mBold>},
      };

    bool isValid() const { return mSize.isValid() && mThickness.isValid(); }
  };


struct SdKiCadFpTextJustify : public SdSeGroupValidable<SdKiCadFpTextJustify>
  {
    bool mLeft   = false;
    bool mRight  = false;
    bool mBottom = false;
    bool mTop    = false;
    bool mMirror = false;

    inline static const SdSeTokenMap<SdKiCadFpTextJustify> tokenMap = {
      {"left",   sdSeParseFlag<SdKiCadFpTextJustify, &SdKiCadFpTextJustify::mLeft>},
      {"right",  sdSeParseFlag<SdKiCadFpTextJustify, &SdKiCadFpTextJustify::mRight>},
      {"bottom", sdSeParseFlag<SdKiCadFpTextJustify, &SdKiCadFpTextJustify::mBottom>},
      {"top",    sdSeParseFlag<SdKiCadFpTextJustify, &SdKiCadFpTextJustify::mTop>},
      {"mirror", sdSeParseFlag<SdKiCadFpTextJustify, &SdKiCadFpTextJustify::mMirror>},
      };
  };

struct SdKiCadFpEffects : public SdSeGroupValidable<SdKiCadFpEffects>
  {
    SdKiCadFpTextFont    mFont;
    SdKiCadFpTextJustify mJustify;

    inline static const SdSeTokenMap<SdKiCadFpEffects> tokenMap = {
      {"font",    sdSeParse<SdKiCadFpEffects, &SdKiCadFpEffects::mFont>},
      {"justify", sdSeParse<SdKiCadFpEffects, &SdKiCadFpEffects::mJustify>},
      };
  };



struct SdKiCadFpText : public SdSeGroup<SdKiCadFpText>
  {
    QString          mType;
    QString          mText;

    SdKiCadFpTextAt  mAt;
    SdSeStringOrName mLayer;
    SdKiCadYesNo     mHide = false;
    SdKiCadFpEffects mEffects;


    inline static const SdSeSerialList<SdKiCadFpText> serialList = {
      sdSeScanName<SdKiCadFpText, &SdKiCadFpText::mType>,
      sdSeScanStringOrName<SdKiCadFpText, &SdKiCadFpText::mText >,
      };

    inline static const SdSeTokenMap<SdKiCadFpText> tokenMap = {
      {"at",      sdSeParse<SdKiCadFpText, &SdKiCadFpText::mAt>},
      {"layer",   sdSeParse<SdKiCadFpText, &SdKiCadFpText::mLayer>},
      {"hide",    sdSeParse<SdKiCadFpText, &SdKiCadFpText::mHide>},
      {"effects", sdSeParse<SdKiCadFpText, &SdKiCadFpText::mEffects>},
      };

  };




using SdKiCadFpSdPoint = SdSeSdPoint<SdKiCadFpScale>;


struct SdKiCadFpLine : public SdSeGroup<SdKiCadFpLine>
  {
    SdKiCadFpSdPoint mStart;
    SdKiCadFpSdPoint mEnd;
    SdKiCadStroke    mStroke;
    SdSeString       mLayer;

    inline static SdSeTokenMap<SdKiCadFpLine> tokenMap = {
      { "start",  sdSeParse<SdKiCadFpLine,&SdKiCadFpLine::mStart> },
      { "end",    sdSeParse<SdKiCadFpLine,&SdKiCadFpLine::mEnd> },
      { "stroke", sdSeParse<SdKiCadFpLine,&SdKiCadFpLine::mStroke> },
      { "layer",  sdSeParse<SdKiCadFpLine,&SdKiCadFpLine::mLayer> }
    };

    bool isValid() const { return mStart.isValid() && mEnd.isValid() && mStroke.isValid() && mLayer.isValid(); }
  };



struct SdKiCadFpRect : public SdSeGroup<SdKiCadFpRect>
  {
    SdKiCadFpSdPoint mStart;
    SdKiCadFpSdPoint mEnd;
    SdKiCadStroke    mStroke;
    SdSeString       mLayer;
    SdKiCadFillType  mFillType;

    inline static SdSeTokenMap<SdKiCadFpRect> tokenMap = {
      { "start",  sdSeParse<SdKiCadFpRect,&SdKiCadFpRect::mStart> },
      { "end",    sdSeParse<SdKiCadFpRect,&SdKiCadFpRect::mEnd> },
      { "stroke", sdSeParse<SdKiCadFpRect,&SdKiCadFpRect::mStroke> },
      { "layer",  sdSeParse<SdKiCadFpRect,&SdKiCadFpRect::mLayer> },
      { "fill",   sdSeParse<SdKiCadFpRect,&SdKiCadFpRect::mFillType> }
    };
  };



struct SdKiCadFpCircle : public SdSeGroup<SdKiCadFpCircle>
  {
    SdKiCadFpSdPoint mCenter;
    SdKiCadFpSdPoint mEnd;
    SdKiCadStroke    mStroke;
    SdKiCadFillType  mFillType;
    SdSeString       mLayer;

    inline static SdSeTokenMap<SdKiCadFpCircle> tokenMap = {
      { "center", sdSeParse<SdKiCadFpCircle,&SdKiCadFpCircle::mCenter> },
      { "end",    sdSeParse<SdKiCadFpCircle,&SdKiCadFpCircle::mEnd> },
      { "stroke", sdSeParse<SdKiCadFpCircle,&SdKiCadFpCircle::mStroke> },
      { "fill",   sdSeParse<SdKiCadFpCircle,&SdKiCadFpCircle::mFillType> },
      { "layer",  sdSeParse<SdKiCadFpCircle,&SdKiCadFpCircle::mLayer> }
    };

    bool isValid() const { return mCenter.isValid() && mEnd.isValid() && mStroke.isValid() && mLayer.isValid(); }
  };


struct SdKiCadFpPointList : public SdSeGroup<SdKiCadFpPointList>
  {
    QPolygon mPoints;

    void xy( SdScanerSe *scaner )
      {
      SdKiCadFpSdPoint p;
      p.scan( scaner );
      mPoints.append( p.point() );
      }

    inline static SdSeTokenMap<SdKiCadFpPointList> tokenMap = {
      { "xy", sdSeParseHandler<SdKiCadFpPointList, &SdKiCadFpPointList::xy> }
    };
  };


struct SdKiCadFpArc : public SdSeGroup<SdKiCadFpArc>
  {
    SdSePoint     mStart;
    SdSePoint     mMid;
    SdSePoint     mEnd;
    SdKiCadStroke mStroke;
    SdSeString    mLayer;

    inline static SdSeTokenMap<SdKiCadFpArc> tokenMap = {
      { "start",  sdSeParse<SdKiCadFpArc,&SdKiCadFpArc::mStart> },
      { "mid",    sdSeParse<SdKiCadFpArc,&SdKiCadFpArc::mMid> },
      { "end",    sdSeParse<SdKiCadFpArc,&SdKiCadFpArc::mEnd> },
      { "stroke", sdSeParse<SdKiCadFpArc,&SdKiCadFpArc::mStroke> },
      { "layer",  sdSeParse<SdKiCadFpArc,&SdKiCadFpArc::mLayer> }
    };

    bool isValid() const { return mStart.isValid() && mMid.isValid() && mEnd.isValid() && mStroke.isValid() && mLayer.isValid(); }
  };



struct SdKiCadFpPoly : public SdSeGroup<SdKiCadFpPoly>
  {
    SdKiCadFpPointList mPts;
    SdKiCadStroke      mStroke;
    SdKiCadFillType    mFillType;
    SdSeString         mLayer;

    inline static SdSeTokenMap<SdKiCadFpPoly> tokenMap = {
      { "pts",    sdSeParse<SdKiCadFpPoly,&SdKiCadFpPoly::mPts> },
      { "stroke", sdSeParse<SdKiCadFpPoly,&SdKiCadFpPoly::mStroke> },
      { "fill",   sdSeParse<SdKiCadFpPoly,&SdKiCadFpPoly::mFillType> },
      { "layer",  sdSeParse<SdKiCadFpPoly,&SdKiCadFpPoly::mLayer> }
    };

    bool isValid() const { return !mPts.mPoints.isEmpty() && mLayer.isValid(); }
  };





struct SdKiCadZoneConnection : public SdSeGroupValidable<SdKiCadZoneConnection>
  {
    enum {
      padNone,
      padThermal,
      padSolid
    };

    int mValue = padNone; //!< Raw KiCad value: 0 - none, 1 - thermal, 2 - solid

    inline static const SdSeSerialList<SdKiCadZoneConnection> serialList = {
      sdSeScanInt<SdKiCadZoneConnection, &SdKiCadZoneConnection::mValue>
    };

    int connection() const { return mValue == 1 ? padThermal : (mValue == 2 ? padSolid : padNone); }
  };



struct SdKiCadFpPadAt : public SdSeGroup<SdKiCadFpPadAt>
  {
    int   mPosX;
    int   mPosY;
    float mAngle = 0.0;

    QPoint pos() const { return QPoint(mPosX,mPosY); }

    inline static const SdSeSerialList<SdKiCadFpPadAt> serialList = {
      sdSeScanIntScaled<SdKiCadFpPadAt, &SdKiCadFpPadAt::mPosX, SdKiCadFpScale >,
      sdSeScanIntScaled<SdKiCadFpPadAt, &SdKiCadFpPadAt::mPosY, SdKiCadFpScale >,
      sdSeScanFloat<SdKiCadFpPadAt, &SdKiCadFpPadAt::mAngle, SdSeOptional >
    };
  };


struct SdKiCadFpPadSize : public SdSeGroup<SdKiCadFpPadSize>
  {
    float mSizeX;
    float mSizeY = 0.0;

    int sizeXum() const { return static_cast<int>(mSizeX * SdKiCadFpScale); }
    int sizeYum() const { return static_cast<int>(mSizeX * SdKiCadFpScale); }

    inline static const SdSeSerialList<SdKiCadFpPadSize> serialList = {
      sdSeScanFloat<SdKiCadFpPadSize, &SdKiCadFpPadSize::mSizeX >,
      sdSeScanFloat<SdKiCadFpPadSize, &SdKiCadFpPadSize::mSizeY, SdSeOptional >
    };
  };




//[(drill [oval] DIAMETER [WIDTH] [(offset X Y)])]
struct SdKiCadFpPadDrill : public SdSeGroupValidable<SdKiCadFpPadDrill>
  {
    QString          mOval;
    float            mDiameter = 0.0;
    float            mWidth = 0.0;
    SdKiCadFpPadSize mOffset;

    inline static const SdSeSerialList<SdKiCadFpPadDrill> serialList = {
      sdSeScanName<SdKiCadFpPadDrill, &SdKiCadFpPadDrill::mOval, SdSeOptional>,
      sdSeScanFloat<SdKiCadFpPadDrill, &SdKiCadFpPadDrill::mDiameter >,
      sdSeScanFloat<SdKiCadFpPadDrill, &SdKiCadFpPadDrill::mWidth, SdSeOptional >
    };

    inline static const SdSeTokenMap<SdKiCadFpPadDrill> tokenMap = {
      { "offset", sdSeParse<SdKiCadFpPadDrill, &SdKiCadFpPadDrill::mOffset> }
    };
  };


struct SdKiCadFpPadLayers : public SdSeGroupValidable<SdKiCadFpPadLayers>
  {
    QStringList mList;

    void scan( SdScanerSe *scaner )
      {
      // (layers "F.Cu" "F.Paste" "F.Mask") - строк может быть несколько,
      // в старых файлах слои могли быть именами (*.Cu *.Mask)
      while( scaner->token() != ')' && !scaner->isError() ) {
        QString str;
        if( !scaner->tokenNeedValue( 's', 'n', str, "Need pad layer name" ) ) return;
        mList.append( str );
        }
      scaner->tokenNeed( ')' );
      epilog( scaner );
      }

    const QStringList &list() const { return mList; }
  };


struct SdKiCadFpPadProperty : public SdSeSelector<SdKiCadFpPadProperty>
  {
    enum {
      propBGA,
      propFiducialGlob,
      propFiducialLoc,
      propTestpoint,
      propHeatsink,
      propCatellated,
    };

    inline static const SdSeSelectorMap selectorMap = {
      { "pad_prop_bga",           propBGA },
      { "pad_prop_fiducial_glob", propFiducialGlob },
      { "pad_prop_fiducial_loc",  propFiducialLoc },
      { "pad_prop_testpoint",     propTestpoint },
      { "pad_prop_heatsink",      propHeatsink },
      { "pad_prop_castellated",   propCatellated }
    };
  };


struct SdKiCadFpPadChamferList : public SdSeGroup<SdKiCadFpPadChamferList>
  {
    bool mTopLeft  = false;
    bool mTopRight = false;
    bool mBotLeft  = false;
    bool mBotRight = false;

    inline static const SdSeTokenMap<SdKiCadFpPadChamferList> tokenMap = {
      { "top_left",     sdSeParseFlag<SdKiCadFpPadChamferList, &SdKiCadFpPadChamferList::mTopLeft> },
      { "top_right",    sdSeParseFlag<SdKiCadFpPadChamferList, &SdKiCadFpPadChamferList::mTopRight> },
      { "bottom_left",  sdSeParseFlag<SdKiCadFpPadChamferList, &SdKiCadFpPadChamferList::mBotLeft> },
      { "bottom_right", sdSeParseFlag<SdKiCadFpPadChamferList, &SdKiCadFpPadChamferList::mBotRight> }
    };
  };



struct SdKiCadFpPadNet : public SdSeGroupValidable<SdKiCadFpPadNet>
  {
    int     mNumber = 0;
    QString mName;

    inline static const SdSeSerialList<SdKiCadFpPadNet> serialList = {
      sdSeScanInt<SdKiCadFpPadNet, &SdKiCadFpPadNet::mNumber>,
      sdSeScanStringOrName<SdKiCadFpPadNet, &SdKiCadFpPadNet::mName>
    };
  };


/*
(pad "NUMBER" TYPE SHAPE (at X Y [ANGLE]) [(locked)] (size X Y)
  [(drill [oval] DIAMETER [WIDTH] [(offset X Y)])]
  (layers "CANONICAL_LAYER_LIST")
  [(property PROPERTY)]
  [(remove_unused_layer)]
  [(keep_end_layers)]
  [(roundrect_rratio RATIO)]
  [(chamfer_ratio RATIO)]
  [(chamfer CORNER_LIST)]
  [(net NUMBER "NAME")]
  (uuid UUID)
  [(pinfunction "PIN_FUNCTION")]
  [(pintype "PIN_TYPE")]
  [(die_length LENGTH)]
  [(solder_mask_margin MARGIN)]
  [(solder_paste_margin MARGIN)]
  [(solder_paste_margin_ratio RATIO)]
  [(clearance CLEARANCE)]
  [(zone_connect ZONE)]
  [(thermal_width WIDTH)]
  [(thermal_gap DISTANCE)]
  [(options (clearance CLEARANCE_TYPE) (anchor PAD_SHAPE))]
  [(primitives GRAPHIC_ITEMS... (width WIDTH) [(fill yes)])]
)
   */
struct SdKiCadPad : public SdSeGroup<SdKiCadPad>
  {
    enum PadType {
      padThruHole,
      padSmd,
      padConnect,
      padNpThruHole
    };

    enum PadShape {
      padCircle,
      padRect,
      padOval,
      padTrapezoid,
      padRoundrect,
      padCustom
    };

    QString                       mNumber;
    int                           mType  = -1;
    int                           mShape = -1;

    SdKiCadFpPadAt                mPosWithRotation;
    bool                          mLocked = false;
    SdKiCadFpPadSize              mSize;
    SdKiCadFpPadDrill             mDrill;
    SdKiCadFpPadLayers            mLayers;
    SdKiCadFpPadProperty          mProperty;
    bool                          mRemoveUnusedLayer = false;
    bool                          mKeepEndLayers     = false;
    SdSeDouble                    mRoundRectRatio;
    SdSeDouble                    mChamferRatio;
    SdKiCadFpPadChamferList       mChamferList;
    SdKiCadFpPadNet               mNet;
    SdSeStringOrName              mUuid;
    SdSeStringOrName              mPinFunction;
    SdSeStringOrName              mPinType;
    SdSeIntScaled<SdKiCadFpScale> mDieLength;
    SdSeDouble                    mSolderMaskMargin;
    SdSeDouble                    mSolderPasteMargin;
    SdSeDouble                    mSolderPasteRatio;
    SdSeIntScaled<SdKiCadFpScale> mClearance;
    SdKiCadZoneConnection         mZoneConnection;
    SdSeIntScaled<SdKiCadFpScale> mThermalWidth;
    SdSeIntScaled<SdKiCadFpScale> mThermalGap;

    inline static const SdSeSerialList<SdKiCadPad> serialList = {
      sdSeScanString<SdKiCadPad, &SdKiCadPad::mNumber>,
      sdSeScanSelector<SdKiCadPad, &SdKiCadPad::mType>( {"thru_hole", "smd", "connect", "np_thru_hole"} ),
      sdSeScanSelector<SdKiCadPad, &SdKiCadPad::mShape>( {"circle", "rect", "oval", "trapezoid", "roundrect", "custom"} )
    };

    inline static const SdSeTokenMap<SdKiCadPad> tokenMap = {
      { "at",                       sdSeParse<SdKiCadPad,&SdKiCadPad::mPosWithRotation> },
      { "locked",                   sdSeParseFlagBraced<SdKiCadPad, &SdKiCadPad::mLocked> },
      { "size",                     sdSeParse<SdKiCadPad,&SdKiCadPad::mSize> },
      { "drill",                    sdSeParse<SdKiCadPad,&SdKiCadPad::mDrill> },
      { "layers",                   sdSeParse<SdKiCadPad,&SdKiCadPad::mLayers> },
      { "property",                 sdSeParse<SdKiCadPad,&SdKiCadPad::mProperty> },
      { "remove_unused_layer",      sdSeParseFlagBraced<SdKiCadPad, &SdKiCadPad::mRemoveUnusedLayer> },
      { "remove_unused_layers",     sdSeParseFlagBraced<SdKiCadPad, &SdKiCadPad::mRemoveUnusedLayer> },
      { "keep_end_layers",          sdSeParseFlagBraced<SdKiCadPad, &SdKiCadPad::mKeepEndLayers> },
      { "roundrect_rratio",         sdSeParse<SdKiCadPad,&SdKiCadPad::mRoundRectRatio> },
      { "chamfer_ratio",            sdSeParse<SdKiCadPad,&SdKiCadPad::mChamferRatio> },
      { "chamfer",                  sdSeParse<SdKiCadPad,&SdKiCadPad::mChamferList> },
      { "net",                      sdSeParse<SdKiCadPad,&SdKiCadPad::mNet> },
      { "uuid",                     sdSeParse<SdKiCadPad,&SdKiCadPad::mUuid> },
      { "pinfunction",              sdSeParse<SdKiCadPad,&SdKiCadPad::mPinFunction> },
      { "pintype",                  sdSeParse<SdKiCadPad,&SdKiCadPad::mPinType> },
      { "die_length",               sdSeParse<SdKiCadPad,&SdKiCadPad::mDieLength> },
      { "solder_mask_margin",       sdSeParse<SdKiCadPad,&SdKiCadPad::mSolderMaskMargin> },
      { "solder_paste_margin",      sdSeParse<SdKiCadPad,&SdKiCadPad::mSolderPasteMargin> },
      { "solder_paste_margin_ratio",sdSeParse<SdKiCadPad,&SdKiCadPad::mSolderPasteRatio> },
      { "clearance",                sdSeParse<SdKiCadPad,&SdKiCadPad::mClearance> },
      { "zone_connect",             sdSeParse<SdKiCadPad,&SdKiCadPad::mZoneConnection> },
      { "thermal_width",            sdSeParse<SdKiCadPad,&SdKiCadPad::mThermalWidth> },
      { "thermal_gap",              sdSeParse<SdKiCadPad,&SdKiCadPad::mThermalGap> }
    };

  };


using SdKiCadPadList = QList<SdKiCadPad>;


/*





struct SdKiCadTextProp : public SdKiCadGrouped<SdKiCadTextProp>
  {
    SdKiCadSdPoint          mPos;
    SdKiCadString  mLayer;

  };

*/

/*
void kicadFootprint( SdScanerKiCad *scaner, SdProject *project );
void kicadSymbolLib( SdScanerKiCad *scaner, SdProject *project );
void kicadPropertyPart( SdScanerKiCad *scaner, SdPItemPart *part );
void kicadGraphLine( SdScanerKiCad *scaner, SdPItemPart *part );
void kicadGraphCircle( SdScanerKiCad *scaner, SdPItemPart *part );

void kicadFillPropLine( SdPropLine &prop, const SdKiCadStroke &stroke, const SdKiCadString &layer );
QString kicadLayerMap( const QString kicadLayerName );
*/

#endif // SDKICAD_H
