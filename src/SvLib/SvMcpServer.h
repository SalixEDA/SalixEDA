/*
Project "SvLib common library."
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev

Internet
  www.SalixEDA.org

Description
  Transport-independent Model Context Protocol (MCP) server implementation.
  The server owns registries of tools, resources, resource templates and prompts,
  builds JSON schemas for typed tool parameters and dispatches JSON-RPC requests
  received from an attached SvMcpTransport.

  Tools can also be listed and invoked directly inside the process without a
  transport through toolList() and invokeTool(). Results of both transport-based
  and in-process calls are delivered by the thread-safe reply() methods.

  Coding conventions: camelCase identifiers without underscores; member variables
  use the m prefix; functions start with a lowercase letter; type names start with
  an uppercase letter; spaces only; two spaces per indentation level.

History
  29.12.2026 v1 Initial version
  29.12.2026 v2 Append direct in-process tool listing and invocation
  29.12.2026 v3 Append tool availability predicates and filtered tool list

*/
#ifndef SVMCPSERVER_H
#define SVMCPSERVER_H

#include <QByteArray>
#include <QHash>
#include <QMap>
#include <QPointer>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QJsonDocument>
#include <QList>
#include <QObject>
#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QImage>
#include <QBuffer>
#include <functional>


//!
//! \brief Strongly-typed identifier for pending tool call request
//!
struct SvMcpToolCallId
  {
    QJsonValue mId;          //!< JSON-RPC request identifier
    quint64    mLocalId = 0; //!< Nonzero for in-process tool call
  };




//!
//! \brief Strongly-typed identifier for pending resource read request
//!
struct SvMcpResourceCallId
  {
    QJsonValue mId;  //!< JSON-RPC request identifier
    QString    mUri; //!< Requested resource URI
  };






//!
//! \brief Strongly-typed identifier for pending prompt get request
//!
struct SvMcpPromptCallId
  {
    QJsonValue mId; //!< JSON-RPC request identifier
  };




//!
//! \brief Result payload for MCP tool execution
//!
struct SvMcpToolResult
  {
    QJsonArray mContent;         //!< Array of MCP content items (text, image, resource)
    bool       mIsError = false; //!< True if tool execution ended with domain-level error

    //!
    //! \brief addText Adds plain text block
    //! \param text    Text to add
    //! \return
    //!
    SvMcpToolResult& addText(const QString& text)
      {
      if( !text.isEmpty() ) {
        mContent.append(QJsonObject{
                          { QStringLiteral("type"), QStringLiteral("text") },
                          { QStringLiteral("text"), text }
                        });
        }
      return *this;
      }

    //!
    //! \brief addObject Adds JSON object serialized as compact text block
    //! \param json   JSON object to serialize
    //! \param format Output JSON format (compact or indented)
    //! \return       Reference to this result object
    //!
    SvMcpToolResult& addObject(const QJsonObject& json, QJsonDocument::JsonFormat format = QJsonDocument::Compact)
      {
      mContent.append(QJsonObject{
                        { QStringLiteral("type"), QStringLiteral("text") },
                        { QStringLiteral("text"), QString::fromUtf8(QJsonDocument(json).toJson(format)) }
                      });
      return *this;
      }

    //!
    //! \brief addImage Encodes QImage and adds it as MCP image content block
    //! \param image   Image to encode; null images are ignored
    //! \param caption Optional text caption added before the image
    //! \param format  Image encoding format, for example "PNG" or "JPEG"
    //! \param quality Encoding quality (-1 uses the default encoder quality)
    //! \return        Reference to this result object
    //!
    SvMcpToolResult& addImage(const QImage& image, const QString &caption = QString{}, const char* format = "PNG", int quality = -1)
      {
      if( image.isNull() ) {
        return *this;
        }

      if( !caption.isEmpty() )
        addText( caption );

      QByteArray bytes;
      QBuffer buffer(&bytes);
      buffer.open(QIODevice::WriteOnly);
      if( !image.save(&buffer, format, quality) ) {
        return *this;
        }

      const QString mimeType = QStringLiteral("image/%1").arg(QString::fromLatin1(format).toLower());

      mContent.append(QJsonObject{
                        { QStringLiteral("type"),     QStringLiteral("image") },
                        { QStringLiteral("data"),     QString::fromLatin1(bytes.toBase64()) },
                        { QStringLiteral("mimeType"), mimeType }
                      });
      return *this;
      }

    //!
    //! \brief addCsv   Adds CSV rows as an embedded MCP text/csv resource
    //! \param csvLines CSV rows joined with newline characters
    //! \param caption  Optional short text caption added before the resource
    //! \param uri      Resource URI identifying the embedded CSV document
    //! \return         Reference to this result object
    //!
    SvMcpToolResult& addCsv(const QStringList& csvLines, const QString &caption = QString{}, const QString& uri = QStringLiteral("templog://data/export.csv") )
      {
      if( !caption.isEmpty() )
        addText( caption );

      mContent.append(QJsonObject{
                        { QStringLiteral("type"), QStringLiteral("resource") },
                        { QStringLiteral("resource"), QJsonObject{
                            { QStringLiteral("uri"),      uri },
                            { QStringLiteral("mimeType"), QStringLiteral("text/csv") },
                            { QStringLiteral("text"),     csvLines.join(QLatin1Char('\n')) }
                          }
                        }
                      });
      return *this;
      }

    //!
    //! \brief setError Sets domain-level error flag
    //! \param isError True to mark tool result as an error
    //! \return        Reference to this result object
    //!
    SvMcpToolResult& setError(bool isError = true)
      {
      mIsError = isError;
      return *this;
      }

    //!
    //! \brief error   Factory helper for quick error responses
    //! \param message Human-readable error description
    //! \return        Tool result marked as error containing the message
    //!
    static SvMcpToolResult error(const QString& message)
      {
      SvMcpToolResult res;
      res.mIsError = true;
      res.addText(message);
      return res;
      }
  };





//!
//! \brief Content payload for MCP resource read response
//!
struct SvMcpResourceContent
  {
    QString    mUri;      //!< Resource URI
    QString    mMimeType; //!< MIME type of resource content
    QString    mText;     //!< UTF-8 text payload (used if mBlob is empty)
    QByteArray mBlob;     //!< Raw binary payload (encoded to Base64 automatically)
  };





//!
//! \brief Descriptor of single prompt argument
//!
struct SvMcpPromptArgument
  {
    QString mName;             //!< Argument name
    QString mDescription;      //!< Human-readable argument description
    bool    mRequired = false; //!< True if argument is mandatory
  };





//!
//! \brief Result payload for MCP prompt request
//!
struct SvMcpPromptResult
  {
    QString    mDescription; //!< Optional description of generated prompt
    QJsonArray mMessages;    //!< Array of prompt messages with role and content
  };



//!
//! \brief Descriptor of single tool input parameter
//!
struct SvMcpToolParam
  {
    QString               mName;             //!< Parameter name
    QString               mType;             //!< JSON Schema type: "integer", "number", "string", "boolean", "array" or "object"
    QString               mDescription;      //!< Human-readable parameter description for the LLM
    bool                  mRequired = false; //!< True if parameter is mandatory
    QStringList           mEnumValues = {};  //!< Allowed values for string parameters (empty if unrestricted)
    QString               mItemType = {};    //!< Item type for simple arrays, e.g. "integer" or "string"
    QList<SvMcpToolParam> mSubParams = {};   //!< Nested field descriptors for "object" type or arrays of objects

    //!
    //! \brief Int  Creates integer parameter descriptor
    //! \param name Parameter name
    //! \param desc Human-readable parameter description
    //! \param req  True if parameter is mandatory
    //! \return     Constructed parameter descriptor
    //!
    static SvMcpToolParam Int(QString name, QString desc, bool req = false) {
      return {std::move(name), "integer", std::move(desc), req};
      }

    //!
    //! \brief Number Creates number parameter descriptor
    //! \param name   Parameter name
    //! \param desc   Human-readable parameter description
    //! \param req    True if parameter is mandatory
    //! \return       Constructed parameter descriptor
    //!
    static SvMcpToolParam Number(QString name, QString desc, bool req = false) {
      return {std::move(name), "number", std::move(desc), req};
      }

    //!
    //! \brief Bool Creates boolean parameter descriptor
    //! \param name Parameter name
    //! \param desc Human-readable parameter description
    //! \param req  True if parameter is mandatory
    //! \return     Constructed parameter descriptor
    //!
    static SvMcpToolParam Bool(QString name, QString desc, bool req = false) {
      return {std::move(name), "boolean", std::move(desc), req};
      }

    //!
    //! \brief String Creates string parameter descriptor
    //! \param name   Parameter name
    //! \param desc   Human-readable parameter description
    //! \param req    True if parameter is mandatory
    //! \param enums  Allowed values (empty if unrestricted)
    //! \return       Constructed parameter descriptor
    //!
    static SvMcpToolParam String(QString name, QString desc, bool req = false, QStringList enums = {}) {
      return {std::move(name), "string", std::move(desc), req, std::move(enums)};
      }

    //!
    //! \brief Object Creates object parameter descriptor with nested fields
    //! \param name   Parameter name
    //! \param desc   Human-readable parameter description
    //! \param fields Nested field descriptors
    //! \param req    True if parameter is mandatory
    //! \return       Constructed parameter descriptor
    //!
    static SvMcpToolParam Object(QString name, QString desc, QList<SvMcpToolParam> fields, bool req = false) {
      return {std::move(name), "object", std::move(desc), req, {}, {}, std::move(fields)};
      }

    //!
    //! \brief ArrayOfObjects Creates array-of-objects parameter descriptor
    //! \param name           Parameter name
    //! \param desc           Human-readable parameter description
    //! \param itemFields     Nested field descriptors for array items
    //! \param req            True if parameter is mandatory
    //! \return               Constructed parameter descriptor
    //!
    static SvMcpToolParam ArrayOfObjects(QString name, QString desc, QList<SvMcpToolParam> itemFields, bool req = false) {
      return {std::move(name), "array", std::move(desc), req, {}, "object", std::move(itemFields)};
      }
  };



class SvMcpTransport;


//!
//! \brief Transport-independent Model Context Protocol (MCP) server
//!
//! Registers tools, resources, resource templates and prompts, handles MCP
//! JSON-RPC requests through the attached transport and supports direct
//! in-process tool invocation for embedded agents.
//!
//! The server object and its registries live in one thread. Tool, resource and
//! prompt handlers are invoked in that thread, while reply() may be called from
//! any thread and is marshalled back to the server thread automatically.
//!
class SvMcpServer : public QObject
  {
    Q_OBJECT

    //! \brief Callback type for registered tool handlers
    using ToolHandler             = std::function<void(SvMcpServer* server, SvMcpToolCallId callId, const QJsonObject& arguments)>;

    //! \brief Predicate type that reports whether a tool is available in current application state
    using ToolAvailablePredicate  = std::function<bool()>;

    //! \brief Callback type for in-process tool invocation completion
    using ToolResultCallback      = std::function<void(const SvMcpToolResult& result)>;

    //! \brief Callback type for registered resource read handlers
    using ResourceHandler         = std::function<void(SvMcpServer* server, SvMcpResourceCallId callId)>;

    //! \brief Callback type for registered resource template handlers
    using ResourceTemplateHandler = std::function<void(SvMcpServer* server, SvMcpResourceCallId callId, const QMap<QString, QString>& variables)>;

    //! \brief Callback type for registered prompt handlers
    using PromptHandler           = std::function<void(SvMcpServer* server, SvMcpPromptCallId callId, const QMap<QString, QString>& arguments)>;


    //!
    //! \brief Internal storage entry for registered tool
    //!
    struct ToolEntry
      {
        QString                mName;        //!< Tool identifier
        QString                mDescription; //!< Tool description
        QJsonObject            mInputSchema; //!< Input arguments JSON schema
        ToolHandler            mHandler;     //!< Execution callback
        ToolAvailablePredicate mIsAvailable; //!< Optional availability predicate (empty means always available)
      };


    //!
    //! \brief Internal storage entry for pending in-process tool call
    //!
    struct LocalToolCall
      {
        QPointer<QObject>  mContext;            //!< Optional context object guarding callback lifetime
        bool               mHasContext = false; //!< True if caller supplied a context object
        ToolResultCallback mCallback;           //!< Caller completion callback
      };


    //!
    //! \brief Internal storage entry for static resource
    //!
    struct ResourceEntry
      {
        QString         mUri;         //!< Resource URI
        QString         mName;        //!< Resource display name
        QString         mDescription; //!< Resource description
        QString         mMimeType;    //!< Resource MIME type
        ResourceHandler mHandler;     //!< Read callback
      };


    //!
    //! \brief Internal storage entry for URI template resource
    //!
    struct ResourceTemplateEntry
      {
        QString                 mUriTemplate;   //!< Raw URI template string
        QString                 mName;          //!< Template display name
        QString                 mDescription;   //!< Template description
        QString                 mMimeType;      //!< Default MIME type
        QRegularExpression      mCompiledRegex; //!< Compiled regex for URI matching
        QList<QString>          mVariableNames; //!< Ordered placeholder names
        ResourceTemplateHandler mHandler;       //!< Read callback
      };


    //!
    //! \brief Internal storage entry for prompt
    //!
    struct PromptEntry
      {
        QString                    mName;        //!< Prompt identifier
        QString                    mDescription; //!< Prompt description
        QList<SvMcpPromptArgument> mArguments;   //!< Prompt argument descriptors
        PromptHandler              mHandler;     //!< Generation callback
      };

    QString                              mServerName;              //!< Server application name
    QString                              mServerVersion;           //!< Server application version
    QString                              mInstructions;            //!< Optional instructions for LLM
    bool                                 mIsInitialized = false;   //!< True after client sends initialized notification
    SvMcpTransport*                      mTransport = nullptr;     //!< Active transport layer
    QMap<QString, ToolEntry>             mTools;                   //!< Registered tools map
    QHash<quint64, LocalToolCall>        mLocalToolCalls;          //!< Pending in-process tool calls
    quint64                              mNextLocalToolCallId = 0; //!< Monotonic in-process call identifier
    QMap<QString, ResourceEntry>         mResources;               //!< Registered static resources map
    QMap<QString, ResourceTemplateEntry> mResourceTemplates;       //!< Registered URI templates map
    QMap<QString, PromptEntry>           mPrompts;                 //!< Registered prompts map
    QSet<QString>                        mSubscribedUris;          //!< Set of resource URIs subscribed by client
  public:

    //!
    //! \brief SvMcpServer   Constructs MCP server instance
    //! \param serverName    Server implementation name reported during handshake
    //! \param serverVersion Server implementation version string
    //! \param parent        Parent QObject
    //!
    explicit SvMcpServer(const QString& serverName, const QString& serverVersion, QObject* parent = nullptr);

    //!
    //! \brief ~SvMcpServer Destroys MCP server instance
    //!
    ~SvMcpServer() override;

    //!
    //! \brief setTransport Attaches communication transport to server
    //! \param transport    Pointer to transport implementation
    //!
    void setTransport(SvMcpTransport* transport);

    //!
    //! \brief transport Returns currently attached transport
    //! \return          Pointer to SvMcpTransport or nullptr
    //!
    SvMcpTransport* transport() const;

    //!
    //! \brief setInstructions Sets optional system instructions sent to client on initialize
    //! \param instructions    Instructions text for LLM
    //!
    void            setInstructions(const QString& instructions);

    //!
    //! \brief instructions Returns mcp-server instructions
    //! \return             instructions
    //!
    QString         instructions() const { return mInstructions; }


    //!
    //! \brief toolList      Returns descriptors of registered tools in tools/list format
    //! \param availableOnly If true, only tools currently available in application state are returned
    //! \return              JSON array of objects with name, description and inputSchema
    //!
    //! Must be called in the thread the server object lives in.
    //!
    QJsonArray toolList(bool availableOnly = false) const;

    //!
    //! \brief invokeTool Calls registered tool directly inside the process
    //! \param name       Unique tool name
    //! \param arguments  JSON object with tool arguments
    //! \param context    Optional QObject guarding callback lifetime (if destroyed, result is dropped)
    //! \param callback   Completion callback receiving structured tool result
    //! \return           True if request was accepted; false if callback is empty
    //!
    //! Tool handlers may reply synchronously or asynchronously via reply(). If the tool is
    //! not found, has no handler or is unavailable in the current application state,
    //! callback is invoked with an error SvMcpToolResult.
    //!
    bool invokeTool(const QString& name,
                    const QJsonObject& arguments,
                    QObject* context,
                    ToolResultCallback callback);

    //!
    //! \brief addTool      Registers callable tool in server registry
    //! \param name         Unique tool name
    //! \param description  Human-readable tool description for LLM
    //! \param inputSchema  JSON Schema object describing input parameters
    //! \param handler      Callback invoked when client calls this tool
    //! \param isAvailable  Optional availability predicate evaluated for toolList(true) and invocation
    //!
    void addTool(const QString& name, const QString& description, const QJsonObject& inputSchema, ToolHandler handler,
                 ToolAvailablePredicate isAvailable = {} );

    //!
    //! \brief addTool      Registers callable tool in server registry using typed parameter list
    //! \param name         Unique tool name
    //! \param description  Human-readable tool description for LLM
    //! \param params       Typed list of input parameters
    //! \param handler      Callback invoked when client calls this tool
    //! \param isAvailable  Optional availability predicate evaluated for toolList(true) and invocation
    //!
    void addTool(const QString& name, const QString& description, std::initializer_list<SvMcpToolParam> params, ToolHandler handler,
                 ToolAvailablePredicate isAvailable = {} );

    //!
    //! \brief removeTool Unregisters tool by name
    //! \param name       Tool name to remove
    //!
    void removeTool(const QString& name);

    //!
    //! \brief buildObjectSchema Builds JSON Schema object from typed parameter list
    //! \param params            List of parameter descriptors
    //! \return                  JSON Schema object describing the input parameters
    //!
    QJsonObject buildObjectSchema(const QList<SvMcpToolParam>& params);

    //!
    //! \brief makeToolSchema Builds JSON Schema for tool input from typed parameter list
    //! \param params         Typed parameter descriptors
    //! \return               JSON Schema object with "type" and "properties" fields
    //!
    QJsonObject makeToolSchema(std::initializer_list<SvMcpToolParam> params = {});


    //!
    //! \brief addResource Registers static readable resource
    //! \param uri         Unique resource URI
    //! \param name        Human-readable resource name
    //! \param description Resource description
    //! \param mimeType    Default MIME type of resource
    //! \param handler     Callback invoked when client reads this resource
    //!
    void addResource(const QString& uri, const QString& name, const QString& description, const QString& mimeType, ResourceHandler handler);

    //!
    //! \brief removeResource Unregisters static resource by URI
    //! \param uri            Resource URI to remove
    //!
    void removeResource(const QString& uri);


    //!
    //! \brief addResourceTemplate Registers parameterized URI template resource
    //! \param uriTemplate         URI template containing {variable} placeholders
    //! \param name                Human-readable template name
    //! \param description         Template description
    //! \param mimeType            Default MIME type of resolved resources
    //! \param handler             Callback invoked when requested URI matches template
    //!
    void addResourceTemplate(const QString& uriTemplate, const QString& name, const QString& description, const QString& mimeType, ResourceTemplateHandler handler);

    //!
    //! \brief removeResourceTemplate Unregisters resource template
    //! \param uriTemplate            URI template string to remove
    //!
    void removeResourceTemplate(const QString& uriTemplate);


    //!
    //! \brief addPrompt   Registers reusable prompt template
    //! \param name        Unique prompt name
    //! \param description Prompt description
    //! \param arguments   List of prompt argument descriptors
    //! \param handler     Callback invoked when client requests this prompt
    //!
    void addPrompt(const QString& name, const QString& description, const QList<SvMcpPromptArgument>& arguments, PromptHandler handler );

    //!
    //! \brief removePrompt Unregisters prompt by name
    //! \param name         Prompt name to remove
    //!
    void removePrompt(const QString& name);

  public slots:
    //!
    //! \brief reply  Sends structured result for pending tool call (thread-safe)
    //! \param callId Tool call identifier passed to ToolHandler
    //! \param result Structured tool result payload
    //!
    //! For transport-based calls the result is sent as a JSON-RPC response.
    //! For in-process calls the result is delivered to the invokeTool() callback.
    //!
    void reply(SvMcpToolCallId callId, const SvMcpToolResult& result);

    //!
    //! \brief reply   Sends plain text result for pending tool call (thread-safe)
    //! \param callId  Tool call identifier passed to ToolHandler
    //! \param text    Text response content
    //! \param isError True if text represents tool execution error
    //!
    void reply(SvMcpToolCallId callId, const QString& text, bool isError = false);

    //!
    //! \brief reply   Sends structured JSON result for pending tool call (thread-safe)
    //! \param callId  Tool call identifier passed to ToolHandler
    //! \param json    JSON object to serialize as text content (and/or structuredContent)
    //! \param isError True if JSON represents tool execution error
    //!
    void reply(SvMcpToolCallId callId, const QJsonObject& json, bool isError = false);

    //!
    //! \brief reply    Sends rendered image result for pending tool call (thread-safe)
    //! \param callId   Tool call identifier passed to ToolHandler
    //! \param image    Image to encode (PNG/JPEG) and send as MCP image content
    //! \param caption  Image caption
    //! \param format   Image encoding format ("PNG" or "JPEG")
    //!
    void reply(SvMcpToolCallId callId, const QImage& image, const QString &caption = QString{}, const char* format = "PNG");

    //!
    //! \brief reply    Sends CSV data (line-by-line) as an embedded MCP resource (thread-safe)
    //! \param callId   Tool call identifier passed to ToolHandler
    //! \param csvLines List of CSV rows (joined with '\n' inside)
    //! \param caption  Optional short text caption accompanying the CSV resource
    //!
    void reply(SvMcpToolCallId callId, const QStringList& csvLines, const QString& caption = QString() );



    //!
    //! \brief reply   Sends structured resource content for pending read request (thread-safe)
    //! \param callId  Resource call identifier passed to ResourceHandler
    //! \param content Resource content payload
    //!
    void reply(SvMcpResourceCallId callId, const SvMcpResourceContent& content);

    //!
    //! \brief reply    Sends text resource content for pending read request (thread-safe)
    //! \param callId   Resource call identifier passed to ResourceHandler
    //! \param text     UTF-8 text content
    //! \param mimeType MIME type of text content
    //!
    void reply(SvMcpResourceCallId callId, const QString& text, const QString& mimeType = QStringLiteral("text/plain"));


    //!
    //! \brief reply  Sends prompt messages for pending prompt request (thread-safe)
    //! \param callId Prompt call identifier passed to PromptHandler
    //! \param result Prompt result payload
    //!
    void reply(SvMcpPromptCallId callId, const SvMcpPromptResult& result);

    //!
    //! \brief replyError Sends JSON-RPC protocol error for pending tool call (thread-safe)
    //! \param callId     Tool call identifier
    //! \param code       JSON-RPC error code
    //! \param message    Error description
    //!
    //! For in-process calls the error message is converted to an error SvMcpToolResult.
    //!
    void replyError(SvMcpToolCallId callId, int code, const QString& message);

    //!
    //! \brief replyError Sends JSON-RPC protocol error for pending resource call (thread-safe)
    //! \param callId     Resource call identifier
    //! \param code       JSON-RPC error code
    //! \param message    Error description
    //!
    void replyError(SvMcpResourceCallId callId, int code, const QString& message);

    //!
    //! \brief replyError Sends JSON-RPC protocol error for pending prompt call (thread-safe)
    //! \param callId     Prompt call identifier
    //! \param code       JSON-RPC error code
    //! \param message    Error description
    //!
    void replyError(SvMcpPromptCallId callId, int code, const QString& message);

    //!
    //! \brief notifyResourceUpdated Notifies subscribed client that resource content changed
    //! \param uri                   Changed resource URI
    //!
    void notifyResourceUpdated(const QString& uri);

    //!
    //! \brief notifyResourceListChanged Notifies client that available resources list changed
    //!
    void notifyResourceListChanged();

    //!
    //! \brief notifyToolListChanged Notifies client that available tools list changed
    //!
    void notifyToolListChanged();

    //!
    //! \brief notifyPromptListChanged Notifies client that available prompts list changed
    //!
    void notifyPromptListChanged();
  signals:
    //!
    //! \brief clientInitialized Emitted after MCP initialization handshake completes
    //! \param clientInfo        Client name and version object from initialize request
    //!
    void clientInitialized(const QJsonObject& clientInfo);

    //!
    //! \brief protocolError Emitted when invalid JSON-RPC or MCP message is encountered
    //! \param details       Error description
    //!
    void protocolError(const QString& details);
  private slots:
    //!
    //! \brief onMessageReceived Handles incoming JSON-RPC message from transport
    //! \param message           Parsed JSON object
    //!
    void onMessageReceived(const QJsonObject& message);

    //!
    //! \brief onClientDisconnected Resets session state when client disconnects
    //!
    void onClientDisconnected();
  private:
    //!
    //! \brief replyLocalToolCall Completes pending in-process tool call if still active
    //! \param callId             Tool call identifier
    //! \param result             Structured tool result payload
    //!
    void replyLocalToolCall(const SvMcpToolCallId& callId, const SvMcpToolResult& result);

    //!
    //! \brief handleRequest Dispatches incoming JSON-RPC request with id
    //! \param id            Request identifier
    //! \param method        JSON-RPC method name
    //! \param params        Request parameters object
    //!
    void handleRequest(const QJsonValue& id, const QString& method, const QJsonObject& params);

    //!
    //! \brief handleNotification Dispatches incoming JSON-RPC notification without id
    //! \param method             Notification method name
    //! \param params             Notification parameters object
    //!
    void handleNotification(const QString& method, const QJsonObject& params);

    //!
    //! \brief handleInitialize Processes MCP initialize handshake request
    //! \param id               Request identifier
    //! \param params           Client capabilities and info
    //!
    void handleInitialize(const QJsonValue& id, const QJsonObject& params);

    //!
    //! \brief handlePing Processes ping keepalive request
    //! \param id         Request identifier
    //!
    void handlePing(const QJsonValue& id);

    //!
    //! \brief handleToolsList Processes tools/list request
    //! \param id              Request identifier
    //!
    void handleToolsList(const QJsonValue& id);

    //!
    //! \brief handleToolsCall Processes tools/call request
    //! \param id              Request identifier
    //! \param params          Tool name and arguments
    //!
    //! Returns a tool result with isError=true when the requested tool is unavailable
    //! in the current application state.
    //!
    void handleToolsCall(const QJsonValue& id, const QJsonObject& params);

    //!
    //! \brief handleResourcesList Processes resources/list request
    //! \param id                  Request identifier
    //!
    void handleResourcesList(const QJsonValue& id);

    //!
    //! \brief handleResourcesTemplatesList Processes resources/templates/list request
    //! \param id                           Request identifier
    //!
    void handleResourcesTemplatesList(const QJsonValue& id);

    //!
    //! \brief handleResourcesRead Processes resources/read request
    //! \param id                  Request identifier
    //! \param params              Target resource URI
    //!
    void handleResourcesRead(const QJsonValue& id, const QJsonObject& params);

    //!
    //! \brief handleResourcesSubscribe Processes resources/subscribe request
    //! \param id                       Request identifier
    //! \param params                   Target resource URI
    //!
    void handleResourcesSubscribe(const QJsonValue& id, const QJsonObject& params);

    //!
    //! \brief handleResourcesUnsubscribe Processes resources/unsubscribe request
    //! \param id                         Request identifier
    //! \param params                     Target resource URI
    //!
    void handleResourcesUnsubscribe(const QJsonValue& id, const QJsonObject& params);

    //!
    //! \brief handlePromptsList Processes prompts/list request
    //! \param id                Request identifier
    //!
    void handlePromptsList(const QJsonValue& id);

    //!
    //! \brief handlePromptsGet Processes prompts/get request
    //! \param id               Request identifier
    //! \param params           Prompt name and arguments
    //!
    void handlePromptsGet(const QJsonValue& id, const QJsonObject& params);

    //!
    //! \brief sendResult Sends JSON-RPC success response via transport
    //! \param id         Request identifier
    //! \param result     Result JSON object
    //!
    void sendResult(const QJsonValue& id, const QJsonObject& result);

    //!
    //! \brief sendError Sends JSON-RPC error response via transport
    //! \param id        Request identifier
    //! \param code      JSON-RPC error code
    //! \param message   Error description
    //! \param data      Optional additional error data
    //!
    void sendError(const QJsonValue& id, int code, const QString& message, const QJsonValue& data = QJsonValue());

    //!
    //! \brief sendNotification Sends JSON-RPC notification via transport
    //! \param method           Notification method name
    //! \param params           Optional parameters object
    //!
    void sendNotification(const QString& method, const QJsonObject& params = QJsonObject());

    //!
    //! \brief compileUriTemplate Converts RFC 6570 simple template into regular expression
    //! \param uriTemplate        Template string with {var} placeholders
    //! \param variableNames      Output list of extracted variable names
    //! \return                   Compiled QRegularExpression
    //!
    static QRegularExpression compileUriTemplate(const QString& uriTemplate, QList<QString>& variableNames);
  };

#endif // SVMCPSERVER_H
