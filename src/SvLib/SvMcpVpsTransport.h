/*
Project "SvLib common library."
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev

Internet
  www.SalixEDA.org

Description
  MCP transport that connects to a public VPS relay and lets an external agent
  reach the local MCP server through that relay. The connection is identified
  by a persistent instance key, supports automatic reconnection and uses
  newline-delimited JSON-RPC messages with an idle keepalive heartbeat.

History
  29.12.2026 v1 Initial version
*/
#ifndef SVMCPVPSTRANSPORT_H
#define SVMCPVPSTRANSPORT_H

#include "SvMcpTransport.h"

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QString>
#include <QTcpSocket>
#include <QTimer>

//!
//! \brief MCP transport that reaches the agent through a public VPS relay
//!
//! Immediately after connecting to the VPS, the client sends its instance key
//! as a separate line. The key must be non-empty and must not start with '{'.
//! The VPS replies with the service object {"vps":"ok"}, which is ignored.
//! After that, each non-empty line carries a compact JSON object and '\n'.
//! An empty line is a keepalive.
//!
class SvMcpVpsTransport : public SvMcpTransport
  {
    Q_OBJECT

  public:
    //!
    //! \brief Tunnel state codes reported by vpsStatusChanged
    //!
    enum Status
      {
        StatusDisconnected = 0, //!< No connection to the VPS
        StatusConnecting   = 1, //!< Connection attempt is in progress
        StatusConnected    = 2  //!< Tunnel is up
      };

    //!
    //! \brief SvMcpVpsTransport Constructs transport object
    //! \param key    Unique instance key, non-empty and not starting with '{'
    //! \param ip     VPS address
    //! \param port   VPS port
    //! \param parent Parent QObject
    //!
    explicit SvMcpVpsTransport(const QString& key, const QString& ip, int port, QObject* parent = nullptr)
      : SvMcpTransport(parent), mKey(key), mIp(ip), mPort(port)
      {
      mKeepAliveTimer.setInterval(10000);
      connect(&mKeepAliveTimer, &QTimer::timeout, this, &SvMcpVpsTransport::sendKeepAlive);

      mReconnectTimer.setSingleShot(true);
      mReconnectTimer.setInterval(5000);
      connect(&mReconnectTimer, &QTimer::timeout, this, &SvMcpVpsTransport::connectToVps);

      connect(&mSocket, &QTcpSocket::connected,    this, &SvMcpVpsTransport::onConnected);
      connect(&mSocket, &QTcpSocket::disconnected, this, &SvMcpVpsTransport::onDisconnected);
      connect(&mSocket, &QTcpSocket::readyRead,    this, &SvMcpVpsTransport::onReadyRead);
      connect(&mSocket, &QAbstractSocket::errorOccurred, this, &SvMcpVpsTransport::onSocketError);
      }

    //!
    //! \brief ~SvMcpVpsTransport Stops the tunnel and destroys transport object
    //!
    ~SvMcpVpsTransport() override
      {
      SvMcpVpsTransport::stop();
      }

    //!
    //! \brief start Starts connecting to the VPS
    //! \return      false only when the key or the port is invalid
    //!
    bool start() override
      {
      if( mKey.isEmpty() || mKey.startsWith(QLatin1Char('{')) ||
          mKey.contains(QLatin1Char('\n')) || mKey.contains(QLatin1Char('\r')) ) {
        emit errorOccurred(tr("Некорректный ключ"));
        return false;
        }
      if( mPort <= 0 || mPort > 65535 ) {
        emit errorOccurred(tr("Некорректный порт VPS: %1").arg(mPort));
        return false;
        }

      mActive = true;
      connectToVps();
      return true;
      }

    //!
    //! \brief stop Closes the connection and cancels reconnects
    //!
    void stop() override
      {
      mActive = false;
      mReconnectTimer.stop();
      mKeepAliveTimer.stop();
      mSocket.abort();
      setStatus(StatusDisconnected);
      }

    //!
    //! \brief status Returns current tunnel state code
    //!
    int status() const
      {
      return mStatus;
      }

  public slots:
    //!
    //! \brief sendMessage Sends JSON-RPC message to the VPS
    //! \param message     JSON object representing JSON-RPC message
    //!
    void sendMessage(const QJsonObject& message) override
      {
      if( mSocket.state() != QAbstractSocket::ConnectedState ) {
        emit errorOccurred(tr("Нет соединения с VPS"));
        return;
        }

      mSocket.write( QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n' );
      mKeepAliveTimer.start();
      }

  signals:
    //!
    //! \brief vpsStatusChanged Emitted when the tunnel state changes
    //! \param status New state code
    //!
    void vpsStatusChanged(int status);

  private:
    //!
    //! \brief connectToVps Opens a TCP connection to the VPS relay
    //!
    void connectToVps()
      {
      if( !mActive )
        return;

      if( mSocket.state() != QAbstractSocket::UnconnectedState )
        mSocket.abort();

      setStatus(StatusConnecting);
      mSocket.connectToHost(mIp, static_cast<quint16>(mPort));
      qDebug() << "Try connect " << mIp << " port" << mPort;
      }

    //!
    //! \brief onConnected Sends the instance key and starts keepalive after connection
    //!
    void onConnected()
      {
      qDebug() << "Connected signal";
      mSocket.write( mKey.toUtf8() + '\n' );
      setStatus(StatusConnected);
      mKeepAliveTimer.start();
      }

    //!
    //! \brief onDisconnected Handles lost connection and schedules reconnect
    //!
    void onDisconnected()
      {
      qDebug() << "Disconnected signal";
      mKeepAliveTimer.stop();
      setStatus(StatusDisconnected);
      scheduleReconnect();
      }

    //!
    //! \brief onSocketError Reports socket error and schedules reconnect if disconnected
    //!
    void onSocketError(QAbstractSocket::SocketError)
      {
      qDebug() << "Socket error";
      emit errorOccurred(mSocket.errorString());
      if( mSocket.state() == QAbstractSocket::UnconnectedState )
        scheduleReconnect();
      }

    //!
    //! \brief onReadyRead Parses newline-delimited JSON messages received from the VPS
    //!
    void onReadyRead()
      {
      while( mSocket.canReadLine() ) {
        const QByteArray line = mSocket.readLine().trimmed();

        if( line.isEmpty() )          // Empty line is a keepalive heartbeat
          continue;

        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(line, &parseError);
        if( parseError.error != QJsonParseError::NoError || !doc.isObject() ) {
          qWarning() << "[MCP VPS] некорректный JSON:" << parseError.errorString();
          continue;
          }

        mKeepAliveTimer.start();

        const QJsonObject object = doc.object();
        if( object.value(QStringLiteral("vps")).toString() == QStringLiteral("ok") )
          continue;                   // Service response from the VPS to key registration

        emit messageReceived(object);
        }
      }

    //!
    //! \brief sendKeepAlive Sends an empty line heartbeat when the tunnel is connected
    //!
    void sendKeepAlive()
      {
      if( mSocket.state() == QAbstractSocket::ConnectedState )
        mSocket.write("\n", 1);
      }

    //!
    //! \brief scheduleReconnect Starts the single-shot reconnect timer if transport is active
    //!
    void scheduleReconnect()
      {
      if( mActive && !mReconnectTimer.isActive() )
        mReconnectTimer.start();
      }

    //!
    //! \brief setStatus Stores new tunnel status and emits vpsStatusChanged on change
    //! \param status     New tunnel state code
    //!
    void setStatus(int status)
      {
      if( mStatus == status )
        return;

      mStatus = status;
      emit vpsStatusChanged(mStatus);
      }

    QString    mKey;                      //!< Instance key
    QString    mIp;                       //!< VPS address
    int        mPort = 0;                 //!< VPS port

    QTcpSocket mSocket;                   //!< Tunnel socket
    QTimer     mKeepAliveTimer;           //!< Idle keepalive timer
    QTimer     mReconnectTimer;           //!< Single-shot reconnect timer

    int        mStatus = StatusDisconnected; //!< Current tunnel state code
    bool       mActive = false;              //!< True between start() and stop()
  };


#endif // SVMCPVPSTRANSPORT_H
