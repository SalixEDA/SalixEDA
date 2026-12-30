
#include "SvMcpTransport.h"
#include "SvMcpServer.h"

#include <QMetaObject>
#include <QThread>

namespace
{
  constexpr int kErrorParse          = -32700;
  constexpr int kErrorInvalidRequest = -32600;
  constexpr int kErrorMethodNotFound = -32601;
  constexpr int kErrorInvalidParams  = -32602;
  constexpr int kErrorInternal       = -32603;

  const QString kProtocolVersion = QStringLiteral("2024-11-05");
}

SvMcpServer::SvMcpServer(const QString& serverName, const QString& serverVersion, QObject* parent)
  : QObject(parent)
  , mServerName(serverName)
  , mServerVersion(serverVersion)
  {
  }





SvMcpServer::~SvMcpServer() = default;





void SvMcpServer::setTransport(SvMcpTransport* transport)
  {
  if( mTransport == transport )
    return;

  if( mTransport != nullptr )
    disconnect(mTransport, nullptr, this, nullptr);

  mTransport = transport;
  mIsInitialized = false;
  mSubscribedUris.clear();

  if( mTransport != nullptr ) {
    connect(mTransport, &SvMcpTransport::messageReceived, this, &SvMcpServer::onMessageReceived);
    connect(mTransport, &SvMcpTransport::clientDisconnected, this, &SvMcpServer::onClientDisconnected);
    }
  }





SvMcpTransport* SvMcpServer::transport() const
  {
  return mTransport;
  }





void SvMcpServer::setInstructions(const QString& instructions)
  {
  mInstructions = instructions;
  }





QJsonArray SvMcpServer::toolList(bool availableOnly) const
  {
  QJsonArray toolsArray;
  for( auto it = mTools.constBegin(); it != mTools.constEnd(); ++it ) {
    const ToolEntry& entry = it.value();
    if( availableOnly && entry.mIsAvailable && !entry.mIsAvailable() )
      continue;
    QJsonObject item;
    item.insert(QStringLiteral("name"), entry.mName);
    item.insert(QStringLiteral("description"), entry.mDescription);
    item.insert(QStringLiteral("inputSchema"), entry.mInputSchema);
    toolsArray.append(item);
    }
  return toolsArray;
  }




bool SvMcpServer::invokeTool(const QString& name, const QJsonObject& arguments, QObject* context, ToolResultCallback callback)
  {
  if( !callback )
    return false;

  if( QThread::currentThread() != thread() ) {
    const bool hasContext = context != nullptr;
    QPointer<QObject> guard(context);
    QMetaObject::invokeMethod(this, [this, name, arguments, guard, hasContext, callback]() {
      if( hasContext && guard.isNull() )
        return;
      invokeTool(name, arguments, hasContext ? guard.data() : nullptr, callback);
      }, Qt::QueuedConnection);
    return true;
    }

  if( !mTools.contains(name) ) {
    callback(SvMcpToolResult::error(QStringLiteral("Unknown tool: %1").arg(name)));
    return true;
    }

  const ToolEntry& entry = mTools.value(name);
  if( !entry.mHandler ) {
    callback(SvMcpToolResult::error(QStringLiteral("Tool handler is not set: %1").arg(name)));
    return true;
    }

  if( entry.mIsAvailable && !entry.mIsAvailable() ) {
    callback(SvMcpToolResult::error(QStringLiteral("Tool is not available in current state: %1").arg(name)));
    return true;
    }

  quint64 localId = ++mNextLocalToolCallId;
  if( localId == 0 )
    localId = ++mNextLocalToolCallId;

  LocalToolCall localCall;
  localCall.mHasContext = context != nullptr;
  localCall.mContext = context;
  localCall.mCallback = std::move(callback);
  mLocalToolCalls.insert(localId, std::move(localCall));

  if( context != nullptr && context != this ) {
    connect(context, &QObject::destroyed, this, [this, localId]() {
      mLocalToolCalls.remove(localId);
      });
    }

  const SvMcpToolCallId callId{QJsonValue(), localId};
  entry.mHandler(this, callId, arguments);
  return true;
  }




void SvMcpServer::addTool(const QString& name, const QString& description, const QJsonObject& inputSchema, ToolHandler handler, ToolAvailablePredicate isAvailable)
  {
  ToolEntry entry;
  entry.mName = name;
  entry.mDescription = description;
  entry.mInputSchema = inputSchema;
  entry.mHandler = std::move(handler);
  entry.mIsAvailable = std::move(isAvailable);

  mTools.insert(name, std::move(entry));
  }

void SvMcpServer::addTool(const QString &name, const QString &description, std::initializer_list<SvMcpToolParam> params, ToolHandler handler, ToolAvailablePredicate isAvailable)
  {
  addTool(name, description, makeToolSchema(params), std::move(handler), std::move(isAvailable));
  }




void SvMcpServer::removeTool(const QString& name)
  {
  mTools.remove(name);
  }

QJsonObject SvMcpServer::buildObjectSchema(const QList<SvMcpToolParam> &params)
  {
  QJsonObject properties;
  QJsonArray requiredList;

  for( const auto& p : params ) {
    QJsonObject propObj;
    propObj["type"] = p.mType;
    propObj["description"] = p.mDescription;

    if( !p.mEnumValues.isEmpty() ) {
      propObj["enum"] = QJsonArray::fromStringList(p.mEnumValues);
      }

    if( p.mType == "object" ) {
      // Рекурсивно собираем вложенную структуру
      QJsonObject nested = buildObjectSchema(p.mSubParams);
      propObj["properties"] = nested["properties"];
      if (nested.contains("required")) {
        propObj["required"] = nested["required"];
        }
      }
    else if( p.mType == "array" ) {
      if( p.mItemType == "object" && !p.mSubParams.isEmpty() ) {
        // Элемент массива — структура
        propObj["items"] = buildObjectSchema(p.mSubParams);
        }
      else if( !p.mItemType.isEmpty() ) {
        // Элемент массива — примитив (например, массив int)
        propObj["items"] = QJsonObject{{"type", p.mItemType}};
        }
      }

    properties[p.mName] = propObj;
    if( p.mRequired ) {
      requiredList.append( p.mName );
      }
    }

  QJsonObject schema;
  schema["type"] = "object";
  schema["properties"] = properties;
  if (!requiredList.isEmpty()) {
    schema["required"] = requiredList;
    }
  return schema;
  }




QJsonObject SvMcpServer::makeToolSchema(std::initializer_list<SvMcpToolParam> params)
  {
  return buildObjectSchema(QList<SvMcpToolParam>(params));
  }





void SvMcpServer::addResource(const QString& uri, const QString& name, const QString& description, const QString& mimeType, ResourceHandler handler)
  {
  ResourceEntry entry;
  entry.mUri = uri;
  entry.mName = name;
  entry.mDescription = description;
  entry.mMimeType = mimeType;
  entry.mHandler = std::move(handler);

  mResources.insert(uri, std::move(entry));
  }





void SvMcpServer::removeResource(const QString& uri)
  {
  mResources.remove(uri);
  mSubscribedUris.remove(uri);
  }





void SvMcpServer::addResourceTemplate(const QString& uriTemplate, const QString& name, const QString& description, const QString& mimeType, ResourceTemplateHandler handler)
  {
  ResourceTemplateEntry entry;
  entry.mUriTemplate = uriTemplate;
  entry.mName = name;
  entry.mDescription = description;
  entry.mMimeType = mimeType;
  entry.mCompiledRegex = compileUriTemplate(uriTemplate, entry.mVariableNames);
  entry.mHandler = std::move(handler);

  mResourceTemplates.insert(uriTemplate, std::move(entry));
  }





void SvMcpServer::removeResourceTemplate(const QString& uriTemplate)
  {
  mResourceTemplates.remove(uriTemplate);
  }






void SvMcpServer::addPrompt(const QString& name, const QString& description, const QList<SvMcpPromptArgument>& arguments, PromptHandler handler)
  {
  PromptEntry entry;
  entry.mName = name;
  entry.mDescription = description;
  entry.mArguments = arguments;
  entry.mHandler = std::move(handler);

  mPrompts.insert(name, std::move(entry));
  }






void SvMcpServer::removePrompt(const QString& name)
  {
  mPrompts.remove(name);
  }






void SvMcpServer::replyLocalToolCall(const SvMcpToolCallId& callId, const SvMcpToolResult& result)
  {
  auto it = mLocalToolCalls.find(callId.mLocalId);
  if( it == mLocalToolCalls.end() )
    return;

  LocalToolCall localCall = std::move(it.value());
  mLocalToolCalls.erase(it);

  if( localCall.mHasContext && localCall.mContext.isNull() )
    return;

  if( localCall.mCallback )
    localCall.mCallback(result);
  }




void SvMcpServer::reply(SvMcpToolCallId callId, const SvMcpToolResult& result)
  {
  if( QThread::currentThread() != thread() ) {
    QMetaObject::invokeMethod(this, [this, callId, result]() {
      reply(callId, result);
      }, Qt::QueuedConnection);
    return;
    }

  if( callId.mLocalId != 0 ) {
    replyLocalToolCall(callId, result);
    return;
    }

  QJsonObject payload;
  payload.insert(QStringLiteral("content"), result.mContent);
  payload.insert(QStringLiteral("isError"), result.mIsError);

  sendResult(callId.mId, payload);
  }





void SvMcpServer::reply(SvMcpToolCallId callId, const QString& text, bool isError)
  {
  SvMcpToolResult result;
  result.addText( text );
  result.setError( isError );

  reply(callId, result);
  }



void SvMcpServer::reply(SvMcpToolCallId callId, const QJsonObject &json, bool isError)
  {
  SvMcpToolResult result;
  result.addObject( json );
  result.setError( isError );

  reply(callId, result);
  }





void SvMcpServer::reply(SvMcpToolCallId callId, const QImage &image, const QString &caption, const char *format)
  {
  SvMcpToolResult result;
  result.addImage( image, caption, format );

  reply(callId, result);
  }




void SvMcpServer::reply(SvMcpToolCallId callId, const QStringList &csvLines, const QString &caption)
  {
  SvMcpToolResult result;
  result.addCsv( csvLines, caption );

  reply(callId, result);
  }





void SvMcpServer::reply(SvMcpResourceCallId callId, const SvMcpResourceContent& content)
  {
  if( QThread::currentThread() != thread() ) {
    QMetaObject::invokeMethod(this, [this, callId, content]() {
      reply(callId, content);
      }, Qt::QueuedConnection);
    return;
    }

  QJsonObject item;
  item.insert(QStringLiteral("uri"), content.mUri.isEmpty() ? callId.mUri : content.mUri);

  if( !content.mMimeType.isEmpty() )
    item.insert(QStringLiteral("mimeType"), content.mMimeType);

  if( !content.mBlob.isEmpty() )
    item.insert(QStringLiteral("blob"), QString::fromLatin1(content.mBlob.toBase64()));
  else
    item.insert(QStringLiteral("text"), content.mText);

  QJsonArray contents;
  contents.append(item);

  QJsonObject payload;
  payload.insert(QStringLiteral("contents"), contents);

  sendResult(callId.mId, payload);
  }





void SvMcpServer::reply(SvMcpResourceCallId callId, const QString& text, const QString& mimeType)
  {
  SvMcpResourceContent content;
  content.mUri = callId.mUri;
  content.mMimeType = mimeType;
  content.mText = text;

  reply(callId, content);
  }





void SvMcpServer::reply(SvMcpPromptCallId callId, const SvMcpPromptResult& result)
  {
  if( QThread::currentThread() != thread() ) {
    QMetaObject::invokeMethod(this, [this, callId, result]() {
      reply(callId, result);
      }, Qt::QueuedConnection);
    return;
    }

  QJsonObject payload;
  if( !result.mDescription.isEmpty() )
    payload.insert(QStringLiteral("description"), result.mDescription);
  payload.insert(QStringLiteral("messages"), result.mMessages);

  sendResult(callId.mId, payload);
  }






void SvMcpServer::replyError(SvMcpToolCallId callId, int code, const QString& message)
  {
  if( QThread::currentThread() != thread() ) {
    QMetaObject::invokeMethod(this, [this, callId, code, message]() {
      replyError(callId, code, message);
      }, Qt::QueuedConnection);
    return;
    }

  if( callId.mLocalId != 0 ) {
    replyLocalToolCall(callId, SvMcpToolResult::error(message));
    return;
    }

  sendError(callId.mId, code, message);
  }





void SvMcpServer::replyError(SvMcpResourceCallId callId, int code, const QString& message)
  {
  if( QThread::currentThread() != thread() ) {
    QMetaObject::invokeMethod(this, [this, callId, code, message]() {
      replyError(callId, code, message);
      }, Qt::QueuedConnection);
    return;
    }

  sendError(callId.mId, code, message);
  }






void SvMcpServer::replyError(SvMcpPromptCallId callId, int code, const QString& message)
  {
  if( QThread::currentThread() != thread() ) {
    QMetaObject::invokeMethod(this, [this, callId, code, message]() {
      replyError(callId, code, message);
      }, Qt::QueuedConnection);
    return;
    }

  sendError(callId.mId, code, message);
  }





void SvMcpServer::notifyResourceUpdated(const QString& uri)
  {
  if( !mIsInitialized || !mSubscribedUris.contains(uri) )
    return;

  QJsonObject params;
  params.insert(QStringLiteral("uri"), uri);
  sendNotification(QStringLiteral("notifications/resources/updated"), params);
  }





void SvMcpServer::notifyResourceListChanged()
  {
  if( !mIsInitialized )
    return;

  sendNotification(QStringLiteral("notifications/resources/list_changed"));
  }





void SvMcpServer::notifyToolListChanged()
  {
  if( !mIsInitialized )
    return;

  sendNotification(QStringLiteral("notifications/tools/list_changed"));
  }




void SvMcpServer::notifyPromptListChanged()
  {
  if( !mIsInitialized )
    return;

  sendNotification(QStringLiteral("notifications/prompts/list_changed"));
  }





void SvMcpServer::onMessageReceived(const QJsonObject& message)
  {
  if( message.value(QStringLiteral("jsonrpc")).toString() != QStringLiteral("2.0") ) {
    emit protocolError(QStringLiteral("Invalid JSON-RPC version"));
    if( message.contains(QStringLiteral("id")) )
      sendError(message.value(QStringLiteral("id")), kErrorInvalidRequest, QStringLiteral("Invalid JSON-RPC version"));
    return;
    }

  const QString method = message.value(QStringLiteral("method")).toString();
  if( method.isEmpty() ) {
    emit protocolError(QStringLiteral("Missing method field in JSON-RPC message"));
    return;
    }

  const QJsonObject params = message.value(QStringLiteral("params")).toObject();

  if (message.contains(QStringLiteral("id")) && !message.value(QStringLiteral("id")).isNull()) {
    handleRequest(message.value(QStringLiteral("id")), method, params);
    }
  else {
    handleNotification(method, params);
    }
  }




void SvMcpServer::onClientDisconnected()
  {
  mIsInitialized = false;
  mSubscribedUris.clear();
  }





void SvMcpServer::handleRequest(const QJsonValue& id, const QString& method, const QJsonObject& params)
  {
  if( method == QStringLiteral("initialize") )
    handleInitialize(id, params);

  else if( method == QStringLiteral("ping") )
    handlePing(id);

  else if( method == QStringLiteral("tools/list") )
    handleToolsList(id);

  else if( method == QStringLiteral("tools/call") )
    handleToolsCall(id, params);

  else if( method == QStringLiteral("resources/list") )
    handleResourcesList(id);

  else if( method == QStringLiteral("resources/templates/list") )
    handleResourcesTemplatesList(id);

  else if( method == QStringLiteral("resources/read") )
    handleResourcesRead(id, params);

  else if( method == QStringLiteral("resources/subscribe") )
    handleResourcesSubscribe(id, params);

  else if( method == QStringLiteral("resources/unsubscribe") )
    handleResourcesUnsubscribe(id, params);

  else if( method == QStringLiteral("prompts/list") )
    handlePromptsList(id);

  else if( method == QStringLiteral("prompts/get") )
    handlePromptsGet(id, params);

  else
    sendError(id, kErrorMethodNotFound, QStringLiteral("Method not found: %1").arg(method) );
  }





void SvMcpServer::handleNotification(const QString& method, const QJsonObject& params)
  {
  Q_UNUSED(params);
  if( method == QStringLiteral("notifications/initialized") ) {
    mIsInitialized = true;
    }
  }




void SvMcpServer::handleInitialize(const QJsonValue& id, const QJsonObject& params)
  {
  QJsonObject capabilities;
  if( !mTools.isEmpty() ) {
    QJsonObject toolsCap;
    toolsCap.insert(QStringLiteral("listChanged"), true);
    capabilities.insert(QStringLiteral("tools"), toolsCap);
    }
  if( !mResources.isEmpty() || !mResourceTemplates.isEmpty() ) {
    QJsonObject resourcesCap;
    resourcesCap.insert(QStringLiteral("subscribe"), true);
    resourcesCap.insert(QStringLiteral("listChanged"), true);
    capabilities.insert(QStringLiteral("resources"), resourcesCap);
    }
  if( !mPrompts.isEmpty() ) {
    QJsonObject promptsCap;
    promptsCap.insert(QStringLiteral("listChanged"), true);
    capabilities.insert(QStringLiteral("prompts"), promptsCap);
    }
  QJsonObject serverInfo;
  serverInfo.insert(QStringLiteral("name"), mServerName);
  serverInfo.insert(QStringLiteral("version"), mServerVersion);
  QJsonObject result;
  result.insert(QStringLiteral("protocolVersion"), kProtocolVersion);
  result.insert(QStringLiteral("capabilities"), capabilities);
  result.insert(QStringLiteral("serverInfo"), serverInfo);
  if( !mInstructions.isEmpty() )
    result.insert(QStringLiteral("instructions"), mInstructions);
  sendResult(id, result);
  emit clientInitialized(params.value(QStringLiteral("clientInfo")).toObject());
  }




void SvMcpServer::handlePing(const QJsonValue& id)
  {
  sendResult(id, QJsonObject());
  }




void SvMcpServer::handleToolsList(const QJsonValue& id)
  {
  QJsonObject result;
  result.insert(QStringLiteral("tools"), toolList());
  sendResult(id, result);
  }





void SvMcpServer::handleToolsCall(const QJsonValue& id, const QJsonObject& params)
  {
  const QString name = params.value(QStringLiteral("name")).toString();
  if( !mTools.contains(name) ) {
    sendError(id, kErrorInvalidParams, QStringLiteral("Unknown tool: %1").arg(name));
    return;
    }
  const ToolEntry& entry = mTools.value(name);
  if( !entry.mHandler ) {
    sendError(id, kErrorInternal, QStringLiteral("Tool handler is not set: %1").arg(name));
    return;
    }
  if( entry.mIsAvailable && !entry.mIsAvailable() ) {
    SvMcpToolResult result = SvMcpToolResult::error(QStringLiteral("Tool is not available in current state: %1").arg(name));
    QJsonObject payload;
    payload.insert(QStringLiteral("content"), result.mContent);
    payload.insert(QStringLiteral("isError"), result.mIsError);
    sendResult(id, payload);
    return;
    }
  const QJsonObject arguments = params.value(QStringLiteral("arguments")).toObject();
  SvMcpToolCallId callId{id};
  entry.mHandler(this, callId, arguments);
  }





void SvMcpServer::handleResourcesList(const QJsonValue& id)
  {
  QJsonArray resourcesArray;
  for( auto it = mResources.constBegin(); it != mResources.constEnd(); ++it ) {
    const ResourceEntry& entry = it.value();
    QJsonObject item;
    item.insert(QStringLiteral("uri"), entry.mUri);
    item.insert(QStringLiteral("name"), entry.mName);
    if( !entry.mDescription.isEmpty() )
      item.insert(QStringLiteral("description"), entry.mDescription);
    if( !entry.mMimeType.isEmpty() )
      item.insert(QStringLiteral("mimeType"), entry.mMimeType);
    resourcesArray.append(item);
    }
  QJsonObject result;
  result.insert(QStringLiteral("resources"), resourcesArray);
  sendResult(id, result);
  }





void SvMcpServer::handleResourcesTemplatesList(const QJsonValue& id)
  {
  QJsonArray templatesArray;
  for( auto it = mResourceTemplates.constBegin(); it != mResourceTemplates.constEnd(); ++it ) {
    const ResourceTemplateEntry& entry = it.value();
    QJsonObject item;
    item.insert(QStringLiteral("uriTemplate"), entry.mUriTemplate);
    item.insert(QStringLiteral("name"), entry.mName);
    if( !entry.mDescription.isEmpty() )
      item.insert(QStringLiteral("description"), entry.mDescription);
    if( !entry.mMimeType.isEmpty() )
      item.insert(QStringLiteral("mimeType"), entry.mMimeType);
    templatesArray.append(item);
    }
  QJsonObject result;
  result.insert(QStringLiteral("resourceTemplates"), templatesArray);
  sendResult(id, result);
  }





void SvMcpServer::handleResourcesRead(const QJsonValue& id, const QJsonObject& params)
  {
  const QString uri = params.value(QStringLiteral("uri")).toString();
  if( uri.isEmpty() ) {
    sendError(id, kErrorInvalidParams, QStringLiteral("Missing resource URI"));
    return;
    }
  SvMcpResourceCallId callId{id, uri};
  if( mResources.contains(uri) ) {
    const ResourceEntry& entry = mResources.value(uri);
    if( !entry.mHandler ) {
      sendError(id, kErrorInternal, QStringLiteral("Resource handler is not set: %1").arg(uri));
      return;
      }
    entry.mHandler(this, callId);
    return;
    }
  for( auto it = mResourceTemplates.constBegin(); it != mResourceTemplates.constEnd(); ++it ) {
    const ResourceTemplateEntry& entry = it.value();
    const QRegularExpressionMatch match = entry.mCompiledRegex.match(uri);
    if( match.hasMatch() ) {
      if( !entry.mHandler ) {
        sendError(id, kErrorInternal, QStringLiteral("Resource template handler is not set"));
        return;
        }
      QMap<QString, QString> variables;
      for( const QString& varName : entry.mVariableNames ) {
        variables.insert(varName, match.captured(varName));
        }
      entry.mHandler(this, callId, variables);
      return;
      }
    }
  sendError(id, kErrorInvalidParams, QStringLiteral("Resource not found: %1").arg(uri));
  }





void SvMcpServer::handleResourcesSubscribe(const QJsonValue& id, const QJsonObject& params)
  {
  const QString uri = params.value(QStringLiteral("uri")).toString();
  if( uri.isEmpty() ) {
    sendError(id, kErrorInvalidParams, QStringLiteral("Missing resource URI"));
    return;
    }
  mSubscribedUris.insert(uri);
  sendResult(id, QJsonObject());
  }






void SvMcpServer::handleResourcesUnsubscribe(const QJsonValue& id, const QJsonObject& params)
  {
  const QString uri = params.value(QStringLiteral("uri")).toString();
  mSubscribedUris.remove(uri);
  sendResult(id, QJsonObject());
  }




void SvMcpServer::handlePromptsList(const QJsonValue& id)
  {
  QJsonArray promptsArray;
  for( auto it = mPrompts.constBegin(); it != mPrompts.constEnd(); ++it ) {
    const PromptEntry& entry = it.value();
    QJsonObject item;
    item.insert(QStringLiteral("name"), entry.mName);
    if( !entry.mDescription.isEmpty() )
      item.insert(QStringLiteral("description"), entry.mDescription);
    if( !entry.mArguments.isEmpty() ) {
      QJsonArray argsArray;
      for( const SvMcpPromptArgument& arg : entry.mArguments ) {
        QJsonObject argObj;
        argObj.insert(QStringLiteral("name"), arg.mName);
        if( !arg.mDescription.isEmpty() )
          argObj.insert(QStringLiteral("description"), arg.mDescription);
        argObj.insert(QStringLiteral("required"), arg.mRequired);
        argsArray.append(argObj);
        }
      item.insert(QStringLiteral("arguments"), argsArray);
      }
    promptsArray.append(item);
    }
  QJsonObject result;
  result.insert(QStringLiteral("prompts"), promptsArray);
  sendResult(id, result);
  }





void SvMcpServer::handlePromptsGet(const QJsonValue& id, const QJsonObject& params)
  {
  const QString name = params.value(QStringLiteral("name")).toString();
  if( !mPrompts.contains(name) ) {
    sendError(id, kErrorInvalidParams, QStringLiteral("Unknown prompt: %1").arg(name));
    return;
    }
  const PromptEntry& entry = mPrompts.value(name);
  if( !entry.mHandler ) {
    sendError(id, kErrorInternal, QStringLiteral("Prompt handler is not set: %1").arg(name));
    return;
    }
  const QJsonObject rawArgs = params.value(QStringLiteral("arguments")).toObject();
  QMap<QString, QString> arguments;
  for( auto it = rawArgs.constBegin(); it != rawArgs.constEnd(); ++it ) {
    arguments.insert(it.key(), it.value().toString());
    }
  SvMcpPromptCallId callId{id};
  entry.mHandler(this, callId, arguments);
  }




void SvMcpServer::sendResult(const QJsonValue& id, const QJsonObject& result)
  {
  if( mTransport == nullptr )
    return;
  QJsonObject response;
  response.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
  response.insert(QStringLiteral("id"), id);
  response.insert(QStringLiteral("result"), result);
  mTransport->sendMessage(response);
  }






void SvMcpServer::sendError(const QJsonValue& id, int code, const QString& message, const QJsonValue& data)
  {
  if( mTransport == nullptr )
    return;
  QJsonObject errorObj;
  errorObj.insert(QStringLiteral("code"), code);
  errorObj.insert(QStringLiteral("message"), message);
  if( !data.isUndefined() && !data.isNull() )
    errorObj.insert(QStringLiteral("data"), data);
  QJsonObject response;
  response.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
  response.insert(QStringLiteral("id"), id);
  response.insert(QStringLiteral("error"), errorObj);
  mTransport->sendMessage(response);
  }






void SvMcpServer::sendNotification(const QString& method, const QJsonObject& params)
  {
  if( mTransport == nullptr )
    return;
  QJsonObject notification;
  notification.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
  notification.insert(QStringLiteral("method"), method);
  if (!params.isEmpty())
    notification.insert(QStringLiteral("params"), params);
  mTransport->sendMessage(notification);
  }






QRegularExpression SvMcpServer::compileUriTemplate(const QString& uriTemplate, QList<QString>& variableNames)
  {
  variableNames.clear();
  static const QRegularExpression placeholderRegex(QStringLiteral("\\{([a-zA-Z0-9_]+)\\}"));
  QString pattern = QStringLiteral("^");
  qsizetype lastPos = 0;
  QRegularExpressionMatchIterator it = placeholderRegex.globalMatch(uriTemplate);
  while( it.hasNext() ) {
    const QRegularExpressionMatch match = it.next();
    const QString literalPart = uriTemplate.mid(lastPos, match.capturedStart() - lastPos);
    pattern += QRegularExpression::escape(literalPart);
    const QString varName = match.captured(1);
    variableNames.append(varName);
    pattern += QStringLiteral("(?<%1>[^/]+)").arg(varName);
    lastPos = match.capturedEnd();
    }
  pattern += QRegularExpression::escape(uriTemplate.mid(lastPos));
  pattern += QStringLiteral("$");
  return QRegularExpression(pattern);
  }

