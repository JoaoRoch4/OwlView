// SPDX-License-Identifier: BSD-3-Clause

#ifndef HTTPSTUB_H
#define HTTPSTUB_H

#include <QByteArray>
#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <memory>

// A web server on 127.0.0.1 for the tests, in the test's own thread (QTRY_*
// runs its events while a download blocks another thread): each path serves
// its bytes, honouring a Range or not, with a length or not, at once or in
// slow pieces; and it keeps each request's headers. One request per
// connection, closed after the answer.
class HttpStub {
 public:
  struct Options {
    bool ranges =
        true;  // "Range: bytes=N-" gets 206 and the rest; "N-M", M included.
    bool length = true;    // Content-Length sent; else the close ends it.
    int chunk_ms = 0;      // Above 0: 8 KiB at a time, this far apart.
    int status = 200;      // Another: that status and no body.
    int cut_after = 0;     // Above 0: the connection drops after so many bytes.
    QByteArray type = {};  // Its Content-Type; none sent when empty.
  };

  HttpStub() {
    server_.listen(QHostAddress::LocalHost);
    QObject::connect(&server_, &QTcpServer::newConnection, &server_, [this] {
      while (QTcpSocket* socket = server_.nextPendingConnection()) {
        accept(socket);
      }
    });
  }

  QUrl url(const QString& path) const {
    return QUrl(QStringLiteral("http://127.0.0.1:%1%2")
                    .arg(server_.serverPort())
                    .arg(path));
  }

  // Not a default argument: the nested Options, with its member
  // initializers, isn't complete there yet (GCC refuses it).
  void serve(const QString& path, const QByteArray& body) {
    serve(path, body, Options());
  }
  void serve(const QString& path, const QByteArray& body,
             const Options& options) {
    files_.insert(path, {body, options});
  }

  // Each request's headers, their names in lower case, in arrival order.
  QList<QHash<QByteArray, QByteArray>> requests() const { return requests_; }
  // Each request's path with its query, in arrival order.
  QStringList targets() const { return targets_; }

 private:
  struct File {
    QByteArray body;
    Options options;
  };

  static constexpr qsizetype kChunk = 8192;

  // What a connection has sent so far, until its request is answered.
  struct Incoming {
    QByteArray head;
    bool answered = false;
  };

  void accept(QTcpSocket* socket) {
    auto incoming = std::make_shared<Incoming>();
    QObject::connect(socket, &QTcpSocket::disconnected, socket,
                     &QObject::deleteLater);
    QObject::connect(socket, &QTcpSocket::readyRead, socket,
                     [this, socket, incoming] {
                       if (incoming->answered) return;
                       incoming->head.append(socket->readAll());
                       const qsizetype end = incoming->head.indexOf("\r\n\r\n");
                       if (end < 0) return;
                       incoming->answered = true;
                       answer(socket, incoming->head.left(end));
                     });
  }

  void answer(QTcpSocket* socket, const QByteArray& request) {
    const QList<QByteArray> lines = request.split('\n');
    QHash<QByteArray, QByteArray> headers;
    for (qsizetype i = 1; i < lines.size(); ++i) {
      const QByteArray line = lines.at(i).trimmed();
      const qsizetype colon = line.indexOf(':');
      if (colon > 0) {
        headers.insert(line.left(colon).trimmed().toLower(),
                       line.mid(colon + 1).trimmed());
      }
    }
    requests_.append(headers);
    const QString path =
        QString::fromLatin1(lines.value(0).trimmed().split(' ').value(1));
    targets_.append(path);
    auto file = files_.constFind(path);
    // A path served without a query answers it with any (an API's).
    if (file == files_.cend()) {
      file = files_.constFind(path.section(QLatin1Char('?'), 0, 0));
    }
    if (file == files_.cend()) {
      send(socket, "404 Not Found", {}, {}, 0);
      return;
    }
    const Options& options = file->options;
    if (options.status != 200) {
      send(socket, QByteArray::number(options.status) + " Error", {}, {}, 0);
      return;
    }
    const qint64 size = file->body.size();
    qint64 from = 0;
    qint64 to = size - 1;
    const QByteArray range = headers.value("range");
    const bool part = options.ranges && range.startsWith("bytes=");
    if (part) {
      const qsizetype dash = range.indexOf('-');
      from = range.mid(6, dash - 6).toLongLong();
      if (dash + 1 < range.size()) {
        to = std::min(to, range.mid(dash + 1).toLongLong());
      }
    }
    QByteArray status = "200 OK";
    QByteArray extra;
    if (options.ranges) extra += "Accept-Ranges: bytes\r\n";
    if (part) {
      status = "206 Partial Content";
      extra += "Content-Range: bytes " + QByteArray::number(from) + '-' +
               QByteArray::number(to) + '/' + QByteArray::number(size) + "\r\n";
    }
    QByteArray body = file->body.mid(from, to - from + 1);
    if (options.length) {
      extra += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    }
    if (!options.type.isEmpty()) {
      extra += "Content-Type: " + options.type + "\r\n";
    }
    if (options.cut_after > 0) body = body.left(options.cut_after);
    send(socket, status, extra, body, options.chunk_ms);
  }

  // The answer, then the connection closed.
  static void send(QTcpSocket* socket, const QByteArray& status,
                   const QByteArray& headers, const QByteArray& body,
                   int chunk_ms) {
    socket->write("HTTP/1.1 " + status + "\r\n" + headers +
                  "Connection: close\r\n\r\n");
    if (chunk_ms <= 0) {
      socket->write(body);
      socket->disconnectFromHost();
      return;
    }
    // The socket's child: it goes with the socket if the client hangs up.
    auto* timer = new QTimer(socket);
    auto rest = std::make_shared<QByteArray>(body);
    QObject::connect(timer, &QTimer::timeout, socket, [socket, timer, rest] {
      socket->write(rest->left(kChunk));
      rest->remove(0, kChunk);
      if (rest->isEmpty()) {
        timer->stop();
        socket->disconnectFromHost();
      }
    });
    timer->start(chunk_ms);
  }

  QStringList targets_;
  QTcpServer server_;
  QHash<QString, File> files_;
  QList<QHash<QByteArray, QByteArray>> requests_;
};

#endif  // HTTPSTUB_H
