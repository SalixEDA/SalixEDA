/*
Project "Electronic schematic and pcb CAD"
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev S.

Web
  www.SalixEDA.org

Description
  Tool call model for the built-in AI agent and chat UI.
  Stores one tool invocation requested by the assistant together with its
  arguments, execution state and full result returned to the LLM.

History
  30.12.2026 v1 Initial version
  30.12.2026 v2 Convert to class with encapsulated members
  30.12.2026 v3 Add public tool call interface and map alias
*/
#ifndef SDAITOOLCALL_H
#define SDAITOOLCALL_H

#include <QJsonObject>
#include <QMap>
#include <QString>


//!
//! \brief Lifecycle state of a conversation entry or tool call
//!
enum class SdAiState
  {
    Idle,                 //!< Created but not started
    Running,              //!< Execution or text generation is in progress
    AwaitingConfirmation, //!< Waiting for user permission to execute a tool
    Done,                 //!< Completed successfully
    Error,                //!< Completed with an error
    Cancelled             //!< Cancelled by the user or interrupted by a new run
  };


//!
//! \brief Single tool call requested by the assistant
//!
class SdAiToolCall
  {
    int          mIndex = -1;              //!< Stream index of tool call in LLM delta
    QString      mId;                      //!< Tool call identifier matching tool_call_id
    QString      mName;                    //!< Registered tool name
    QString      mArgumentsText;           //!< Accumulated raw JSON arguments text from streamed chunks
    QJsonObject  mArguments;               //!< Tool arguments parsed from model response
    QString      mResult;                  //!< Full tool result sent back to the LLM
    bool         mIsError = false;         //!< True if tool execution ended with an error
    SdAiState    mState = SdAiState::Idle; //!< Current tool execution state
    mutable bool mExpanded = false;        //!< True if tool call card is expanded in chat UI
  public:

    //!
    //! \brief index Returns streaming delta index of tool call
    //! \return      Stream index or -1 if not specified
    //!
    int index() const { return mIndex; }

    //!
    //! \brief id Returns tool call identifier
    //! \return   Tool call identifier
    //!
    const QString& id() const { return mId; }

    //!
    //! \brief name Returns registered tool name
    //! \return     Tool name
    //!
    const QString& name() const { return mName; }

    //!
    //! \brief arguments Returns parsed tool arguments
    //! \return          Tool arguments JSON object
    //!
    const QJsonObject& arguments() const { return mArguments; }

    //!
    //! \brief result Returns full tool result text
    //! \return       Tool result text
    //!
    const QString& result() const { return mResult; }

    //!
    //! \brief isError Returns true if tool execution ended with an error
    //! \return        Error flag
    //!
    bool isError() const { return mIsError; }

    //!
    //! \brief state Returns current tool call lifecycle state
    //! \return      Current state
    //!
    SdAiState state() const { return mState; }

    //!
    //! \brief isExpanded Returns true if tool call details are expanded in chat UI
    //! \return           Expansion flag
    //!
    bool isExpanded() const { return mExpanded; }

    //!
    //! \brief parseRequest Parses one tool call delta object from LLM stream
    //! \param request      JSON object with id and/or function name/arguments
    //! \return             True if tool call data changed
    //!
    bool parseRequest(const QJsonObject &request);

    //!
    //! \brief completeRequest Parses accumulated raw arguments JSON into arguments()
    //! \return                True if arguments were parsed successfully
    //!
    bool completeRequest();

    //!
    //! \brief setResult Sets tool execution result and error flag
    //! \param result  Full tool result text for the LLM
    //! \param isError True if tool execution ended with an error
    //!
    void setResult(const QString &result, bool isError = false);

    //!
    //! \brief setState Changes tool call lifecycle state
    //! \param state  New tool call state
    //!
    void setState(SdAiState state);

    //!
    //! \brief toggleExpanded Toggles tool call details expansion in chat UI
    //!
    void toggleExpanded();

    //!
    //! \brief setExpanded Sets tool call details expansion state in chat UI
    //! \param expanded New expansion state
    //!
    void setExpanded(bool expanded);
  };


using SdAiToolCallMap = QMap<QString, SdAiToolCall>;

#endif // SDAITOOLCALL_H
