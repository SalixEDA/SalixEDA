/*
Project "Electronic schematic and pcb CAD"
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev S.

Web
  www.SalixEDA.org

Description
  Conversation entry model for the built-in AI agent and chat UI.
  Defines an entry kind, an entry/tool-call state and a single timeline entry
  that is used both for rendering chat cards and for building LLM requests.

History
  30.12.2026 v1 Initial version
  30.12.2026 v2 Convert to class with encapsulated members
*/
#ifndef SDAIENTRY_H
#define SDAIENTRY_H

// Provides SdAiToolCall and its SdAiToolCallMap alias used by the entry
#include "SdAiToolCall.h"

#include <QJsonArray>
#include <QString>
#include <QList>


//!
//! \brief Single conversation entry representing one logical LLM turn or UI message
//!
class SdAiEntry
  {
    friend class SdAiAgent;

  public:
    //!
    //! \brief Kind of conversation entry
    //!
    enum SdAiEntryKind {
      User,       //!< User request displayed as a user card and sent as a user message
      Assistant,  //!< Assistant response with optional reasoning, text and tool calls
      Error,      //!< Visible error or status entry not sent to LLM by default
      System      //!< Service entry, usually hidden and/or not sent to LLM
      };

    //!
    //! \brief asHtmlCard Renders the entry as an HTML card for QTextBrowser
    //! \return                   HTML table fragment or empty string if hidden
    //!
    QString asHtmlCard() const;

    //!
    //! \brief buildRequest Appends this entry messages to the LLM request array
    //! \param messages    Target array of OpenAI-compatible chat messages
    //!
    void buildRequest(QJsonArray &messages) const;

    //!
    //! \brief handleLink Handles a card interaction link belonging to this entry
    //! \param link       Link URL string clicked in the chat document
    //! \return           True if the link was recognized and entry state changed
    //!
    bool handleLink(const QString &link);

    //!
    //! \brief id Returns the unique entry identifier
    //! \return    Entry identifier
    //!
    quint64 id() const;

    static QString togglePrefix();

    static QString acceptagePrefix();

  private:
    quint64          mId = 0;                   //!< Unique monotonic entry identifier used by UI actions
    SdAiEntryKind    mKind = Assistant;         //!< Entry kind defining LLM role and card rendering
    SdAiState        mState = SdAiState::Idle;  //!< Current lifecycle state of the entry
    QString          mText;                     //!< User request text or assistant response content
    QString          mReasoning;                //!< Assistant reasoning/thinking text shown in UI
    mutable bool     mReasoningExpanded = true; //!< True if reasoning block is expanded in chat UI
    bool             mVisible = true;           //!< True if entry is rendered in chat UI
    bool             mSendToLlm = true;         //!< True if entry participates in LLM request messages
    SdAiToolCallMap  mToolCalls;                //!< Tool calls issued by this assistant entry keyed by tool call id

    //!
    //! \brief asHtmlCardUser Renders a user request card
    //! \return               HTML table fragment
    //!
    QString asHtmlCardUser() const;

    //!
    //! \brief asHtmlCardAssistant Renders an assistant response card
    //! \return                    HTML table fragment
    //!
    QString asHtmlCardAssistant() const;

    //!
    //! \brief asHtmlCardError Renders an error card
    //! \return                HTML table fragment
    //!
    QString asHtmlCardError() const;

    //!
    //! \brief asHtmlCardSystem Renders a system entry card
    //! \return                 HTML table fragment
    //!
    QString asHtmlCardSystem() const;

    //!
    //! \brief assistantCardContentHtml Renders reasoning, text and tool calls of an assistant entry
    //! \return                        HTML fragment used inside assistant/system cards
    //!
    QString assistantCardContentHtml() const;

    //!
    //! \brief buildRequestUser Appends a user message to the LLM request array
    //! \param messages         Target array of chat messages
    //!
    void buildRequestUser(QJsonArray &messages) const;

    //!
    //! \brief buildRequestAssistant Appends assistant and tool messages to the LLM request array
    //! \param messages              Target array of chat messages
    //!
    void buildRequestAssistant(QJsonArray &messages) const;

    //!
    //! \brief buildRequestError Appends an error entry message if needed to the LLM request array
    //! \param messages         Target array of chat messages
    //!
    void buildRequestError(QJsonArray &messages) const;

    //!
    //! \brief buildRequestSystem Appends a system message to the LLM request array
    //! \param messages           Target array of chat messages
    //!
    void buildRequestSystem(QJsonArray &messages) const;
  };


using SdAiEntryList = QList<SdAiEntry>;

#endif // SDAIENTRY_H
