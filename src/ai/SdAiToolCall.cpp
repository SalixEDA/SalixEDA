/*
Project "Electronic schematic and pcb CAD"
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev S.

Web
  www.SalixEDA.org

Description
  Tool call implementation for the built-in AI agent.
  Provides public accessors, result/state updates and parsing of streamed
  OpenAI tool call request fragments.

History
  30.12.2026 v1 Initial version
*/
#include "SdAiToolCall.h"

#include <QJsonDocument>
#include <QJsonParseError>









bool SdAiToolCall::parseRequest(const QJsonObject &request)
  {
  bool changed = false;

  const QJsonValue indexValue = request.value( QStringLiteral("index") );
  if( indexValue.isDouble() ) {
    const int index = indexValue.toInt(-1);
    if( index >= 0 && mIndex != index ) {
      mIndex = index;
      changed = true;
      }
    }

  const QString id = request.value( QStringLiteral("id") ).toString();
  if( !id.isEmpty() && mId != id ) {
    mId = id;
    changed = true;
    }

  const QJsonObject functionObj = request.value( QStringLiteral("function") ).toObject();
  const QString name = functionObj.value( QStringLiteral("name") ).toString();
  if( !name.isEmpty() ) {
    if( mName.isEmpty() ) {
      mName = name;
      changed = true;
      }
    else if( mName != name ) {
      mName.append( name );
      changed = true;
      }
    }

  const QJsonValue argumentsValue = functionObj.value( QStringLiteral("arguments") );
  if( argumentsValue.isString() ) {
    const QString argumentsChunk = argumentsValue.toString();
    if( !argumentsChunk.isEmpty() ) {
      mArgumentsText.append( argumentsChunk );
      changed = true;
      }
    }
  else if( argumentsValue.isObject() ) {
    mArguments = argumentsValue.toObject();
    mArgumentsText.clear();
    changed = true;
    }

  return changed;
  }





bool SdAiToolCall::completeRequest()
  {
  if( mArgumentsText.isEmpty() )
    return false;

  QJsonParseError parseError;
  const QJsonDocument doc = QJsonDocument::fromJson( mArgumentsText.toUtf8(), &parseError );
  const bool isParsed = (parseError.error == QJsonParseError::NoError && doc.isObject());
  if( isParsed )
    mArguments = doc.object();
  mArgumentsText.clear();
  return isParsed;
  }





void SdAiToolCall::setResult(const QString &result, bool isError)
  {
  mResult = result;
  mIsError = isError;
  }





void SdAiToolCall::setState(SdAiState state)
  {
  mState = state;
  }





void SdAiToolCall::toggleExpanded()
  {
  mExpanded = !mExpanded;
  }





void SdAiToolCall::setExpanded(bool expanded)
  {
  mExpanded = expanded;
  }
