/*
Project "SvLib common library."
Copyright (c) 2026 Alexander Sibilev

SPDX-License-Identifier: GPL-3.0-or-later

Author
  Alexander Sibilev

Internet
  www.SalixEDA.org

Description
  Local HTTP transport for the Model Context Protocol (MCP) server.
  Listens on the loopback interface and exposes a single JSON-RPC endpoint
  at /mcp. POST requests with an "id" field are held open until the server
  sends a matching response; notifications are acknowledged immediately with
  HTTP 202 Accepted. GET requests are rejected with 405 Method Not Allowed,
  and DELETE requests are acknowledged with 204 No Content.

History
  29.12.2026 v1 Initial version
*/
#ifndef SVMCPHTTPTRANSPORT_H
#define SVMCPHTTPTRANSPORT_H

#include "SvMcpTransport.h"

#include <QHttpServer>
#include <QHttpServerResponder>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QHostAddress>
#include <QSharedPointer>
#include <QQueue>

//!
//! \brief MCP transport over a local HTTP JSON-RPC endpoint
//!
//! Each POST request containing a JSON-RPC request is kept pending in a queue
//! until the MCP server calls sendMessage() with the corresponding response.
//! Only one pending HTTP request is expected at a time in the current design.
//!
class SvMcpHttpTransport : public SvMcpTransport
  {
    Q_OBJECT

    quint16     mPort;                                   //!< TCP port to listen on
    QHttpServer mServer;                                 //!< HTTP server instance

    QQueue<QSharedPointer<QPromise<QHttpServerResponse>>> mPendingPromises; //!< Pending HTTP responses

  public:
    //!
    //! \brief SvMcpHttpTransport Constructs HTTP transport object
    //! \param port   TCP port to listen on
    //! \param parent Parent QObject
    //!
    explicit SvMcpHttpTransport(quint16 port = 1976, QObject* parent = nullptr)
      : SvMcpTransport(parent), mPort(port)
      {
      setupRoutes();
      }

    //!
    //! \brief ~SvMcpHttpTransport Destroys transport and completes pending requests
    //!
    ~SvMcpHttpTransport() override
      {
      SvMcpHttpTransport::stop();
      }

    //!
    //! \brief start Starts listening on the loopback interface
    //! \return      true if the HTTP server started successfully
    //!
    bool start() override
      {
      if( mServer.listen(QHostAddress::LocalHost, mPort) == 0 ) {
        emit errorOccurred(QString(tr("Не удалось запустить HTTP-сервер на порту %1")).arg(mPort));
        return false;
        }
      return true;
      }

    //!
    //! \brief stop Completes all pending HTTP requests with 503 Service Unavailable
    //!
    void stop() override
      {
      while( !mPendingPromises.isEmpty() ) { // QQueue has no clear(), so dequeue all entries
        auto promise = mPendingPromises.dequeue();
        if( promise ) {
          promise->addResult( QHttpServerResponse(QHttpServerResponder::StatusCode::ServiceUnavailable) );
          promise->finish();
          }
        }
      }

    //!
    //! \brief sendMessage Sends JSON-RPC message as a response to the oldest pending HTTP request
    //! \param message     JSON object representing JSON-RPC message
    //!
    void sendMessage(const QJsonObject& message) override
      {
      if( mPendingPromises.isEmpty() ) {
        emit errorOccurred("...");
        return;
        }

      auto promise = mPendingPromises.dequeue();
      if( !promise ) {
        return;
        }

      // Build the response body; QHttpServer sends it as soon as the promise is finished
      QByteArray payload = QJsonDocument(message).toJson(QJsonDocument::Compact);
      promise->addResult( QHttpServerResponse( QByteArray("application/json"), payload ) );
      promise->finish();
      }

    //!
    //! \brief setupRoutes Registers HTTP routes for the /mcp endpoint
    //!
    void setupRoutes()
      {
      mServer.route("/mcp", QHttpServerRequest::Method::Post,
                    [this](const QHttpServerRequest& request) -> QFuture<QHttpServerResponse> {
        qDebug() << "[MCP]" << request.method() << request.url().path() << request.headers();
        QJsonParseError parseError;
        QJsonDocument doc = QJsonDocument::fromJson(request.body(), &parseError);

        if( parseError.error != QJsonParseError::NoError || !doc.isObject() ) {
          // Immediate response for malformed JSON
          return QtFuture::makeReadyValueFuture( QHttpServerResponse( QByteArray("{\"error\":\"Invalid JSON\"}"),
                                                                      QByteArray("application/json"),
                                                                      QHttpServerResponder::StatusCode::BadRequest) );
          }

        QJsonObject jsonObj = doc.object();

        // JSON-RPC notifications (without an "id" field) require no response:
        // immediately return 202 Accepted
        if( !jsonObj.contains("id") ) {
          emit messageReceived(jsonObj);
          return QtFuture::makeReadyValueFuture( QHttpServerResponse(QHttpServerResponder::StatusCode::Accepted) );
          }
        auto promise = QSharedPointer<QPromise<QHttpServerResponse>>::create();
        QFuture<QHttpServerResponse> future = promise->future();
        promise->start();

        mPendingPromises.enqueue(std::move(promise)); // std::move as recommended by Qt

        emit messageReceived(jsonObj);
        return future;
        });


      mServer.route("/mcp", QHttpServerRequest::Method::Get,
                    [](const QHttpServerRequest&) {
          QHttpServerResponse resp(QHttpServerResponder::StatusCode::MethodNotAllowed);
          resp.setHeader("Allow", "POST, DELETE");
          return resp;
      });

      mServer.route("/mcp", QHttpServerRequest::Method::Delete,
                    [](const QHttpServerRequest&) {
          return QHttpServerResponse(QHttpServerResponder::StatusCode::NoContent);
      });

      mServer.setMissingHandler([](const QHttpServerRequest& request, QHttpServerResponder&& responder) {
          qWarning() << "[MCP 404]" << request.method() << request.url().path() << request.headers();
          responder.write(QHttpServerResponder::StatusCode::NotFound);
      });
      }
  };

#endif // SVMCPHTTPTRANSPORT_H
