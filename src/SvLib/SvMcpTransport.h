/*
Project "SvLib common library."
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev

Internet
  www.SalixEDA.org

Description
  Abstract transport interface for Model Context Protocol (MCP) communication.
  Concrete transports implement a message channel between the MCP server and
  an external client, and translate transport events into Qt signals.

History
  29.12.2026 v1 Initial version
*/
#ifndef SVMCPTRANSPORT_H
#define SVMCPTRANSPORT_H

#include <QObject>

//!
//! \brief Abstract transport layer interface for MCP communication
//!
//! A transport owns the communication channel, receives incoming JSON-RPC
//! messages, emits them through messageReceived and sends outgoing messages
//! provided by the MCP server. Concrete implementations are responsible only
//! for framing and delivery; protocol handling belongs to SvMcpServer.
//!
class SvMcpTransport : public QObject
  {
    Q_OBJECT

  public:
    //!
    //! \brief SvMcpTransport Constructs transport object
    //! \param parent         Parent QObject
    //!
    explicit SvMcpTransport(QObject* parent = nullptr) : QObject(parent) {}

    //!
    //! \brief ~SvMcpTransport Virtual destructor
    //!
    virtual ~SvMcpTransport() = default;

    //!
    //! \brief start Starts listening or opens communication channel
    //! \return      true if transport started successfully
    //!
    virtual bool start() = 0;

    //!
    //! \brief stop Stops transport and closes active connections
    //!
    virtual void stop() = 0;

  public slots:
    //!
    //! \brief sendMessage Sends JSON-RPC message to connected client
    //! \param message     JSON object representing JSON-RPC message
    //!
    virtual void sendMessage(const QJsonObject& message) = 0;

  signals:
    //!
    //! \brief messageReceived Emitted when valid JSON-RPC message is received
    //! \param message         Received JSON object
    //!
    void messageReceived(const QJsonObject& message);

    //!
    //! \brief clientConnected Emitted when MCP client establishes connection
    //!
    void clientConnected();

    //!
    //! \brief clientDisconnected Emitted when MCP client disconnects
    //!
    void clientDisconnected();

    //!
    //! \brief errorOccurred Emitted when transport-level error happens
    //! \param errorText     Human-readable error description
    //!
    void errorOccurred(const QString& errorText);
  };


#endif // SVMCPTRANSPORT_H
