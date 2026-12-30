/*
Project "Electronic schematic and pcb CAD"
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev S.

Web
  www.SalixEDA.org

Description
  Built-in AI agent implementation handling conversation entries and
  OpenAI-compatible streaming LLM exchange.

History
  30.12.2026 v1 Initial version
  30.12.2026 v2 Implement LLM network exchange directly in agent
*/
#include "SdConfig.h"
#include "SdAiAgent.h"
#include "SvLib/SvMcpServer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSettings>
#include <QMutex>
#include <QMutexLocker>


namespace
  {
  constexpr int kMaxLoopCount = 20;


  //!
  //! \brief toolResultText Converts structured MCP tool result into plain text for the LLM
  //! \param result        Tool execution result
  //! \return              Concatenated textual content
  //!
  QString toolResultText(const SvMcpToolResult &result)
    {
    QStringList parts;
    for( const QJsonValue &value : result.mContent ) {
      const QJsonObject content = value.toObject();
      const QString type = content.value( QStringLiteral("type") ).toString();
      if( type == QStringLiteral("text") ) {
        const QString text = content.value( QStringLiteral("text") ).toString();
        if( !text.isEmpty() )
          parts.append( text );
        }
      else if( type == QStringLiteral("resource") ) {
        const QJsonObject resource = content.value( QStringLiteral("resource") ).toObject();
        const QString text = resource.value( QStringLiteral("text") ).toString();
        if( !text.isEmpty() ) {
          parts.append( text );
          }
        else {
          const QString uri = resource.value( QStringLiteral("uri") ).toString();
          if( !uri.isEmpty() )
            parts.append( QStringLiteral("[resource: %1]").arg(uri) );
          }
        }
      else if( type == QStringLiteral("image") ) {
        parts.append( QStringLiteral("[image]") );
        }
      }
    if( parts.isEmpty() )
      return result.mIsError ? QStringLiteral("Tool execution failed") : QString();
    return parts.join( QLatin1Char('\n') );
    }
  }




SdAiAgent::SdAiAgent(QObject *parent)
  : QObject(parent)
  , mManager(new QNetworkAccessManager(this))
  {
  }





static QMutex sdAiAgentMutex;
SdAiAgent* SdAiAgent::instance()
  {
  QMutexLocker locker(&sdAiAgentMutex);
  static SdAiAgent *sInstance = nullptr;
  if( !sInstance )
    sInstance = new SdAiAgent();
  return sInstance;
  }





SdAiEntry* SdAiAgent::findEntry(quint64 id)
  {
  for( SdAiEntry& entry : mEntries ) {
    if( entry.mId == id )
      return &entry;
    }
  return nullptr;
  }





void SdAiAgent::setStatus(SdAiAgentStatus status)
  {
  if( mStatus == status )
    return;
  mStatus = status;
  emit statusChanged(mStatus);
  }





const SdAiEntryList& SdAiAgent::entries() const
  {
  return mEntries;
  }





SdAiAgentStatus SdAiAgent::status() const
  {
  return mStatus;
  }




//!
//! \brief setMcpServer Set mcp server with tool list and system message
//! \param server       New server
//!
void SdAiAgent::setMcpServer(SvMcpServer *server)
  {
  mMcpServer = server;
  }





QJsonObject SdAiAgent::buildRequest() const
  {
  QJsonArray messages;
  for( const SdAiEntry& entry : mEntries )
    entry.buildRequest( messages );

  QJsonObject root;
  root.insert( QStringLiteral("model"), mModel );
  root.insert( QStringLiteral("stream"), true );
  root.insert( QStringLiteral("messages"), messages );
  if( mMcpServer != nullptr ) {
    // Append system prompt
    root.insert( QStringLiteral("system"), mMcpServer->instructions() );

    // Append descriptors of tools currently available in the MCP server
    const QJsonArray serverTools = mMcpServer->toolList( true );
    if( !serverTools.isEmpty() ) {
      QJsonArray tools;
      for( const QJsonValue& value : serverTools ) {
        const QJsonObject serverTool = value.toObject();
        QJsonObject functionObj;
        functionObj.insert( QStringLiteral("name"), serverTool.value(QStringLiteral("name")).toString() );
        functionObj.insert( QStringLiteral("description"), serverTool.value(QStringLiteral("description")).toString() );
        functionObj.insert( QStringLiteral("parameters"), serverTool.value(QStringLiteral("inputSchema")).toObject() );

        QJsonObject toolObj;
        toolObj.insert( QStringLiteral("type"), QStringLiteral("function") );
        toolObj.insert( QStringLiteral("function"), functionObj );
        tools.append( toolObj );
        }
      root.insert( QStringLiteral("tools"), tools );
      }
    }
  return root;
  }





void SdAiAgent::startRequest()
  {
  abortReply();

  mBuffer.clear();
  mFinishReason.clear();
  mErrorMessage.clear();

  ++mLoopCount;
  if( mLoopCount > kMaxLoopCount ) {
    failActiveEntry( tr("Too many tool call iterations (%1).").arg(kMaxLoopCount) );
    return;
    }

  QSettings settings;
  const QString urlStr = settings.value( SDK_AI_URL ).toString();
  const QString apiKey = settings.value( SDK_AI_KEY ).toString();
  mModel = settings.value( SDK_AI_MODEL ).toString();

  if( urlStr.isEmpty() || mModel.isEmpty() ) {
    QString errorText;
    if( urlStr.isEmpty() && mModel.isEmpty() )
      errorText = tr("LLM provider URL and model name are not configured in options.");
    else if( urlStr.isEmpty() )
      errorText = tr("LLM provider URL is not configured in options.");
    else
      errorText = tr("LLM model name is not configured in options.");
    failActiveEntry( errorText );
    return;
    }

  QUrl url( urlStr );
  if( !url.path().endsWith(QStringLiteral("/chat/completions")) ) {
    url.setPath( url.path() + QStringLiteral("/chat/completions") );
    }

  mRequest = QNetworkRequest( url );
  mRequest.setHeader( QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json") );
  if( !apiKey.isEmpty() )
    mRequest.setRawHeader( "Authorization", QStringLiteral("Bearer %1").arg(apiKey).toUtf8() );

  const QByteArray body = QJsonDocument(buildRequest()).toJson(QJsonDocument::Compact);
  const quint64 runId = mRunId;
  mReply = mManager->post( mRequest, body );

  QNetworkReply *reply = mReply;
  connect( reply, &QNetworkReply::readyRead, this, [this, reply, runId]() {
    onReplyReadyRead( reply, runId );
    } );
  connect( reply, &QNetworkReply::finished, this, [this, reply, runId]() {
    onReplyFinished( reply, runId );
    } );
  }





void SdAiAgent::onReplyReadyRead(QNetworkReply *reply, quint64 runId)
  {
  if( reply != mReply || runId != mRunId )
    return;

  mBuffer += QString::fromUtf8( reply->readAll() );
  parseSseBuffer();
  }





void SdAiAgent::onReplyFinished(QNetworkReply *reply, quint64 runId)
  {
  if( reply != mReply || runId != mRunId ) {
    if( reply != mReply )
      reply->deleteLater();
    return;
    }

  if( reply->bytesAvailable() > 0 ) {
    mBuffer += QString::fromUtf8( reply->readAll() );
    parseSseBuffer();
    }
  if( !mBuffer.isEmpty() ) {
    const QString tail = mBuffer.trimmed();
    mBuffer.clear();
    if( !tail.isEmpty() )
      processSseLine( tail );
    }

  const bool networkError = (reply->error() != QNetworkReply::NoError);
  const QString networkErrorText = reply->errorString();
  mReply = nullptr;
  reply->deleteLater();

  SdAiEntry *entry = findEntry( mActiveAssistantId );
  if( entry != nullptr )
    completeToolCalls( entry );

  if( networkError ) {
    if( mErrorMessage.isEmpty() )
      mErrorMessage = networkErrorText;
    finishResponse( true );
    }
  else {
    finishResponse( !mErrorMessage.isEmpty() );
    }
  }





void SdAiAgent::parseSseBuffer()
  {
  QStringList lines = mBuffer.split( QLatin1Char('\n') );
  mBuffer = lines.takeLast();
  for( const QString& line : std::as_const(lines) )
    processSseLine( line );
  }





void SdAiAgent::processSseLine(const QString &line)
  {
  const QString trimmed = line.trimmed();
  if( trimmed.isEmpty() )
    return;
  if( !trimmed.startsWith(QStringLiteral("data:")) )
    return;

  const QString data = trimmed.mid(5).trimmed();
  if( data.isEmpty() || data == QStringLiteral("[DONE]") )
    return;

  QJsonParseError parseError;
  const QJsonDocument doc = QJsonDocument::fromJson( data.toUtf8(), &parseError );
  if( parseError.error != QJsonParseError::NoError || !doc.isObject() )
    return;

  processResponseChunk( doc.object() );
  }





void SdAiAgent::processResponseChunk(const QJsonObject &root)
  {
  if( root.contains(QStringLiteral("error")) && root.value(QStringLiteral("error")).isObject() ) {
    const QJsonObject errorObj = root.value(QStringLiteral("error")).toObject();
    const QString message = errorObj.value(QStringLiteral("message")).toString();
    mErrorMessage = message.isEmpty() ? QStringLiteral("Unknown LLM API error") : message;
    return;
    }

  const QJsonArray choices = root.value(QStringLiteral("choices")).toArray();
  if( choices.isEmpty() )
    return;

  const QJsonObject firstChoice = choices.at(0).toObject();
  const QString finishReason = firstChoice.value(QStringLiteral("finish_reason")).toString();
  if( !finishReason.isEmpty() )
    mFinishReason = finishReason;

  const QJsonObject delta = firstChoice.value(QStringLiteral("delta")).toObject();
  if( delta.isEmpty() )
    return;

  SdAiEntry *entry = findEntry( mActiveAssistantId );
  if( entry == nullptr )
    return;

  bool changed = false;

  QString reasoningChunk = delta.value(QStringLiteral("reasoning_content")).toString();
  if( reasoningChunk.isEmpty() )
    reasoningChunk = delta.value(QStringLiteral("reasoning")).toString();
  if( !reasoningChunk.isEmpty() ) {
    entry->mReasoning.append( reasoningChunk );
    changed = true;
    }

  const QString textChunk = delta.value(QStringLiteral("content")).toString();
  if( !textChunk.isEmpty() ) {
    entry->mText.append( textChunk );
    changed = true;
    }

  const QJsonArray toolCalls = delta.value(QStringLiteral("tool_calls")).toArray();
  if( !toolCalls.isEmpty() ) {
    for( const QJsonValue& value : toolCalls ) {
      const QJsonObject toolObj = value.toObject();
      QString id = toolObj.value(QStringLiteral("id")).toString();
      int toolIndex = toolObj.value(QStringLiteral("index")).toInt();

      if( id.isEmpty() ) {
        // Continuation chunks omit id and reference the call by index
        if( toolIndex < 0 )
          continue;
        for( auto const &tool : std::as_const(entry->mToolCalls) )
          if( tool.index() == toolIndex ) {
            id = tool.id();
            break;
            }
        if( id.isEmpty() )
          continue;
        }

      entry->mToolCalls[id].parseRequest( toolObj );

      changed = true;
      }
    }

  if( changed )
    emit lastEntryChanged( entry->mId );
  }





void SdAiAgent::completeToolCalls(SdAiEntry *entry)
  {
  if( entry == nullptr )
    return;

  for( auto &tool : entry->mToolCalls )
    tool.completeRequest();
  }





void SdAiAgent::finishResponse(bool isError)
  {
  SdAiEntry *entry = findEntry( mActiveAssistantId );
  quint64 entryId = 0;

  if( entry != nullptr ) {
    entryId = entry->mId;
    entry->mState = isError ? SdAiState::Error : SdAiState::Done;
    if( isError && !mErrorMessage.isEmpty() ) {
      if( !entry->mText.isEmpty() )
        entry->mText.append( QStringLiteral("\n\n") );
      entry->mText.append( QStringLiteral("[Error: %1]").arg(mErrorMessage) );
      }
    //On finish we hide reasoning
    entry->mReasoningExpanded = false;
    emit lastEntryChanged( entryId );
    }

  if( !isError && entryId != 0 && entry->mToolCalls.size() ) {
    mFinishReason.clear();
    mErrorMessage.clear();
    executeToolCalls( entry );
    return;
    }

  mActiveAssistantId = 0;
  mFinishReason.clear();
  mErrorMessage.clear();
  setStatus( SdAiAgentStatus::Ready );
  }





void SdAiAgent::failActiveEntry(const QString &errorText)
  {
  SdAiEntry *entry = findEntry( mActiveAssistantId );
  if( entry != nullptr ) {
    entry->mKind = SdAiEntry::Error;
    entry->mState = SdAiState::Error;
    entry->mSendToLlm = false;
    entry->mText = errorText;
    entry->mToolCalls.clear();
    const quint64 entryId = entry->mId;
    mActiveAssistantId = 0;
    emit lastEntryChanged( entryId );
    }
  else {
    SdAiEntry errorEntry;
    errorEntry.mId = mNextEntryId++;
    errorEntry.mKind = SdAiEntry::Error;
    errorEntry.mState = SdAiState::Error;
    errorEntry.mSendToLlm = false;
    errorEntry.mText = errorText;
    const quint64 entryId = errorEntry.mId;
    mEntries.append( errorEntry );
    emit lastEntryChanged( entryId );
    }

  mActiveAssistantId = 0;
  setStatus( SdAiAgentStatus::Ready );
  }





void SdAiAgent::executeToolCalls(SdAiEntry *entry)
  {
  struct PendingToolCall
    {
    QString     mKey;
    QString     mName;
    QJsonObject mArguments;
    };

  const quint64 entryId = entry->mId;
  const quint64 runId = mRunId;

  QList<PendingToolCall> pendingCalls;
  for( auto it = entry->mToolCalls.begin(); it != entry->mToolCalls.end(); ++it ) {
    SdAiToolCall &tool = it.value();
    tool.setState( SdAiState::Running );
    tool.setResult( QString(), false );

    PendingToolCall pendingCall;
    pendingCall.mKey = it.key();
    pendingCall.mName = tool.name();
    pendingCall.mArguments = tool.arguments();
    pendingCalls.append( pendingCall );
    }

  emit lastEntryChanged( entryId );
  if( runId != mRunId )
    return;

  for( const PendingToolCall &pendingCall : std::as_const(pendingCalls) ) {
    if( mMcpServer == nullptr ) {
      onToolCallFinished( entryId, pendingCall.mKey, runId,
                          tr("MCP server is not configured"), true );
      continue;
      }

    if( pendingCall.mName.isEmpty() ) {
      onToolCallFinished( entryId, pendingCall.mKey, runId,
                          tr("Tool name is empty"), true );
      continue;
      }

    const bool accepted = mMcpServer->invokeTool( pendingCall.mName, pendingCall.mArguments, this,
      [this, entryId, toolKey = pendingCall.mKey, runId](const SvMcpToolResult &result) {
        const QString resultText = toolResultText( result );
        const bool isError = result.mIsError;
        QMetaObject::invokeMethod( this, [this, entryId, toolKey, runId, resultText, isError]() {
          onToolCallFinished( entryId, toolKey, runId, resultText, isError );
          }, Qt::QueuedConnection );
        } );

    if( !accepted )
      onToolCallFinished( entryId, pendingCall.mKey, runId,
                          tr("Failed to invoke tool: %1").arg(pendingCall.mName), true );
    }
  }





void SdAiAgent::onToolCallFinished(quint64 entryId, const QString &toolKey, quint64 runId,
                                   const QString &resultText, bool isError)
  {
  if( runId != mRunId )
    return;

  SdAiEntry *entry = findEntry( entryId );
  if( entry == nullptr )
    return;

  auto it = entry->mToolCalls.find( toolKey );
  if( it == entry->mToolCalls.end() )
    return;

  SdAiToolCall &call = it.value();
  call.setResult( (resultText.isEmpty() && isError) ? tr("Tool execution failed") : resultText,
                  isError );
  call.setState( isError ? SdAiState::Error : SdAiState::Done );
  emit lastEntryChanged( entryId );

  bool allFinished = true;
  bool hasRunning = false;
  bool hasAwaiting = false;
  for( auto toolIt = entry->mToolCalls.constBegin(); toolIt != entry->mToolCalls.constEnd(); ++toolIt ) {
    const SdAiState state = toolIt.value().state();
    if( state == SdAiState::Idle || state == SdAiState::Running ) {
      allFinished = false;
      if( state == SdAiState::Running )
        hasRunning = true;
      }
    else if( state == SdAiState::AwaitingConfirmation ) {
      allFinished = false;
      hasAwaiting = true;
      }
    }

  if( allFinished )
    onToolCallsFinished( entryId, runId );
  else if( hasAwaiting && !hasRunning )
    setStatus( SdAiAgentStatus::AwaitingConfirmation );
  }





void SdAiAgent::onToolCallsFinished(quint64 entryId, quint64 runId)
  {
  if( runId != mRunId )
    return;

  if( findEntry( entryId ) == nullptr )
    return;

  SdAiEntry assistantEntry;
  assistantEntry.mId = mNextEntryId++;
  assistantEntry.mKind = SdAiEntry::Assistant;
  assistantEntry.mState = SdAiState::Running;
  const quint64 assistantId = assistantEntry.mId;
  mEntries.append( assistantEntry );

  mActiveAssistantId = assistantId;
  emit lastEntryChanged( assistantId );
  startRequest();
  }





void SdAiAgent::abortReply()
  {
  if( mReply == nullptr )
    return;

  QNetworkReply *reply = mReply;
  mReply = nullptr;
  reply->disconnect( this );
  reply->abort();
  reply->deleteLater();
  }





void SdAiAgent::ask(const QString &query)
  {
  const QString queryText = query.trimmed();
  if( queryText.isEmpty() || mStatus != SdAiAgentStatus::Ready )
    return;

  ++mRunId;
  mLoopCount = 0;

  SdAiEntry userEntry;
  userEntry.mId = mNextEntryId++;
  userEntry.mKind = SdAiEntry::User;
  userEntry.mState = SdAiState::Done;
  userEntry.mText = queryText;
  const quint64 userId = userEntry.mId;
  mEntries.append( userEntry );
  emit lastEntryChanged( userId );

  SdAiEntry assistantEntry;
  assistantEntry.mId = mNextEntryId++;
  assistantEntry.mKind = SdAiEntry::Assistant;
  assistantEntry.mState = SdAiState::Running;
  const quint64 assistantId = assistantEntry.mId;
  mEntries.append( assistantEntry );

  mActiveAssistantId = assistantId;
  setStatus( SdAiAgentStatus::Working );
  emit lastEntryChanged( assistantId );

  startRequest();
  }





void SdAiAgent::cancel()
  {
  if( mStatus == SdAiAgentStatus::Ready && mActiveAssistantId == 0 )
    return;

  ++mRunId;
  abortReply();

  SdAiEntry *entry = findEntry( mActiveAssistantId );
  if( entry != nullptr ) {
    entry->mState = SdAiState::Cancelled;
    for( auto it = entry->mToolCalls.begin(); it != entry->mToolCalls.end(); ++it ) {
      const SdAiState state = it.value().state();
      if( state == SdAiState::Idle || state == SdAiState::Running )
        it.value().setState( SdAiState::Cancelled );
      }
    emit lastEntryChanged( entry->mId );
    }

  mActiveAssistantId = 0;
  mBuffer.clear();
  mFinishReason.clear();
  mErrorMessage.clear();
  mLoopCount = 0;
  setStatus( SdAiAgentStatus::Ready );
  }





void SdAiAgent::handleLink(const QUrl &url)
  {
  const QString link = url.toString();

  if( link.startsWith( SdAiEntry::acceptagePrefix() ) )
    return;

  if( link.startsWith( SdAiEntry::togglePrefix() ) ) {
    for( SdAiEntry &entry : mEntries ) {
      const quint64 entryId = entry.mId;
      if( entry.handleLink( link ) ) {
        if( !mEntries.isEmpty() && mEntries.last().mId == entryId )
          emit lastEntryChanged( entryId );
        else
          emit historyUpdate();
        return;
        }
      }
    }
  }





void SdAiAgent::historyReset()
  {
  ++mRunId;
  abortReply();

  mActiveAssistantId = 0;
  mBuffer.clear();
  mFinishReason.clear();
  mErrorMessage.clear();
  mLoopCount = 0;
  mEntries.clear();
  setStatus( SdAiAgentStatus::Ready );
  emit historyUpdate();
  }
