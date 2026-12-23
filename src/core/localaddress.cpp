// SPDX-License-Identifier: BSD-3-Clause

#include "localaddress.h"

#include <QLatin1Char>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <string_view>

namespace owl::core {

namespace {

// Past the ports that need a permission, short of the last.
constexpr int kFirstPort = 10000;
constexpr int kLastPort = 59999;

/** From first to last, by the system's secure source. */
int draw(int first, int last) {
  return QRandomGenerator::system()->bounded(first, last + 1);
}

}  // namespace

QString LocalAddress::text() const {
  return host + QLatin1Char(':') + QString::number(port);
}

LocalAddress LocalAddress::parse(const QString& text) {
  static const QRegularExpression kForm(QStringLiteral(
      "^(127(?:\\.(?:25[0-5]|2[0-4]\\d|1?\\d?\\d)){3}):(\\d{1,5})$"));
  const QRegularExpressionMatch match = kForm.match(text);
  const int port = match.captured(2).toInt();
  if (!match.hasMatch() || port < 1 || port > 65535) return {};
  return {match.captured(1), static_cast<quint16>(port)};
}

LocalAddress LocalAddress::draw() {
  return {QStringLiteral("127.%1.%2.%3")
              .arg(core::draw(1, 254))
              .arg(core::draw(1, 254))
              .arg(core::draw(1, 254)),
          static_cast<quint16>(core::draw(kFirstPort, kLastPort))};
}

QString drawSecret() {
  constexpr std::string_view kAlphabet =
      "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
  constexpr int kLength = 24;
  QString secret;
  secret.reserve(kLength);
  for (int i = 0; i < kLength; ++i) {
    secret.append(QLatin1Char(kAlphabet[static_cast<std::size_t>(
        draw(0, static_cast<int>(kAlphabet.size()) - 1))]));
  }
  return secret;
}

}  // namespace owl::core
