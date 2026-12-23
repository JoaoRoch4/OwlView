// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QColor>
#include <QFile>
#include <QImage>
#include <QObject>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QSize>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "icons.h"
#include "resourceaddresses.h"

using owl::presentation::style::Icons;
using owl::presentation::style::paintedSvg;

/**
 * An icon in a theme's colours (the user, 2026-12-23: "faz a troca de cor dos
 * ícones agora"): the URL that names it, and the picture the engine's
 * provider draws from it.
 */
class IconsTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase();
  void theOwnColoursNeedNothing();
  void eachColourTakesItsPlace();
  void aPictureInTheThemesColours();
  void aPictureAllInInk();
  void whatIsNoFileStaysAsItIs();
  void aMissingFileIsNoPicture();

 private:
  /** What an Image with that source and sourceSize gets. */
  QImage drawn(const QUrl& url, QSize requested);

  const QColor blue_{0x21, 0xa1, 0xde};
  const QColor purple_{0x5b, 0x20, 0x67};
  QTemporaryDir folder_;
  QUrl icon_;
  QQmlEngine engine_;
  Icons* icons_ = nullptr;
};

void IconsTest::initTestCase() {
  // The left half blue, the right one purple but for its bottom, which is
  // clear; twice as wide as high.
  const QByteArray svg =
      "<svg width=\"20\" height=\"10\" viewBox=\"0 0 20 10\" "
      "xmlns=\"http://www.w3.org/2000/svg\">"
      "<path d=\"M0 0H10V10H0Z\" fill=\"#21A1DE\"/>"
      "<path d=\"M10 0H20V5H10Z\" fill=\"#5b2067\"/></svg>";
  QVERIFY(folder_.isValid());
  QFile file(folder_.filePath(QStringLiteral("two.svg")));
  QVERIFY(file.open(QIODevice::WriteOnly) && file.write(svg) == svg.size());
  icon_ = QUrl::fromLocalFile(file.fileName());
  icons_ = Icons::create(&engine_, nullptr);
}

QImage IconsTest::drawn(const QUrl& url, QSize requested) {
  auto* const provider = dynamic_cast<QQuickImageProvider*>(
      engine_.imageProvider(QStringLiteral(OWL_ICON_PROVIDER)));
  if (provider == nullptr) return {};
  QSize size;
  return provider->requestImage(url.path().sliced(1), &size, requested);
}

void IconsTest::theOwnColoursNeedNothing() {
  QCOMPARE(icons_->painted(icon_, blue_, purple_), icon_);
}

void IconsTest::eachColourTakesItsPlace() {
  // Either case; a theme may even swap the two.
  QCOMPARE(paintedSvg("a=\"#21a1de\" b=\"#5B2067\" c=\"#fff\" d=\"#5b20",
                      purple_, blue_),
           QByteArray("a=\"#5b2067\" b=\"#21a1de\" c=\"#fff\" d=\"#5b20"));
}

void IconsTest::aPictureInTheThemesColours() {
  const QUrl url =
      icons_->painted(icon_, QColor(200, 200, 200), QColor(90, 90, 90));
  QCOMPARE(url.scheme(), QStringLiteral("image"));
  const QImage image = drawn(url, QSize(40, 40));
  // Its shape kept in the square asked for.
  QCOMPARE(image.size(), QSize(40, 20));
  QCOMPARE(image.pixelColor(10, 10), QColor(200, 200, 200));
  QCOMPARE(image.pixelColor(30, 4), QColor(90, 90, 90));
  QCOMPARE(image.pixelColor(30, 16).alpha(), 0);
}

void IconsTest::aPictureAllInInk() {
  const QColor ink(9, 16, 43);
  const QImage image = drawn(icons_->inked(icon_, ink), QSize());
  QCOMPARE(image.size(), QSize(20, 10));
  QCOMPARE(image.pixelColor(5, 5), ink);
  QCOMPARE(image.pixelColor(15, 2), ink);
  QCOMPARE(image.pixelColor(15, 8).alpha(), 0);
}

void IconsTest::whatIsNoFileStaysAsItIs() {
  QCOMPARE(icons_->inked(QUrl(), Qt::white), QUrl());
  const QUrl web(QStringLiteral("https://a.test/x.svg"));
  QCOMPARE(icons_->painted(web, Qt::white, Qt::black), web);
}

void IconsTest::aMissingFileIsNoPicture() {
  const QUrl gone =
      QUrl::fromLocalFile(folder_.filePath(QStringLiteral("gone.svg")));
  QVERIFY(drawn(icons_->inked(gone, Qt::white), QSize(24, 24)).isNull());
}

QTEST_MAIN(IconsTest)
#include "tst_icons.moc"
