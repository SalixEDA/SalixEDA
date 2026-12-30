/*
Project "Electronic schematic and pcb CAD"
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev S.

Web
  www.SalixEDA.org

Description
  Built-in AI agent owning the conversation entry model.
  Handles user requests, LLM responses, tool calls, link actions and notifies
  the chat UI about model and status changes.

History
  30.12.2026 v1 Initial version
  30.12.2026 v2 Implement LLM network exchange directly in agent
*/
#ifndef SDAIAGENT_H
#define SDAIAGENT_H

#include "SdAiEntry.h"

#include <QJsonObject>
#include <QMap>
#include <QNetworkRequest>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;
class SvMcpServer;

//!
//! \brief Current interaction state of the AI agent
//!
enum class SdAiAgentStatus
  {
    Ready,               //!< Agent is idle and accepts a new user request
    Working,             //!< Agent is waiting for LLM or executing tools
    AwaitingConfirmation //!< Agent waits for user confirmation of a tool call
  };



//!
//! \brief Singleton AI agent owning conversation history and request lifecycle
//!
class SdAiAgent : public QObject
  {
    Q_OBJECT

    QNetworkAccessManager *mManager = nullptr;          //!< Network access manager for LLM requests
    QNetworkReply         *mReply = nullptr;            //!< Active streaming LLM reply
    QString                mBuffer;                     //!< Buffer used to accumulate split SSE data packets
    QNetworkRequest        mRequest;                    //!< Current LLM request with URL and headers
    QString                mModel;                      //!< Model name used for the current request
    quint64                mRunId = 0;                  //!< Monotonic run identifier used to reject stale responses
    QString                mFinishReason;               //!< Finish reason reported by the LLM stream
    QString                mErrorMessage;               //!< API-level error message collected from stream
    int                    mLoopCount = 0;              //!< Number of LLM/tool iterations in the current request cycle

    SdAiEntryList          mEntries;                    //!< Conversation entries in display order
    SdAiAgentStatus        mStatus = SdAiAgentStatus::Ready; //!< Current agent interaction status
    quint64                mNextEntryId = 1;            //!< Monotonic identifier for new entries
    quint64                mActiveAssistantId = 0;      //!< Identifier of the assistant entry receiving the current response
    SvMcpServer           *mMcpServer = nullptr;        //!< Access to tool list and system message

    //!
    //! \brief SdAiAgent Constructs singleton agent and initializes network manager
    //!
    explicit SdAiAgent(QObject *parent = nullptr);

    //!
    //! \brief findEntry Finds entry by its identifier
    //! \param id        Entry identifier
    //! \return          Pointer to entry or nullptr if not found
    //!
    SdAiEntry* findEntry(quint64 id);

    //!
    //! \brief setStatus Updates agent status and emits statusChanged when changed
    //! \param status    New agent status
    //!
    void setStatus(SdAiAgentStatus status);

    //!
    //! \brief buildRequest Builds JSON request body from conversation entries
    //! \return            JSON object for OpenAI-compatible chat completions endpoint
    //!
    QJsonObject buildRequest() const;

    //!
    //! \brief startRequest Builds HTTP request and starts streaming LLM response
    //!
    void startRequest();

    //!
    //! \brief onReplyReadyRead Processes raw network data as SSE stream
    //! \param reply     Active network reply
    //! \param runId     Run identifier captured when reply was started
    //!
    void onReplyReadyRead(QNetworkReply *reply, quint64 runId);

    //!
    //! \brief onReplyFinished Finalizes current LLM response stream
    //! \param reply         Active network reply
    //! \param runId         Run identifier captured when reply was started
    //!
    void onReplyFinished(QNetworkReply *reply, quint64 runId);

    //!
    //! \brief parseSseBuffer Parses complete SSE lines from internal buffer
    //!
    void parseSseBuffer();

    //!
    //! \brief processSseLine Processes one complete SSE line
    //! \param line           Trimmed SSE line
    //!
    void processSseLine(const QString &line);

    //!
    //! \brief processResponseChunk Handles one parsed JSON chunk from LLM stream
    //! \param root              Parsed JSON object
    //!
    void processResponseChunk(const QJsonObject &root);

    //!
    //! \brief completeToolCalls Parses accumulated tool call arguments into JSON objects
    //! \param entry             Assistant entry containing tool calls
    //!
    void completeToolCalls(SdAiEntry *entry);

    //!
    //! \brief finishResponse Completes active assistant entry after stream end
    //! \param isError          True if response failed due to network or API error
    //!
    void finishResponse(bool isError);

    //!
    //! \brief failActiveEntry Converts active assistant entry into an error card
    //! \param errorText        Human-readable error description
    //!
    void failActiveEntry(const QString &errorText);

    //!
    //! \brief executeToolCalls Invokes all idle tool calls of an assistant entry
    //! \param entry               Assistant entry containing tool calls
    //!
    void executeToolCalls( SdAiEntry *entry );

    //!
    //! \brief onToolCallFinished Stores one completed tool result and checks completion
    //! \param entryId             Assistant entry identifier
    //! \param toolKey             Tool call identifier in the entry map
    //! \param runId               Run identifier used to reject stale callbacks
    //! \param resultText          Tool result converted to text for the LLM
    //! \param isError             True if tool execution ended with an error
    //!
    void onToolCallFinished(quint64 entryId, const QString &toolKey, quint64 runId,
                            const QString &resultText, bool isError);

    //!
    //! \brief onToolCallsFinished Starts the next LLM iteration after all tools completed
    //! \param entryId              Assistant entry whose tools have completed
    //! \param runId                Run identifier used to reject stale callbacks
    //!
    void onToolCallsFinished(quint64 entryId, quint64 runId);

    //!
    //! \brief abortReply Aborts and deletes active reply, invalidating its callbacks
    //!
    void abortReply();

  public:

    //!
    //! \brief instance Returns the single global instance of the agent
    //! \return         Pointer to the unique SdAiAgent instance
    //!
    static SdAiAgent    *instance();

    //!
    //! \brief entries Returns the read-only conversation entry list
    //! \return        Const reference to the entry list
    //!
    const SdAiEntryList& entries() const;

    //!
    //! \brief status Returns current agent status
    //! \return       Current status value
    //!
    SdAiAgentStatus      status() const;

    //!
    //! \brief setMcpServer Set mcp server with tool list and system message
    //! \param server       New server
    //!
    void                 setMcpServer( SvMcpServer *server );

  signals:
    //!
    //! \brief historyUpdate Emitted when the whole conversation history must be redrawn
    //!
    void historyUpdate();

    //!
    //! \brief lastEntryChanged Emitted when the last entry was added or changed
    //! \param id               Identifier of the last entry
    //!
    void lastEntryChanged(quint64 id);

    //!
    //! \brief statusChanged Emitted when agent interaction status changes
    //! \param status        New agent status
    //!
    void statusChanged(SdAiAgentStatus status);

  public slots:
    //!
    //! \brief ask Submits a new user request to the agent
    //! \param query User request text
    //!
    void ask(const QString &query);

    //!
    //! \brief cancel Cancels the current request or tool execution
    //!
    void cancel();

    //!
    //! \brief handleLink Handles link click from the chat document
    //! \param url         Clicked link URL
    //!
    void handleLink(const QUrl &url);

    //!
    //! \brief historyReset Clears the current dialog and starts a new one
    //!
    void historyReset();
  };

#endif // SDAIAGENT_H
