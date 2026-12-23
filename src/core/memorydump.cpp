// SPDX-License-Identifier: BSD-3-Clause

#include "memorydump.h"

#include <owl/serial/serial.h>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStringList>
#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <sstream>
#include <system_error>

#include "pathaddresses.h"

namespace owl::core::memorydump {

namespace {

/** A figure of a region's block, and where it goes. */
struct Field {
  std::string_view name;
  std::uint64_t Region::* member;
};

/** The figures kept; the others (KernelPageSize, VmFlags…) are skipped. */
constexpr std::array kFields{
    Field{"Size", &Region::size_kb},
    Field{"Rss", &Region::rss_kb},
    Field{"Pss", &Region::pss_kb},
    Field{"Private_Dirty", &Region::private_dirty_kb},
    Field{"Swap", &Region::swap_kb},
};

std::string_view trimmed(std::string_view text) {
  const auto first = text.find_first_not_of(" \t");
  if (first == std::string_view::npos) return {};
  const auto last = text.find_last_not_of(" \t\r");
  return text.substr(first, last - first + 1);
}

/** The next word of text from at, at moved past it. */
std::string_view word(std::string_view text, std::size_t& at) {
  const auto begin = text.find_first_not_of(' ', at);
  if (begin == std::string_view::npos) {
    at = text.size();
    return {};
  }
  const auto end = std::min(text.find(' ', begin), text.size());
  at = end;
  return text.substr(begin, end - begin);
}

template <class T>
bool number(std::string_view text, T& out, int base = 10) {
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), out, base);
  return error == std::errc() && end == text.data() + text.size();
}

/** A region's first line (`start-end perms offset dev inode [path]`). */
bool header(std::string_view line, Region& region) {
  std::size_t at = 0;
  const std::string_view range = word(line, at);
  const auto dash = range.find('-');
  if (dash == std::string_view::npos ||
      !number(range.substr(0, dash), region.start, 16) ||
      !number(range.substr(dash + 1), region.end, 16)) {
    return false;
  }
  const std::string_view perms = word(line, at);
  if (perms.size() != 4) return false;
  region.perms = std::string(perms);
  // The offset, the device and the inode; the path is the rest (it may
  // hold spaces).
  for (int i = 0; i < 3; ++i) {
    if (word(line, at).empty()) return false;
  }
  region.path = std::string(trimmed(line.substr(at)));
  return true;
}

/** A figure line (`Rss:  512 kB`) into region, when it is one kept. */
void figure(std::string_view line, Region& region) {
  const auto colon = line.find(':');
  if (colon == std::string_view::npos) return;
  const auto field =
      std::ranges::find(kFields, line.substr(0, colon), &Field::name);
  if (field == kFields.end()) return;
  std::string_view value = trimmed(line.substr(colon + 1));
  if (value.ends_with("kB")) value = trimmed(value.substr(0, value.size() - 2));
  std::uint64_t kb = 0;
  if (number(value, kb)) region.*field->member = kb;
}

/** reason as a file name's part: letters, digits, `-` and `_` only. */
QString safe(const std::string& reason) {
  QString out = QString::fromStdString(reason);
  for (QChar& c : out) {
    if (!c.isLetterOrNumber() && c != u'-' && c != u'_') c = u'_';
  }
  return out;
}

}  // namespace

std::vector<Region> parseSmaps(std::string_view text) {
  std::vector<Region> regions;
  while (!text.empty()) {
    const auto end = std::min(text.find('\n'), text.size());
    const std::string_view line = text.substr(0, end);
    text.remove_prefix(std::min(end + 1, text.size()));
    Region region;
    if (header(line, region)) {
      regions.push_back(std::move(region));
    } else if (!regions.empty()) {
      figure(line, regions.back());
    }
  }
  return regions;
}

Dump take(std::string reason) {
  Dump dump;
  dump.taken_ms = QDateTime::currentMSecsSinceEpoch();
  dump.reason = std::move(reason);
  std::ifstream file(OWL_PROC_SMAPS);
  std::ostringstream text;
  text << file.rdbuf();
  dump.regions = parseSmaps(text.view());
  for (const Region& region : dump.regions) dump.rss_kb += region.rss_kb;
  return dump;
}

std::vector<std::pair<std::string, std::uint64_t>> topByRss(const Dump& dump,
                                                            int n) {
  std::map<std::string, std::uint64_t> by_path;
  for (const Region& region : dump.regions) {
    by_path[region.path.empty() ? std::string("[anon]") : region.path] +=
        region.rss_kb;
  }
  std::vector<std::pair<std::string, std::uint64_t>> top(by_path.begin(),
                                                         by_path.end());
  std::ranges::sort(top, std::greater{},
                    &std::pair<std::string, std::uint64_t>::second);
  if (std::cmp_less(n, top.size())) top.resize(static_cast<std::size_t>(n));
  return top;
}

QString fileName(const Dump& dump) {
  return QDateTime::fromMSecsSinceEpoch(dump.taken_ms)
             .toString(QStringLiteral("yyyyMMdd-HHmmss-zzz")) +
         u'-' + safe(dump.reason) + QStringLiteral(".bin");
}

QString save(const QString& folder, const Dump& dump) {
  QDir dir(folder);
  if (!dir.mkpath(QStringLiteral("."))) return {};
  const QString path = dir.filePath(fileName(dump));
  if (!owl::serial::save(QFile::encodeName(path).toStdString(), dump)) {
    return {};
  }
  // The names sort by time: the first ones are the oldest.
  const QStringList files =
      dir.entryList({QStringLiteral("*.bin")}, QDir::Files, QDir::Name);
  for (qsizetype i = 0; i < files.size() - kKept; ++i) {
    dir.remove(files.at(i));
  }
  return path;
}

}  // namespace owl::core::memorydump
