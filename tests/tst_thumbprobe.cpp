// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>
#include <QUrl>

#include "thumbprobe.h"

// Which sources ThumbService probes in the background (want()): the
// phone's log of 2026-11-18 had probes of https://api-cdn.rule34.xxx take
// 33 s each (MediaMetadataRetriever over the network, without the Referer
// the host asks), 20 of them queued, while the frames on screen waited.
class TestThumbProbe : public QObject {
  Q_OBJECT

 private slots:
  void filesAndDocumentsAreProbed() {
    QVERIFY(owl::media::thumbs::thumbprobe::readsLocally(
        QUrl(QStringLiteral("file:///storage/emulated/0/Movies/a.mp4"))));
    QVERIFY(owl::media::thumbs::thumbprobe::readsLocally(QUrl(QStringLiteral(
        "content://com.android.externalstorage.documents/document/x"))));
  }

  void theNetworkIsNot() {
    QVERIFY(!owl::media::thumbs::thumbprobe::readsLocally(
        QUrl(QStringLiteral("https://api-cdn.rule34.xxx/images/1/a.mp4"))));
    QVERIFY(!owl::media::thumbs::thumbprobe::readsLocally(
        QUrl(QStringLiteral("http://example.test/v.mp4"))));
  }
};

QTEST_MAIN(TestThumbProbe)
#include "tst_thumbprobe.moc"
