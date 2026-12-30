/*
Project "Electronic schematic and pcb CAD"
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev S.

Web
  www.SalixEDA.org

Description
  SdWAiChat Overlay subsystem for display ai-chat.

  This class provides a classic chat interface comprising a text log viewer and a message
  entry field with a send button. It is a view of the SdAiAgent conversation model and
  renders each model entry as an HTML card through SdAiEntry::asHtmlCard().

  UX and UI Strategy
  - The chat log remains on screen purely for user reference, enabling them to compare results
    and copy previously generated data.
  - Visual separation of user queries and assistant responses is implemented with lightweight,
    table-based HTML formatting directly within the QTextBrowser component.
  - The last conversation card is replaced in place on incremental updates instead of redrawing
    the whole document.

History
  30.12.2026 v1 Initial version
  30.12.2026 v2 Switch chat UI to SdAiAgent card rendering
*/
#ifndef SDWAICHAT_H
#define SDWAICHAT_H

#include <QWidget>

class QTextBrowser;
class QTextEdit;
class QPushButton;
class QTimer;
class QVariantAnimation;
class QSystemTrayIcon;
enum class SdAiAgentStatus;

//!
//! \brief The SdWAiChat class Overlay subsystem for display ai-chat
//!
//! This class implements a Singleton pattern to ensure only one instance of the
//! chat window exists within the application. It is designed to act as an overlay,
//! staying on top of other windows (including modal dialogs).
//!
//! Window Lifecycle Management
//! To preserve user state and prevent costly re-initialization, this window intercepts
//! the close event. Clicking the close button hides the window from view instead of
//! destroying it.
//!
class SdWAiChat : public QWidget
  {
    Q_OBJECT

    QTextBrowser     *mChatLog;             //!< Widget to display the conversation history.
    QTextEdit        *mInputFields;         //!< Multi-line text input field for typing queries.
    QPushButton      *mSendButton;          //!< Button triggered to submit the query.
    QSystemTrayIcon  *mTrayIcon;             //!< System tray icon used to restore the minimized window.
    quint64           mLastRenderedEntryId; //!< Identifier of the last entry rendered in the chat log.

    //!
    //! \brief SdWAiChat Constructs the chat window.
    //! \param parent    Pointer to the parent widget.
    //!
    explicit SdWAiChat(QWidget *parent = nullptr);
  public:

    //!
    //! \brief instance Returns the single global instance of the chat window.
    //! \return         Pointer to the unique SdWAiChat instance.
    //!
    static SdWAiChat* instance();

    //! \brief Deleted copy constructor to enforce Singleton pattern.
    SdWAiChat(const SdWAiChat&) = delete;

    //! \brief Deleted assignment operator to enforce Singleton pattern.
    SdWAiChat& operator=(const SdWAiChat&) = delete;

  protected:
    //!
    //! \brief closeEvent Intercepts the close event to hide the window instead of destroying it.
    //! \param event      Pointer to the close event object.
    //!
    virtual void closeEvent(QCloseEvent *event) override;


    /// @brief Dynamically positions the window in the bottom-left of the main application window.
    /// @param event Pointer to the show event object.
    virtual void showEvent(QShowEvent *event) override;

    /// @brief Hides the window to the system tray when it is minimized.
    /// @param event Pointer to the change event object.
    virtual void changeEvent(QEvent *event) override;

  private slots:
    //!
    //! \brief onSendButtonClicked Handles the action when the send button is clicked.
    //!
    void onSendButtonClicked();


    //!
    //! \brief onAgentHistoryUpdate Redraws the whole conversation from the agent entries
    //!
    void onAgentHistoryUpdate();

    //!
    //! \brief onAgentLastEntryChanged Updates or appends the last conversation card
    //! \param entryId               Identifier of the changed entry
    //!
    void onAgentLastEntryChanged(quint64 entryId);

    //!
    //! \brief onAgentStatusChanged Updates chat controls according to agent status
    //! \param status               Current agent interaction status
    //!
    void onAgentStatusChanged(SdAiAgentStatus status);

  private:
    //!
    //! \brief setupUi Initializes and lays out all UI components programmatically.
    //!
    void setupUi();

    //!
    //! \brief appendCard Appends an HTML card to the chat log
    //! \param html       HTML card fragment
    //!
    void appendCard(const QString &html);

    //!
    //! \brief replaceLastCard Replaces the last HTML card in the chat log
    //! \param html            HTML card fragment
    //!
    void replaceLastCard(const QString &html);

    /// @brief Resets the window state back to fully opaque and stops any fade timers.
    void abortFadingAndRestore();

  };


#endif // SDWAICHAT_H
