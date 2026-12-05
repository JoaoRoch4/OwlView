// SPDX-License-Identifier: BSD-3-Clause

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QList>
#include <QTest>

#include "gifxmp.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).
namespace {

QByteArray fixture(const char* name) {
  QFile file(QStringLiteral(TESTS_DATA_DIR "/tags/") + QLatin1String(name));
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

const QByteArray kPacket =
    "<?xpacket begin=\"\" id=\"W5M0MpCehiHzreSzNTczkc9d\"?>"
    "<x:xmpmeta xmlns:x=\"adobe:ns:meta/\"><rdf:RDF xmlns:rdf=\"http://"
    "www.w3.org/1999/02/22-rdf-syntax-ns#\"/></x:xmpmeta>"
    "<?xpacket end=\"w\"?>";

QList<QImage> framesOf(QByteArray gif) {
  QBuffer buffer(&gif);
  buffer.open(QIODevice::ReadOnly);
  QImageReader reader(&buffer, "gif");
  QList<QImage> frames;
  for (QImage frame = reader.read(); !frame.isNull(); frame = reader.read()) {
    frames.append(frame);
  }
  return frames;
}

}  // namespace

class TestGifXmp : public QObject {
  Q_OBJECT

 private slots:
  void roundTrip() {
    const QByteArray tagged =
        owl::library::post::gifWithXmp(fixture("sample.gif"), kPacket);
    QVERIFY(!tagged.isEmpty());
    QVERIFY(tagged.endsWith(char(0x3B)));
    QCOMPARE(owl::library::post::gifXmp(tagged),
             std::optional<QByteArray>(kPacket));
    QVERIFY(!owl::library::post::gifXmp(fixture("sample.gif")).has_value());
  }

  // The frames a GIF reader sees are the same, two of them.
  void framesUntouched() {
    const QByteArray gif = fixture("sample.gif");
    const QList<QImage> before = framesOf(gif);
    QCOMPARE(before.size(), 2);
    QCOMPARE(framesOf(owl::library::post::gifWithXmp(gif, kPacket)), before);
  }

  // Written twice, one extension, the second packet.
  void replacesAnOldPacket() {
    const QByteArray second = QByteArray(kPacket).replace("w\"?>", "r\"?>");
    const QByteArray twice = owl::library::post::gifWithXmp(
        owl::library::post::gifWithXmp(fixture("sample.gif"), kPacket), second);
    QCOMPARE(twice.count("XMP DataXMP"), qsizetype{1});
    QCOMPARE(owl::library::post::gifXmp(twice),
             std::optional<QByteArray>(second));
  }

  void notAGif() {
    QVERIFY(owl::library::post::gifWithXmp(fixture("sample.png"), kPacket)
                .isEmpty());
    QVERIFY(owl::library::post::gifWithXmp("GIF89a", kPacket).isEmpty());
  }
};

QTEST_MAIN(TestGifXmp)
#include "tst_gifxmp.moc"
