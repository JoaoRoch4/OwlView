// SPDX-License-Identifier: BSD-3-Clause

#include "streamfetch.h"

#include <curl/curl.h>
#include <owl/async/registry.h>

#include <QByteArray>
#include <QByteArrayView>
#include <QDir>
#include <QStandardPaths>
#include <QStorageInfo>
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>

#include "applogcalls.h"
#include "curlcerts.h"

namespace owl::connection::web {
namespace {

/**
 * What one request asks for. Not the whole rest at once: YouTube slows a long
 * one down to the pace of the picture. The connection stays for the next.
 */
constexpr qint64 kPiece = qint64{10} * 1024 * 1024;
/**
 * The reader waits this many seconds ahead of what comes: it gets there as
 * soon as another connection would. In bytes, at least and at most.
 */
constexpr double kNearSeconds = 1.5;
constexpr qint64 kNearLeast = qint64{32} * 1024;
constexpr qint64 kNearMost = qint64{4} * 1024 * 1024;
/** What a second reader asks for at once: a key frame, most times. */
constexpr qint64 kSidePiece = qint64{512} * 1024;
constexpr qint64 kWindowMs = 500; /**< The speed is taken this often. */

/** What a server says of lists of pieces, and of a page about an error. */
bool isVideoItself(const QByteArray& type) {
  constexpr auto kOthers = std::to_array<QByteArrayView>(
      {"mpegurl", "dash+xml", "text/", "application/json"});
  return std::ranges::none_of(
      kOthers, [&](QByteArrayView other) { return type.contains(other); });
}

/** "bytes 0-9/200": 200; -1 for anything else. */
qint64 wholeSize(const QByteArray& content_range) {
  const qsizetype slash = content_range.lastIndexOf('/');
  bool ok = false;
  const qint64 size =
      slash < 0 ? -1 : content_range.mid(slash + 1).trimmed().toLongLong(&ok);
  return ok ? size : -1;
}

}  // namespace

struct StreamFetch::Request {
  StreamFetch* fetch = nullptr;
  std::stop_token stop;
  CURL* curl = nullptr;
  qint64 start = 0; /**< Of what was asked for. */
  qint64 at = 0;    /**< Where the next bytes go. */
  QByteArray range; /**< The answer's Content-Range. */
  QByteArray type;  /**< The answer's Content-Type, in lower case. */
  bool begun = false;
  bool refused = false; /**< Not to be brought this way. */
  bool left = false;    /**< Stopped to ask for another place. */

  static size_t header(char* data, size_t size, size_t count, void* user) {
    auto* request = static_cast<Request*>(user);
    const QByteArray line(data, static_cast<qsizetype>(size * count));
    // A new answer (after a redirect): the last one's say nothing.
    if (line.startsWith("HTTP/")) {
      request->range.clear();
      request->type.clear();
    }
    const qsizetype colon = line.indexOf(':');
    if (colon > 0) {
      const QByteArray name = line.left(colon).trimmed().toLower();
      const QByteArray value = line.mid(colon + 1).trimmed();
      if (name == "content-range") request->range = value;
      if (name == "content-type") request->type = value.toLower();
    }
    return size * count;
  }

  static size_t write(char* data, size_t size, size_t count, void* user) {
    auto* request = static_cast<Request*>(user);
    const auto length = static_cast<qint64>(size * count);
    return request->fetch->take(*request, data, length) ? size * count : 0;
  }

  /** About once a second even with nothing coming; non-zero stops it. */
  static int report(void* user, curl_off_t /*total*/, curl_off_t /*now*/,
                    curl_off_t /*up_total*/, curl_off_t /*up_now*/) {
    auto* request = static_cast<Request*>(user);
    if (request->stop.stop_requested()) return 1;
    const owl::core::MutexLocker lock(&request->fetch->mutex_);
    request->left =
        request->begun && request->fetch->wantedElsewhere(request->at);
    return request->left ? 1 : 0;
  }
};

StreamFetch::StreamFetch(const QUrl& url) : StreamFetch(url, Options()) {}

StreamFetch::StreamFetch(const QUrl& url, const Options& options)
    : url_(url), options_(options) {
  thread_ = owl::async::thread<std::jthread>::create(
      "stream", [this](const std::stop_token& stop) { run(stop); });
}

StreamFetch::~StreamFetch() {
  thread_.ask_to_die();
  wake();
  thread_.finish();
}

void StreamFetch::wake() {
  const owl::core::MutexLocker lock(&mutex_);
  changed_.wakeAll();
}

StreamFetch::Look StreamFetch::look(qint64 at) const {
  const owl::core::MutexLocker lock(&mutex_);
  Look look = look_;
  look.ahead_to = came_.endFrom(at);
  // Nothing for a while: the speed falls, though no piece comes to say so.
  if (window_.isValid() && window_.elapsed() > 4 * kWindowMs) {
    look.speed =
        std::min(look.speed, static_cast<double>(window_bytes_) * 1000 /
                                 static_cast<double>(window_.elapsed()));
  }
  return look;
}

bool StreamFetch::ready(const std::atomic<bool>& gone) {
  const owl::core::MutexLocker lock(&mutex_);
  while (look_.size < 0 && !look_.refused && !gone) changed_.wait(&mutex_);
  return look_.size >= 0 && !look_.refused && !gone;
}

qint64 StreamFetch::read(qint64 at, char* to, qint64 most,
                         const std::atomic<bool>& gone) {
  qint64 length = 0;
  {
    const owl::core::MutexLocker lock(&mutex_);
    reader_ = at;
    while (!gone) {
      length = std::min(most, came_.endFrom(at) - at);
      if (length > 0 || look_.failed || at >= look_.size) break;
      waiting_ = true;
      changed_.wait(&mutex_);
    }
    waiting_ = false;
    if (gone) return -1;
    if (length <= 0) return look_.failed ? -1 : 0;
    reader_ = at + length;
  }
  const owl::core::MutexLocker lock(&read_mutex_);
  return reading_.seek(at) ? reading_.read(to, length) : -1;
}

qint64 StreamFetch::peek(qint64 at, char* to, qint64 most) {
  qint64 length = 0;
  {
    const owl::core::MutexLocker lock(&mutex_);
    length = std::min(most, came_.endFrom(at) - at);
  }
  if (length <= 0) return 0;
  const owl::core::MutexLocker lock(&read_mutex_);
  return reading_.seek(at) ? reading_.read(to, length) : -1;
}

bool StreamFetch::put(qint64 at, const QByteArray& bytes) {
  {
    const owl::core::MutexLocker lock(&read_mutex_);
    if (!reading_.seek(at) || reading_.write(bytes) != bytes.size()) {
      return false;
    }
  }
  const owl::core::MutexLocker lock(&mutex_);
  came_.add(at, at + bytes.size());
  changed_.wakeAll();
  return true;
}

qint64 StreamFetch::missingTo(qint64 at, qint64 most) const {
  const owl::core::MutexLocker lock(&mutex_);
  const auto hole = came_.holeFrom(at, look_.size);
  if (!hole || hole->start != at) return at;
  return std::min(hole->end, at + most);
}

std::optional<ByteRanges::Range> StreamFetch::next() const {
  if (look_.size < 0) return ByteRanges::Range{0, kPiece};
  auto hole = came_.holeFrom(reader_, look_.size);
  if (!hole) hole = came_.holeFrom(0, look_.size);
  if (hole) hole->end = std::min(hole->end, hole->start + kPiece);
  return hole;
}

bool StreamFetch::wantedElsewhere(qint64 at) const {
  // Its byte may have just come, the reader not awake yet.
  if (!waiting_ || came_.endFrom(reader_) != reader_) return false;
  const auto near = std::clamp(static_cast<qint64>(look_.speed * kNearSeconds),
                               kNearLeast, kNearMost);
  return reader_ < at || reader_ > at + near;
}

bool StreamFetch::begin(const Request& request) {
  // NOLINTNEXTLINE(google-runtime-int): libcurl's type.
  long status = 0;
  curl_easy_getinfo(request.curl, CURLINFO_RESPONSE_CODE, &status);
  const qint64 size = status == 206 ? wholeSize(request.range) : -1;
  {
    const owl::core::MutexLocker lock(&mutex_);
    // A later piece: the same file, or it isn't one to go on with.
    if (look_.size >= 0) return size == look_.size;
  }
  if (size <= 0 || !isVideoItself(request.type)) {
    owl::core::applog::info(owl::core::applog::kWeb,
                            "stream: not brought ahead: {}, {}, {} bytes",
                            status, QString::fromLatin1(request.type), size);
    return false;
  }
  const QString folder =
      QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
  QDir().mkpath(folder);
  if (QStorageInfo(folder).bytesAvailable() < size + options_.spare) {
    owl::core::applog::info(owl::core::applog::kWeb,
                            "stream: not brought ahead: no room for {} bytes",
                            size);
    return false;
  }
  file_.setFileTemplate(folder + QStringLiteral("/stream-XXXXXX"));
  if (!file_.open()) return false;
  {
    const owl::core::MutexLocker lock(&read_mutex_);
    reading_.setFileName(file_.fileName());
    if (!reading_.open(QIODevice::ReadWrite | QIODevice::Unbuffered)) {
      return false;
    }
    // Both hold it open: without a name, nothing is left behind.
    QFile::remove(file_.fileName());
  }
  const owl::core::MutexLocker lock(&mutex_);
  look_.size = size;
  window_.start();
  changed_.wakeAll();
  return true;
}

bool StreamFetch::take(Request& request, const char* data, qint64 length) {
  if (request.stop.stop_requested()) return false;
  if (!request.begun) {
    if (!begin(request)) {
      request.refused = true;
      return false;
    }
    request.begun = true;
    file_.seek(request.at);
  }
  if (file_.write(data, length) != length || !file_.flush()) {
    request.refused = true;
    return false;
  }
  owl::async::heartbeat();
  const owl::core::MutexLocker lock(&mutex_);
  came_.add(request.at, request.at + length);
  request.at += length;
  count(length);
  changed_.wakeAll();
  request.left = wantedElsewhere(request.at);
  return !request.left;
}

void StreamFetch::count(qint64 bytes) {
  window_bytes_ += bytes;
  const qint64 elapsed = window_.elapsed();
  if (elapsed < kWindowMs) return;
  const double now =
      static_cast<double>(window_bytes_) * 1000 / static_cast<double>(elapsed);
  // The last few seconds, not the last instant alone.
  look_.speed = look_.speed > 0 ? look_.speed * 0.7 + now * 0.3 : now;
  window_bytes_ = 0;
  window_.start();
}

void StreamFetch::run(const std::stop_token& stop) {
  const owl::async::Busy busy("a video from the web", std::chrono::minutes(2));
  curlcerts::init();
  QElapsedTimer clock;
  clock.start();
  CURL* curl = curl_easy_init();
  const QByteArray address = url_.toEncoded();
  int failures = 0;
  QString error = curl ? QString() : QStringLiteral("libcurl didn't start");
  bool refused = !curl;
  while (!refused && error.isEmpty() && !stop.stop_requested()) {
    std::optional<ByteRanges::Range> hole;
    {
      const owl::core::MutexLocker lock(&mutex_);
      hole = next();
    }
    if (!hole) break;
    Request request{.fetch = this,
                    .stop = stop,
                    .curl = curl,
                    .start = hole->start,
                    .at = hole->start,
                    .range = {},
                    .type = {}};
    const QByteArray range = QByteArray::number(hole->start) + '-' +
                             QByteArray::number(hole->end - 1);
    curl_easy_setopt(curl, CURLOPT_URL, address.constData());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    // Nothing for 15 s: another connection, while there is buffer to play.
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 15L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "MediaPlayer (libcurl)");
    curl_easy_setopt(curl, CURLOPT_RANGE, range.constData());
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, Request::header);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &request);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, Request::write);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &request);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, Request::report);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &request);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curlcerts::use(curl);
    const CURLcode code = curl_easy_perform(curl);
    if (stop.stop_requested()) break;
    if (request.at > request.start) failures = 0;
    if (request.left) continue;
    // Whole, or cut short after some of it: the next round asks for the rest.
    if (code == CURLE_OK && request.at > request.start) continue;
    long status = 0;  // NOLINT(google-runtime-int): libcurl's type.
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    const owl::core::MutexLocker lock(&mutex_);
    const bool began = look_.size >= 0;
    // Its own answer won't change: a link that expired, a file that did.
    const bool final_answer =
        request.refused || (code == CURLE_HTTP_RETURNED_ERROR && status < 500 &&
                            status != 429 && status != 408);
    if (!began || final_answer || ++failures >= options_.tries) {
      refused = !began;
      error = code == CURLE_HTTP_RETURNED_ERROR
                  ? QStringLiteral("HTTP %1").arg(status)
                  : QString::fromUtf8(curl_easy_strerror(code));
      break;
    }
    const auto pause =
        options_.retry * (1 << std::min(std::max(failures - 1, 0), 3));
    changed_.wait(&mutex_, static_cast<unsigned long>(pause.count()));
  }
  if (curl) curl_easy_cleanup(curl);
  if (stop.stop_requested()) return;
  qint64 size = 0;
  {
    const owl::core::MutexLocker lock(&mutex_);
    look_.refused = refused;
    look_.failed = !refused && !error.isEmpty();
    look_.whole = !refused && error.isEmpty();
    size = look_.size;
    changed_.wakeAll();
  }
  if (error.isEmpty()) {
    owl::core::applog::info(owl::core::applog::kWeb,
                            "stream: whole, {} bytes in {} ms", size,
                            clock.elapsed());
  } else {
    owl::core::applog::warning(owl::core::applog::kWeb, "stream: {} ({})",
                               error, url_.host());
  }
}

StreamDevice::StreamDevice(std::shared_ptr<StreamSource> stream,
                           QObject* parent)
    : QIODevice(parent), stream_(std::move(stream)) {}

void StreamDevice::hangUp() {
  gone_ = true;
  stream_->wake();
}

bool StreamDevice::open(OpenMode mode) {
  if (!stream_->ready(gone_)) return false;
  size_ = stream_->look(0).size;
  // Unbuffered: FFmpeg has its own, and QIODevice's would read ahead.
  return QIODevice::open(mode | QIODevice::Unbuffered);
}

qint64 StreamDevice::readData(char* data, qint64 most) {
  return stream_->read(pos(), data, most, gone_);
}

qint64 StreamDevice::writeData(const char* /*data*/, qint64 /*most*/) {
  return -1;
}

struct StreamSide::Easy {
  Easy() : curl(curl_easy_init()) {}
  ~Easy() {
    if (curl) curl_easy_cleanup(curl);
  }
  Easy(const Easy&) = delete;
  Easy& operator=(const Easy&) = delete;

  static size_t write(char* data, size_t size, size_t count, void* user) {
    auto* easy = static_cast<Easy*>(user);
    // A server that sends the whole video instead: no more than was asked.
    if (easy->bytes.size() >= easy->wanted) return 0;
    easy->bytes.append(data, static_cast<qsizetype>(size * count));
    return size * count;
  }
  static int report(void* user, curl_off_t /*total*/, curl_off_t /*now*/,
                    curl_off_t /*up_total*/, curl_off_t /*up_now*/) {
    return *static_cast<std::atomic<bool>*>(user) ? 1 : 0;
  }

  CURL* curl;
  QByteArray bytes;
  qint64 wanted = 0;
};

StreamSide::StreamSide(std::shared_ptr<StreamFetch> fetch)
    : fetch_(std::move(fetch)) {}

StreamSide::~StreamSide() = default;

qint64 StreamSide::read(qint64 at, char* to, qint64 most) {
  if (at >= size()) return 0;
  const qint64 there = fetch_->peek(at, to, most);
  if (there != 0) return there;
  if (gone_) return -1;
  if (!easy_) {
    curlcerts::init();
    easy_ = std::make_unique<Easy>();
  }
  CURL* curl = easy_->curl;
  const qint64 end = fetch_->missingTo(at, std::max(most, kSidePiece));
  if (!curl || end <= at) return fetch_->peek(at, to, most);
  easy_->bytes.clear();
  easy_->wanted = end - at;
  const QByteArray address = fetch_->url().toEncoded();
  const QByteArray range =
      QByteArray::number(at) + '-' + QByteArray::number(end - 1);
  curl_easy_setopt(curl, CURLOPT_URL, address.constData());
  curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
  curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
  curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
  curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
  curl_easy_setopt(curl, CURLOPT_USERAGENT, "MediaPlayer (libcurl)");
  curl_easy_setopt(curl, CURLOPT_RANGE, range.constData());
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, Easy::write);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, easy_.get());
  curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, Easy::report);
  curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &gone_);
  curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
  curlcerts::use(curl);
  const CURLcode code = curl_easy_perform(curl);
  long status = 0;  // NOLINT(google-runtime-int): libcurl's type.
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
  if (code != CURLE_OK || status != 206 || easy_->bytes.isEmpty() ||
      !fetch_->put(at, easy_->bytes)) {
    return -1;
  }
  return fetch_->peek(at, to, most);
}

}  // namespace owl::connection::web

#include "moc_streamfetch.cpp"  // IWYU pragma: keep
