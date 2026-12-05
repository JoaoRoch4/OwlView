// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>
#include <QUrl>

#include "linkprompt.h"

// A link another app opens asks first whether to watch or download it
// (AutorTodo, 2026-11-28: "quando abrir um link abre um modal perguntando se
// é pra baixar ou assistir com exceção do IBH"): only a web link, and never
// one the Image Board Helper sent, which says itself what it wants.
class TestLinkPrompt : public QObject {
  Q_OBJECT

 private slots:
  // A web link from a browser asks.
  void aWebLinkAsks() {
    QVERIFY(owl::connection::link::linkprompt::asks(
        QUrl(QStringLiteral("https://example.com/clip.mp4")), false));
    QVERIFY(owl::connection::link::linkprompt::asks(
        QUrl(QStringLiteral("http://example.com/a.webm")), false));
    QVERIFY(owl::connection::link::linkprompt::asks(
        QUrl(QStringLiteral("HTTPS://example.com/a")), false));
  }

  // The Image Board Helper's links (EXTRA_MODE) play or download as it
  // says.
  void theScriptsLinksDoNotAsk() {
    QVERIFY(!owl::connection::link::linkprompt::asks(
        QUrl(QStringLiteral("https://example.com/clip.mp4")), true));
  }

  // A file, a content:// grant, a stream that is no web page: they play.
  void aFileDoesNotAsk() {
    QVERIFY(!owl::connection::link::linkprompt::asks(
        QUrl::fromLocalFile(QStringLiteral("/m/a.mp4")), false));
    QVERIFY(!owl::connection::link::linkprompt::asks(
        QUrl(QStringLiteral("content://media/external/video/media/7")), false));
    QVERIFY(!owl::connection::link::linkprompt::asks(
        QUrl(QStringLiteral("rtsp://cam.local/live")), false));
    QVERIFY(!owl::connection::link::linkprompt::asks(QUrl(), false));
  }
};

QTEST_GUILESS_MAIN(TestLinkPrompt)
#include "tst_linkprompt.moc"
