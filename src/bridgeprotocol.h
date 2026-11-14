// SPDX-License-Identifier: BSD-3-Clause

#ifndef BRIDGEPROTOCOL_H
#define BRIDGEPROTOCOL_H

#include <QByteArray>
#include <QByteArrayView>
#include <QString>
#include <QUrl>
#include <QtGlobal>
#include <optional>
#include <utility>
#include <vector>

// What ScriptBridge's server speaks, apart from its socket and the managers
// behind it, so tests/tst_scriptbridge.cpp can take it apart: a minimal
// HTTP/1.1 (one request per connection), the bearer token and the routes of
// Image Board Helper's contract (types/qtmediaplayer.d.ts in that
// repository; root CLAUDE.md). JSON both ways, through reflect-cpp, with ok in
// every reply, and never a CORS header: a page may send to 127.0.0.1 but
// can't read the reply, and without the token it gets nothing done.
namespace bridge {

inline constexpr quint16 kPort = 8745;
// The contract's version (AppStatus.api).
inline constexpr int kApi = 1;
// A download's body is a link and a few words: anything bigger is refused.
inline constexpr qsizetype kMaxBody = 64 * 1024;
// The request line and headers.
inline constexpr qsizetype kMaxHead = 8 * 1024;

struct Request {
  QByteArray method;         // "GET", as sent (methods are case-sensitive).
  QByteArray path;           // "/v1/status", without the query.
  QByteArray authorization;  // The header's value, trimmed; empty if none.
  QByteArray body;
};

struct Reply {
  int status = 200;
  QByteArray body;  // JSON.
  // Besides the ones every reply has (Allow, WWW-Authenticate).
  std::vector<std::pair<QByteArray, QByteArray>> headers;
};

// One request read as its bytes arrive, in pieces of any size: the head up to
// its blank line (CRLF, or a bare LF), then Content-Length bytes of body. No
// chunked bodies; bytes past the body are ignored (one request per
// connection).
class RequestParser {
 public:
  enum class State { kIncomplete, kComplete, kBad, kTooLarge };

  // Takes the next bytes; once past kIncomplete, the state stays.
  State feed(QByteArrayView data);
  State state() const { return state_; }
  // Whole once kComplete.
  const Request& request() const { return request_; }
  // Why kBad or kTooLarge, in English.
  const QString& error() const { return error_; }

 private:
  // Reads the head in buffer_'s first head_size bytes.
  State parseHead(qsizetype head_size);
  State refuse(State state, const QString& error);
  // kComplete once the body is all in buffer_.
  State takeBody();

  QByteArray buffer_;
  qsizetype body_start_ = -1;  // Where the body starts, once the head is in.
  qsizetype body_size_ = 0;
  Request request_;
  QString error_;
  State state_ = State::kIncomplete;
};

// The contract's AppJobStatus.
enum class JobStatus { kQueued, kRunning, kDone, kFailed, kCancelled };
// A download's conversion (AppDownloadState.reduce.status): kWaiting until
// the video is measured, kFits when it needs none, else the conversion's.
enum class ConversionStatus {
  kWaiting,
  kFits,
  kQueued,
  kRunning,
  kDone,
  kFailed,
  kCancelled,
};

struct Conversion {
  ConversionStatus status = ConversionStatus::kWaiting;
  double progress = -1;  // 0 to 1; -1 while unknown.
};

// POST /v1/download's body, checked: url and referer are http(s).
struct DownloadOrder {
  QUrl url;
  QUrl referer;   // Empty for none.
  QString title;  // Simplified, at most kMaxTitle characters; may be empty.
  bool reduce = false;
};
inline constexpr qsizetype kMaxTitle = 200;

// GET /v1/download/<id>'s answer.
struct DownloadState {
  JobStatus status = JobStatus::kQueued;
  double progress = -1;  // 0 to 1; -1 while unknown.
  QString file;          // The saved file's path, once done.
  QString error;         // Why it failed.
  // A download asked to be converted, once saved.
  std::optional<Conversion> conversion;
};

// What the routes ask of the app (ScriptBridge, over DownloadManager and
// ReduceManager), on the GUI thread.
class Backend {
 public:
  Backend() = default;
  Backend(const Backend&) = delete;
  Backend& operator=(const Backend&) = delete;
  virtual ~Backend() = default;

  // The app's version name.
  virtual QString version() const = 0;
  // The download's id (> 0, valid while the app runs), or 0 if it couldn't
  // be queued.
  virtual int queueDownload(const DownloadOrder& order) = 0;
  // Empty for an id the app doesn't know (or no longer lists).
  virtual std::optional<DownloadState> downloadState(int id) const = 0;
};

// Whether a and b hold the same bytes, in a time that depends on their
// lengths only (not on where they differ). Two empty values are the same:
// route() refuses an empty token itself.
bool sameSecret(QByteArrayView a, QByteArrayView b);

// The reply to a parsed request. token is the one the settings show; an
// empty one lets nothing in. Methods other than GET and POST are refused
// first (a browser's preflight carries no token), then the token, then the
// route. backend null: 500.
Reply route(const Request& request, QByteArrayView token, Backend* backend);

// The reply to a request the parser refused (400 or 413).
Reply refusal(const RequestParser& parser);

// reply as HTTP/1.1: its status line, Content-Type: application/json,
// Content-Length, Cache-Control: no-store, Connection: close, its own
// headers, then the body.
QByteArray toHttp(const Reply& reply);

}  // namespace bridge

#endif  // BRIDGEPROTOCOL_H
