// SPDX-License-Identifier: BSD-3-Clause

#include <QColor>
#include <QDirIterator>
#include <QFile>
#include <QMetaObject>
#include <QPointF>
#include <QQuickItem>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QUrl>
#include <QVariant>

#include "preferences.h"
#include "uiharness.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

// A character the UI shouldn't write as text: an emoji or a symbol (✕, ▶,
// ⏸, ↺, ✓, ≡, 🌐…), past the Latin ranges. The minus sign of "−10 s" is
// text.
bool isSymbol(char32_t c) {
  if (c < 0x2000 || c == U'−') return false;
  const QChar::Category category = QChar::category(c);
  return category == QChar::Symbol_Other || category == QChar::Symbol_Math ||
         category == QChar::Symbol_Modifier || c >= 0x1F000;
}

// The SVGs that took the emoji's places (qml/ui/icons).
const QStringList kIcons{
    QStringLiteral("check"),       QStringLiteral("plus"),
    QStringLiteral("rotate-ccw"),  QStringLiteral("pause"),
    QStringLiteral("play"),        QStringLiteral("history"),
    QStringLiteral("globe"),       QStringLiteral("smartphone"),
    QStringLiteral("drag-handle"), QStringLiteral("x")};

}  // namespace

// The UI draws its icons as SVGs, never an emoji or a symbol as text (the
// user's request of 2026-11-24: "identifica todos os emojis usados na UI e
// os substitui por SVG", "pra deixar o app bem mais limpo e elegante").
class TestUiIcons : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  void init() {
    QSettings settings;
    settings.clear();
    settings.sync();
  }

  // Every string the app's QML writes (its three modules, as built into
  // the resources), comments aside: no emoji, no symbol.
  void noEmojiInTheQml() {
    static const QRegularExpression kLiteral(
        QStringLiteral("\"((?:[^\"\\\\]|\\\\.)*)\""));
    QStringList found;
    int files = 0;
    QDirIterator it(QStringLiteral(":/"), {QStringLiteral("*.qml")},
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
      const QString path = it.next();
      if (!path.contains(QStringLiteral("/Ui/")) &&
          !path.contains(QStringLiteral("/MediaControls/")) &&
          !path.contains(QStringLiteral("/Config/"))) {
        continue;
      }
      QFile file(path);
      QVERIFY(file.open(QIODevice::ReadOnly));
      ++files;
      const QStringList lines = QString::fromUtf8(file.readAll()).split('\n');
      for (qsizetype i = 0; i < lines.size(); ++i) {
        QString code = lines.at(i).trimmed();
        if (code.startsWith(QStringLiteral("//"))) continue;
        code = code.section(QStringLiteral(" //"), 0, 0);
        auto literals = kLiteral.globalMatch(code);
        while (literals.hasNext()) {
          const QString text = literals.next().captured(1);
          for (char32_t c : text.toUcs4()) {
            if (isSymbol(c)) {
              found.append(
                  QStringLiteral("%1:%2: %3").arg(path).arg(i + 1).arg(code));
              break;
            }
          }
        }
      }
    }
    QVERIFY2(files > 50, qPrintable(QString::number(files)));
    QVERIFY2(found.isEmpty(), qPrintable(found.join('\n')));
  }

  // Each SVG is in the module: a list line's button loads it.
  void theIconsAreInTheModule() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* line =
        ui.load(QStringLiteral("Ui"), QStringLiteral("MediaLine"),
                {{QStringLiteral("label"), QStringLiteral("clip.mp4")},
                 {QStringLiteral("actionIcon"), QStringLiteral("x")}});
    QVERIFY(line);
    QQuickItem* action = ui.find(QStringLiteral("tileAction"));
    QVERIFY(action && action->isVisible());
    for (const QString& name : kIcons) {
      line->setProperty("actionIcon", name);
      QCOMPARE(action->property("icon").toString(), name);
      // The Icon, and its Image (Ready: 1).
      QQuickItem* icon = action->childItems().value(0);
      QVERIFY(icon);
      QQuickItem* image = icon->childItems().value(0);
      QVERIFY(image);
      QVERIFY2(image->property("source").toUrl().toString().endsWith(
                   QStringLiteral("icons/") + name + QStringLiteral(".svg")),
               qPrintable(name));
      QTRY_COMPARE_WITH_TIMEOUT(image->property("status").toInt(), 1, 3000);
    }
    line->setProperty("actionIcon", QString());
    QVERIFY(!action->isVisible());
  }

  // A tap in the middle of the video pauses or plays it: the badge shows
  // the SVG, white over the video, where it wrote "❚❚" or "▶"; text (a
  // seek's "+10s") takes its place again.
  void theBadgeShowsTheIcon() {
    owl::core::Preferences prefs(nullptr);
    UiHarness ui;
    QQuickItem* gestures =
        ui.load(QStringLiteral("Ui"), QStringLiteral("VideoGestures"), {});
    QVERIFY(gestures);
    QVERIFY(QMetaObject::invokeMethod(gestures, "showIcon",
                                      Q_ARG(QString, QStringLiteral("pause"))));
    QQuickItem* icon = ui.find(QStringLiteral("badgeIcon"));
    QVERIFY(icon);
    QTRY_VERIFY(icon->isVisible());
    QVERIFY(icon->property("source").toUrl().toString().endsWith(
        QStringLiteral("icons/pause.svg")));
    // White in both themes, over its dark copy; no pill behind it, and in
    // the middle of the video.
    const auto tint = [icon](int child) {
      return icon->childItems().at(child)->property("tint").value<QColor>();
    };
    QCOMPARE(icon->childItems().size(), 2);
    QVERIFY(tint(0).alpha() > 0);
    QCOMPARE(tint(1).alpha(), 0);
    prefs.setTheme(owl::core::Preferences::Light);
    QCOMPARE(tint(1).alpha(), 0);
    QCOMPARE(icon->parentItem()->property("color").value<QColor>().alpha(), 0);
    const qreal middle =
        icon->mapToItem(gestures, QPointF(0, icon->height() / 2)).y();
    QVERIFY(qAbs(middle - gestures->height() / 2) <= 2);
    ui.shot(QStringLiteral("badge"));
    QVERIFY(QMetaObject::invokeMethod(gestures, "showBadge",
                                      Q_ARG(QString, QStringLiteral("+10s")),
                                      Q_ARG(bool, false)));
    QTRY_VERIFY(!icon->isVisible());
  }
};

QTEST_MAIN(TestUiIcons)
#include "tst_ui_icons.moc"
