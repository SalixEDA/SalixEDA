#include "SdWAiChat.h"
#include "ai/SdAiAgent.h"
#include "ai/SdAiEntry.h"

#include <QTextBrowser>
#include <QTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QCloseEvent>
#include <QTextDocument>
#include <QTextCursor>
#include <QTextFrame>
#include <QScrollBar>
#include <QVariantAnimation>
#include <QTimer>
#include <QApplication>
#include <QMainWindow>
#include <QMutex>
#include <QMutexLocker>
#include <QSystemTrayIcon>
#include <QIcon>
#include <QEvent>


SdWAiChat::SdWAiChat(QWidget *parent)
  : QWidget(parent, Qt::Window | Qt::WindowStaysOnTopHint | Qt::CustomizeWindowHint | Qt::WindowTitleHint | Qt::WindowCloseButtonHint | Qt::WindowMinimizeButtonHint)
//  : QWidget(parent, Qt::Window | Qt::WindowStaysOnTopHint) // Set as top-level window staying above modal dialogs
  , mChatLog(nullptr)
  , mInputFields(nullptr)
  , mSendButton(nullptr)
  , mTrayIcon(nullptr)
  , mLastRenderedEntryId(0)
  {
  setupUi();

  // Replace the window/taskbar icon with the AI chat icon
  setWindowIcon( QIcon(QStringLiteral(":/pic/aiChat.png")) );

  // Create system tray icon to restore the window after minimizing or closing
  if( QSystemTrayIcon::isSystemTrayAvailable() ) {
    mTrayIcon = new QSystemTrayIcon( windowIcon(), this );
    mTrayIcon->setToolTip( windowTitle() );
    connect( mTrayIcon, &QSystemTrayIcon::activated, this,
             [this](QSystemTrayIcon::ActivationReason reason) {
               if( reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick ) {
                 showNormal();
                 raise();
                 activateWindow();
                 }
               } );
    mTrayIcon->show();
    }

  SdAiAgent *agent = SdAiAgent::instance();
  connect( agent, &SdAiAgent::historyUpdate, this, &SdWAiChat::onAgentHistoryUpdate );
  connect( agent, &SdAiAgent::lastEntryChanged, this, &SdWAiChat::onAgentLastEntryChanged );
  connect( agent, &SdAiAgent::statusChanged, this, &SdWAiChat::onAgentStatusChanged );
  connect( mChatLog, &QTextBrowser::anchorClicked, agent, &SdAiAgent::handleLink );

  onAgentHistoryUpdate();
  onAgentStatusChanged( agent->status() );
  }


static QMutex sdWAiChatMutex;
SdWAiChat* SdWAiChat::instance()
  {
  QMutexLocker locker(&sdWAiChatMutex);
  static SdWAiChat *sInstance = nullptr;
  if (!sInstance)
    {
    sInstance = new SdWAiChat();
    }
  return sInstance;
  }



void SdWAiChat::closeEvent(QCloseEvent *event)
  {
  // Intercept the close action, ignore the destruction, and simply hide the UI
  event->ignore();
  if( mTrayIcon != nullptr )
    mTrayIcon->show();
  this->hide();
  }





void SdWAiChat::showEvent(QShowEvent *event)
  {
  if( isMinimized() )
    setWindowState( windowState() & ~Qt::WindowMinimized );

  QWidget::showEvent(event);

  // Find the active main window of the application to position against it
  QWidget *mainWindow = nullptr;
  for( QWidget *widget : QApplication::topLevelWidgets() ) {
    if( qobject_cast<QMainWindow*>(widget) && widget->isVisible() ) {
      mainWindow = widget;
      break;
      }
    }

  // Fallback to active window if no QMainWindow was explicitly discovered
  if( !mainWindow )
    mainWindow = QApplication::activeWindow();

  if( mainWindow ) {
    // Calculate coordinates: bottom-left of main window, lifted up by 32 pixels
    QPoint mainBotLeft = mainWindow->geometry().bottomLeft();
    int targetX = mainBotLeft.x();
    int targetY = mainBotLeft.y() - height() - 32;

    move(targetX, targetY);
    }
  }





void SdWAiChat::changeEvent(QEvent *event)
  {
  if( event->type() == QEvent::WindowStateChange && isMinimized() ) {
    // Hide after the minimize operation completes so the window folds into the tray
    QTimer::singleShot( 0, this, [this]() {
      if( isMinimized() ) {
        if( mTrayIcon != nullptr )
          mTrayIcon->show();
        hide();
        }
      } );
    }
  QWidget::changeEvent(event);
  }





void SdWAiChat::setupUi()
  {
  // Configure the window properties
  this->setWindowTitle( tr("AI Assistant") );
  this->resize(450, 600); // More vertical aspect ratio suitable for chat overlays

  // Create the main vertical layout directly for this widget
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(10, 10, 10, 10);
  mainLayout->setSpacing(10);

  // Initialize the chat log area
  mChatLog = new QTextBrowser(this);

  // Crucial settings for link interaction:
  mChatLog->setOpenExternalLinks(false); // Stop Qt from opening links in a desktop browser
  mChatLog->setOpenLinks(false);         // Prevent internal navigation jumps

  mainLayout->addWidget(mChatLog, 1);

  // Create a horizontal layout for the input bar at the bottom
  QHBoxLayout *inputLayout = new QHBoxLayout();
  inputLayout->setSpacing(8);

  // Initialize the multi-line input field
  mInputFields = new QTextEdit(this);
  mInputFields->setPlaceholderText("Ask me anything...");
  mInputFields->setMaximumHeight(80);
  inputLayout->addWidget(mInputFields, 1);

  // Initialize the submission button
  mSendButton = new QPushButton("Send", this);
  mSendButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
  inputLayout->addWidget(mSendButton);

  // Integrate the input bar into the main layout
  mainLayout->addLayout(inputLayout);

  // Establish signal-slot connections
  connect(mSendButton, &QPushButton::clicked, this, &SdWAiChat::onSendButtonClicked);
  }





void SdWAiChat::onSendButtonClicked()
  {
  const QString queryText = mInputFields->toPlainText().trimmed();
  if( queryText.isEmpty() )
    return;

  mInputFields->clear();
  SdAiAgent::instance()->ask( queryText );
  }





void SdWAiChat::onAgentHistoryUpdate()
  {
  const int verticalScroll = mChatLog->verticalScrollBar()->value();
  const int horizontalScroll = mChatLog->horizontalScrollBar()->value();

  QString fullHtml;
  mLastRenderedEntryId = 0;

  const SdAiEntryList &entries = SdAiAgent::instance()->entries();
  for( const SdAiEntry &entry : entries ) {
    const QString html = entry.asHtmlCard();
    if( html.isEmpty() )
      continue;
    fullHtml += html;
    mLastRenderedEntryId = entry.id();
    }

  mChatLog->setHtml( fullHtml );
  mChatLog->verticalScrollBar()->setValue( verticalScroll );
  mChatLog->horizontalScrollBar()->setValue( horizontalScroll );

  // Restore scroll position again after the document layout is updated
  QTimer::singleShot( 0, this, [this, verticalScroll, horizontalScroll]() {
    mChatLog->verticalScrollBar()->setValue( verticalScroll );
    mChatLog->horizontalScrollBar()->setValue( horizontalScroll );
    } );
  }





void SdWAiChat::onAgentLastEntryChanged(quint64 entryId)
  {
  const SdAiEntryList &entries = SdAiAgent::instance()->entries();
  const SdAiEntry *entry = nullptr;
  for( const SdAiEntry &item : entries ) {
    if( item.id() == entryId ) {
      entry = &item;
      break;
      }
    }
  if( entry == nullptr )
    return;

  const QString html = entry->asHtmlCard();
  if( html.isEmpty() ) {
    if( entryId == mLastRenderedEntryId )
      onAgentHistoryUpdate();
    return;
    }

  const bool isLastEntry = !entries.isEmpty() && entries.last().id() == entryId;
  if( entryId == mLastRenderedEntryId ) {
    // Incremental update of the active card: replace its table frame in place
    replaceLastCard( html );
    }
  else if( isLastEntry ) {
    appendCard( html );
    mLastRenderedEntryId = entryId;
    }
  else {
    // Non-last card changed (for example, a toggle in older history)
    onAgentHistoryUpdate();
    }
  }





void SdWAiChat::onAgentStatusChanged(SdAiAgentStatus status)
  {
  mSendButton->setEnabled( status == SdAiAgentStatus::Ready );
  }





void SdWAiChat::appendCard(const QString &html)
  {
  if( html.isEmpty() )
    return;
  mChatLog->append( html );
  }





void SdWAiChat::replaceLastCard(const QString &html)
  {
  auto childList = mChatLog->document()->rootFrame()->childFrames();
  if( childList.count() >= 2 ) {
    QTextFrame *lastFrame = childList.last();
    // 1. Get start and end positions of the last table card frame
    const int startPos = childList.at( childList.count() - 2 )->lastPosition() + 1;
    const int endPos = lastFrame->lastPosition() + 1;

    // 2. Create a cursor bound to the chat log document
    QTextCursor cursor( mChatLog->document() );

    // 3. Move cursor to the start position of the frame
    cursor.setPosition( startPos );

    // 4. Select the fragment up to the end of the frame
    cursor.setPosition( endPos, QTextCursor::KeepAnchor );

    // 5. Remove the selected frame together with its HTML structure
    cursor.removeSelectedText();
    }
  else if( childList.count() == 1 ) {
    // Only one card exists, so replacing it is equivalent to a clean redraw
    mChatLog->clear();
    }

  appendCard( html );
  }








