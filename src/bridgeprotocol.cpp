// SPDX-License-Identifier: BSD-3-Clause

#include "bridgeprotocol.h"

#include <QChar>
#include <QList>
#include <algorithm>
#include <optional>
#include <rfl/Literal.hpp>
#include <rfl/json.hpp>
#include <string>

namespace bridge {
// The contract's shapes (types/qtmediaplayer.d.ts), as reflect-cpp reads and
// writes them: the names are the JSON's, and an empty std::optional is left
// out of the reply. In a named namespace, not an anonymous one: reflect-cpp
// counts a struct's fields through conversions that need linkage, and
// std::optional<AppConversion> failed to compile there.
namespace wire {

using JobStatusName =
    rfl::Literal<"queued", "running", "done", "failed", "cancelled">;
using ConversionStatusName =
    rfl::Literal<"waiting", "fits", "queued", "running", "done", "failed",
                 "cancelled">;

struct AppError {
  bool ok = false;
  std::string error;
};

struct AppStatus {
  bool ok = true;
  rfl::Literal<"QtMediaPlayer"> app;
  std::string version;
  int api = kApi;
};

// Read with rfl::DefaultIfMissing: only url is needed (checked below).
struct AppDownloadRequest {
  std::string url;
  std::optional<std::string> referer;
  std::optional<std::string> title;
  bool reduce = false;
};

struct AppDownloadQueued {
  bool ok = true;
  int id = 0;
};

struct AppConversion {
  ConversionStatusName status;
  double progress = -1;
};

struct AppDownloadState {
  bool ok = true;
  int id = 0;
  JobStatusName status;
  double progress = -1;
  std::optional<std::string> file;
  std::optional<std::string> error;
  std::optional<AppConversion> reduce;
};

}  // namespace wire

namespace {

using wire::AppConversion;
using wire::AppDownloadQueued;
using wire::AppDownloadRequest;
using wire::AppDownloadState;
using wire::AppError;
using wire::AppStatus;
using wire::ConversionStatusName;
using wire::JobStatusName;

constexpr QByteArrayView kStatusPath("/v1/status");
constexpr QByteArrayView kDownloadPath("/v1/download");
constexpr QByteArrayView kDownloadPrefix("/v1/download/");

JobStatusName nameOf(JobStatus status) {
  switch (status) {
    case JobStatus::kQueued:
      return JobStatusName::make<"queued">();
    case JobStatus::kRunning:
      return JobStatusName::make<"running">();
    case JobStatus::kDone:
      return JobStatusName::make<"done">();
    case JobStatus::kFailed:
      return JobStatusName::make<"failed">();
    case JobStatus::kCancelled:
      return JobStatusName::make<"cancelled">();
  }
  return JobStatusName::make<"failed">();
}

ConversionStatusName nameOf(ConversionStatus status) {
  switch (status) {
    case ConversionStatus::kWaiting:
      return ConversionStatusName::make<"waiting">();
    case ConversionStatus::kFits:
      return ConversionStatusName::make<"fits">();
    case ConversionStatus::kQueued:
      return ConversionStatusName::make<"queued">();
    case ConversionStatus::kRunning:
      return ConversionStatusName::make<"running">();
    case ConversionStatus::kDone:
      return ConversionStatusName::make<"done">();
    case ConversionStatus::kFailed:
      return ConversionStatusName::make<"failed">();
    case ConversionStatus::kCancelled:
      return ConversionStatusName::make<"cancelled">();
  }
  return ConversionStatusName::make<"failed">();
}

template <typename T>
Reply jsonReply(int status, const T& value) {
  return {status, QByteArray::fromStdString(rfl::json::write(value)), {}};
}

Reply failure(int status, const QString& error) {
  return jsonReply(status, AppError{.error = error.toStdString()});
}

// The 405 of a method the route doesn't take; allow names those it does.
Reply wrongMethod(const QByteArray& allow) {
  Reply reply = failure(405, QStringLiteral("method not allowed"));
  reply.headers.emplace_back("Allow", allow);
  return reply;
}

// A character of an HTTP token (RFC 9110 §5.6.2): a method or a header name.
bool isTokenChar(char c) {
  if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
      (c >= '0' && c <= '9')) {
    return true;
  }
  return QByteArrayView("!#$%&'*+-.^_`|~").contains(c);
}

bool isToken(QByteArrayView text) {
  return !text.isEmpty() && std::ranges::all_of(text, isTokenChar);
}

bool isDigits(QByteArrayView text) {
  return !text.isEmpty() &&
         std::ranges::all_of(text, [](char c) { return c >= '0' && c <= '9'; });
}

// The blank line that ends the head: the end of "\n\n" or "\n\r\n" (lines
// end in CRLF, or a bare LF); -1 until it has come.
qsizetype headEnd(const QByteArray& buffer) {
  const qsizetype lf = buffer.indexOf("\n\n");
  const qsizetype crlf = buffer.indexOf("\n\r\n");
  if (lf < 0) return crlf < 0 ? -1 : crlf + 3;
  if (crlf < 0 || lf < crlf) return lf + 2;
  return crlf + 3;
}

// An http(s) link with a host, as the managers take it.
std::optional<QUrl> webLink(const std::string& text) {
  const QUrl url(QString::fromStdString(text).trimmed(), QUrl::StrictMode);
  if (!url.isValid() || url.host().isEmpty() ||
      (url.scheme() != QLatin1String("http") &&
       url.scheme() != QLatin1String("https"))) {
    return std::nullopt;
  }
  return url;
}

// The Authorization header holds "Bearer <token>" (the scheme in any case).
bool authorized(QByteArrayView authorization, QByteArrayView token) {
  if (token.isEmpty()) return false;
  const QByteArrayView value = authorization.trimmed();
  const qsizetype space = value.indexOf(' ');
  if (space < 0 ||
      value.first(space).compare("bearer", Qt::CaseInsensitive) != 0) {
    return false;
  }
  return sameSecret(value.sliced(space + 1).trimmed(), token);
}

Reply queue(const Request& request, Backend& backend) {
  const auto read = rfl::json::read<AppDownloadRequest, rfl::DefaultIfMissing>(
      request.body.toStdString());
  if (!read) {
    return failure(400, QStringLiteral("the body isn't a download's JSON: %1")
                            .arg(QString::fromStdString(read.error().what())));
  }
  DownloadOrder order;
  const std::optional<QUrl> url = webLink(read->url);
  if (!url) return failure(400, QStringLiteral("url isn't an http(s) link"));
  order.url = *url;
  if (read->referer && !read->referer->empty()) {
    const std::optional<QUrl> referer = webLink(*read->referer);
    if (!referer) {
      return failure(400, QStringLiteral("referer isn't an http(s) link"));
    }
    order.referer = *referer;
  }
  if (read->title) {
    QString title = QString::fromStdString(*read->title).simplified();
    title.removeIf(
        [](QChar c) { return c.category() == QChar::Other_Control; });
    order.title = title.left(kMaxTitle);
  }
  order.reduce = read->reduce;
  const int id = backend.queueDownload(order);
  if (id <= 0)
    return failure(500, QStringLiteral("the download wasn't queued"));
  return jsonReply(202, AppDownloadQueued{.id = id});
}

Reply stateOf(int id, const Backend& backend) {
  const std::optional<DownloadState> state = backend.downloadState(id);
  if (!state) return failure(404, QStringLiteral("no such download"));
  AppDownloadState reply{
      .id = id, .status = nameOf(state->status), .progress = state->progress};
  if (!state->file.isEmpty()) reply.file = state->file.toStdString();
  if (!state->error.isEmpty()) reply.error = state->error.toStdString();
  if (state->conversion) {
    reply.reduce = AppConversion{.status = nameOf(state->conversion->status),
                                 .progress = state->conversion->progress};
  }
  return jsonReply(200, reply);
}

// "/v1/download/<id>"'s id: digits only, 1 or more; 0 otherwise.
int downloadId(QByteArrayView path) {
  const QByteArrayView digits = path.sliced(kDownloadPrefix.size());
  // Past nine digits it may not fit in an int: no such download either way.
  if (!isDigits(digits) || digits.size() > 9) return 0;
  return digits.toInt();
}

}  // namespace

RequestParser::State RequestParser::feed(QByteArrayView data) {
  if (state_ != State::kIncomplete) return state_;
  buffer_.append(data);
  if (body_start_ < 0) {
    const qsizetype end = headEnd(buffer_);
    if (end < 0 ? buffer_.size() > kMaxHead : end > kMaxHead) {
      return refuse(
          State::kTooLarge,
          QStringLiteral("the request's head is over %1 bytes").arg(kMaxHead));
    }
    if (end < 0) return state_;
    if (parseHead(end) != State::kIncomplete) return state_;
  }
  return takeBody();
}

RequestParser::State RequestParser::refuse(State state, const QString& error) {
  state_ = state;
  error_ = error;
  buffer_.clear();
  return state_;
}

RequestParser::State RequestParser::parseHead(qsizetype head_size) {
  QList<QByteArray> lines = buffer_.first(head_size).split('\n');
  for (QByteArray& line : lines) {
    if (line.endsWith('\r')) line.chop(1);
  }
  // The blank line that ended it.
  while (!lines.isEmpty() && lines.constLast().isEmpty()) lines.removeLast();
  if (lines.isEmpty()) {
    return refuse(State::kBad, QStringLiteral("no request line"));
  }

  // "GET /v1/status HTTP/1.1": one space between the three.
  const QList<QByteArray> parts = lines.constFirst().split(' ');
  if (parts.size() != 3 || !isToken(parts.at(0)) ||
      !parts.at(1).startsWith('/') ||
      (parts.at(2) != "HTTP/1.1" && parts.at(2) != "HTTP/1.0")) {
    return refuse(State::kBad, QStringLiteral("bad request line"));
  }
  request_.method = parts.at(0);
  const QByteArray& target = parts.at(1);
  qsizetype path_end = target.indexOf('?');
  if (path_end < 0) path_end = target.indexOf('#');
  request_.path = path_end < 0 ? target : target.first(path_end);

  std::optional<qsizetype> length;
  bool has_authorization = false;
  for (qsizetype i = 1; i < lines.size(); ++i) {
    const QByteArray& line = lines.at(i);
    const qsizetype colon = line.indexOf(':');
    // No name, a space before the colon, or a line folded into the last one.
    if (colon <= 0 || !isToken(line.first(colon))) {
      return refuse(State::kBad, QStringLiteral("bad header line"));
    }
    const QByteArray name = line.first(colon).toLower();
    const QByteArray value = line.sliced(colon + 1).trimmed();
    if (name == "content-length") {
      if (!isDigits(value)) {
        return refuse(State::kBad, QStringLiteral("bad Content-Length"));
      }
      // Past twelve digits it would overflow, and it is over the cap anyway.
      const qsizetype size =
          value.size() > 12 ? kMaxBody + 1 : value.toLongLong();
      if (length && *length != size) {
        return refuse(State::kBad, QStringLiteral("two Content-Lengths"));
      }
      length = size;
    } else if (name == "transfer-encoding") {
      return refuse(State::kBad,
                    QStringLiteral("only bodies with a Content-Length"));
    } else if (name == "authorization") {
      if (has_authorization) {
        return refuse(State::kBad, QStringLiteral("two Authorizations"));
      }
      has_authorization = true;
      request_.authorization = value;
    }
  }
  body_size_ = length.value_or(0);
  if (body_size_ > kMaxBody) {
    return refuse(State::kTooLarge,
                  QStringLiteral("the body is over %1 bytes").arg(kMaxBody));
  }
  body_start_ = head_size;
  return state_;
}

RequestParser::State RequestParser::takeBody() {
  if (buffer_.size() - body_start_ < body_size_) return state_;
  request_.body = buffer_.sliced(body_start_, body_size_);
  buffer_.clear();
  state_ = State::kComplete;
  return state_;
}

bool sameSecret(QByteArrayView a, QByteArrayView b) {
  // Every byte of the longer one is compared, whatever came before: the
  // time says nothing about how much of the token was right.
  const qsizetype size = std::max(a.size(), b.size());
  unsigned difference = a.size() == b.size() ? 0U : 1U;
  for (qsizetype i = 0; i < size; ++i) {
    const unsigned x = i < a.size() ? static_cast<unsigned char>(a.at(i)) : 0U;
    const unsigned y = i < b.size() ? static_cast<unsigned char>(b.at(i)) : 0U;
    difference |= x ^ y;
  }
  return difference == 0;
}

Reply route(const Request& request, QByteArrayView token, Backend* backend) {
  const bool get = request.method == "GET";
  const bool post = request.method == "POST";
  if (!get && !post) return wrongMethod("GET, POST");
  if (!authorized(request.authorization, token)) {
    Reply reply = failure(401, QStringLiteral("missing or wrong token"));
    reply.headers.emplace_back("WWW-Authenticate", "Bearer");
    return reply;
  }
  if (!backend) return failure(500, QStringLiteral("the app isn't ready"));

  const QByteArrayView path(request.path);
  if (path == kStatusPath) {
    if (!get) return wrongMethod("GET");
    return jsonReply(200,
                     AppStatus{.version = backend->version().toStdString()});
  }
  if (path == kDownloadPath) {
    if (!post) return wrongMethod("POST");
    return queue(request, *backend);
  }
  if (path.startsWith(kDownloadPrefix)) {
    const int id = downloadId(path);
    if (id <= 0) return failure(404, QStringLiteral("no such download"));
    if (!get) return wrongMethod("GET");
    return stateOf(id, *backend);
  }
  return failure(404, QStringLiteral("no such route"));
}

Reply refusal(const RequestParser& parser) {
  const bool too_large = parser.state() == RequestParser::State::kTooLarge;
  const QString error =
      parser.error().isEmpty() ? QStringLiteral("bad request") : parser.error();
  return failure(too_large ? 413 : 400, error);
}

QByteArray toHttp(const Reply& reply) {
  const char* reason = "Error";
  switch (reply.status) {
    case 200:
      reason = "OK";
      break;
    case 202:
      reason = "Accepted";
      break;
    case 400:
      reason = "Bad Request";
      break;
    case 401:
      reason = "Unauthorized";
      break;
    case 404:
      reason = "Not Found";
      break;
    case 405:
      reason = "Method Not Allowed";
      break;
    case 413:
      reason = "Content Too Large";
      break;
    case 500:
      reason = "Internal Server Error";
      break;
    default:
      break;
  }
  QByteArray http = "HTTP/1.1 " + QByteArray::number(reply.status) + ' ' +
                    reason +
                    "\r\nContent-Type: application/json\r\n"
                    "Content-Length: " +
                    QByteArray::number(reply.body.size()) +
                    "\r\nCache-Control: no-store\r\n"
                    "X-Content-Type-Options: nosniff\r\n"
                    "Connection: close\r\n";
  for (const auto& [name, value] : reply.headers) {
    http += name + ": " + value + "\r\n";
  }
  return http + "\r\n" + reply.body;
}

}  // namespace bridge
