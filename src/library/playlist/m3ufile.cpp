// SPDX-License-Identifier: BSD-3-Clause

#include "m3ufile.h"

#include <QDir>
#include <QFileInfo>
#include <QList>
#include <QRegularExpression>
#include <QString>

#include "mediaentry.h"

namespace owl::library::playlist::m3u {

namespace {

/** A location that names its scheme (https://, content://, file:///). */
bool hasScheme(const QString& location) {
  static const QRegularExpression kScheme(
      QStringLiteral("^[A-Za-z][A-Za-z0-9+.-]*://"));
  return kScheme.match(location).hasMatch();
}

/**
 * What a location line names, read from base; empty when it can't be
 * resolved (a relative path under a content:// file).
 */
QUrl locationOf(const QString& line, const QUrl& base) {
  if (hasScheme(line)) return QUrl(line);
  if (line.startsWith(u'/')) return QUrl::fromLocalFile(line);
  if (!base.isLocalFile()) return {};
  const QString folder = QFileInfo(base.toLocalFile()).absolutePath();
  return QUrl::fromLocalFile(QDir::cleanPath(QDir(folder).filePath(line)));
}

/**
 * An item's length and title, from its EXTINF line. That line is
 * `#EXTINF:<seconds>[ attributes],<title>`: the seconds before the first
 * space or comma, the title after the first comma outside quotes (an
 * attribute's value may hold one: tvg-name="a,b").
 */
void readExtinf(const QString& value, Item& item) {
  qsizetype comma = -1;
  bool quoted = false;
  for (qsizetype i = 0; i < value.size(); ++i) {
    if (value[i] == u'"') {
      quoted = !quoted;
    } else if (value[i] == u',' && !quoted) {
      comma = i;
      break;
    }
  }
  const QString head = comma < 0 ? value : value.left(comma);
  bool number = false;
  const double seconds = head.section(u' ', 0, 0).toDouble(&number);
  item.duration_ms = number && seconds >= 0 ? qRound64(seconds * 1000) : -1;
  item.title = comma < 0 ? QString() : value.mid(comma + 1).trimmed();
}

}  // namespace

QByteArray write(const Playlist& playlist) {
  QByteArray out("#EXTM3U\n");
  if (!playlist.name.isEmpty()) {
    out += "#PLAYLIST:" + playlist.name.simplified().toUtf8() + '\n';
  }
  for (const Item& item : playlist.items) {
    const qint64 seconds =
        item.duration_ms < 0
            ? -1
            : qRound64(static_cast<double>(item.duration_ms) / 1000.0);
    // simplified(): a line break in a title would end the line early.
    const QString title =
        item.title.isEmpty()
            ? owl::library::database::sources::nameOf(item.location)
            : item.title.simplified();
    out +=
        "#EXTINF:" + QByteArray::number(seconds) + ',' + title.toUtf8() + '\n';
    out += (item.location.isLocalFile()
                ? item.location.toLocalFile().toUtf8()
                : item.location.toString(QUrl::FullyEncoded).toUtf8()) +
           '\n';
  }
  return out;
}

Parsed parse(const QByteArray& bytes, const QUrl& base) {
  Parsed parsed;
  QByteArray text = bytes;
  if (text.startsWith("\xEF\xBB\xBF")) text.remove(0, 3);
  Item pending;
  for (const QByteArray& raw : text.split('\n')) {
    const QString line = QString::fromUtf8(raw).trimmed();  // "\r" too.
    if (line.isEmpty()) continue;
    if (line.startsWith(QLatin1String("#EXT-X-"))) {
      parsed.error = ParseError::kStream;
      parsed.playlist.items.clear();
      return parsed;
    }
    if (line.startsWith(QLatin1String("#EXTINF:"))) {
      readExtinf(line.mid(8), pending);
    } else if (line.startsWith(QLatin1String("#PLAYLIST:"))) {
      parsed.playlist.name = line.mid(10).trimmed();
    } else if (!line.startsWith(u'#')) {
      pending.location = locationOf(line, base);
      if (!pending.location.isEmpty()) parsed.playlist.items.append(pending);
      pending = Item();
    }
  }
  if (parsed.playlist.name.isEmpty()) {
    parsed.playlist.name =
        QFileInfo(owl::library::database::sources::nameOf(base))
            .completeBaseName();
  }
  if (parsed.playlist.items.isEmpty()) parsed.error = ParseError::kEmpty;
  return parsed;
}

}  // namespace owl::library::playlist::m3u
