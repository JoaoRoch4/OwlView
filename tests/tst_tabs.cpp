// SPDX-License-Identifier: BSD-3-Clause

#include <QCoreApplication>
#include <QEvent>
#include <QSignalSpy>
#include <QStringList>
#include <QTest>

#include "tabs.h"

// No raw string literals in this file: moc 6.12 then finds no Q_OBJECT
// class (the link fails on its vtable).

namespace {

QStringList keysOf(const owl::presentation::ui::Tabs& tabs) {
  QStringList keys;
  for (const owl::presentation::ui::TabEntry& entry : tabs.entries())
    keys.append(entry.key);
  return keys;
}

}  // namespace

// Every tab bar's state and decision in one class (the user's request of
// 2026-11-23: "cria a classe mãe tabs para todas as abas"): which tab is
// open, what a tap does, which one Back comes back to. The bars only draw.
class TestTabs : public QObject {
  Q_OBJECT

 private slots:
  // The settings' sections, in the panel's order; the first one open.
  void theSettingsSections() {
    owl::presentation::ui::SettingsTabs tabs;
    QCOMPARE(keysOf(tabs),
             QStringList(
                 {QStringLiteral("playback"), QStringLiteral("files"),
                  QStringLiteral("downloads"), QStringLiteral("conversions"),
                  QStringLiteral("bridge"), QStringLiteral("language"),
                  QStringLiteral("appearance"), QStringLiteral("permissions"),
                  QStringLiteral("log"), QStringLiteral("credits")}));
    QCOMPARE(tabs.current(), QStringLiteral("playback"));
    QCOMPARE(tabs.currentIndex(), 0);
    QCOMPARE(tabs.first(), QStringLiteral("playback"));
    for (const owl::presentation::ui::TabEntry& entry : tabs.entries()) {
      QVERIFY2(!entry.title.isEmpty(), qPrintable(entry.key));
      QCOMPARE(entry.count, -1);
    }
  }

  // A tap on another tab opens it; on the one open, it says so instead
  // (its list goes back to the top).
  void aTapOpensOrReselects() {
    owl::presentation::ui::SettingsTabs tabs;
    QSignalSpy changed(&tabs, &owl::presentation::ui::Tabs::currentChanged);
    QSignalSpy reselected(&tabs, &owl::presentation::ui::Tabs::reselected);
    tabs.tap(QStringLiteral("appearance"));
    QCOMPARE(tabs.current(), QStringLiteral("appearance"));
    QCOMPARE(tabs.currentIndex(), 6);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(reselected.count(), 0);
    tabs.tap(QStringLiteral("appearance"));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(reselected.count(), 1);
    QCOMPARE(reselected.at(0).at(0).toString(), QStringLiteral("appearance"));
  }

  // A key it doesn't have changes nothing: Back's history may hold a tab
  // since left out.
  void anUnknownKeyIsIgnored() {
    owl::presentation::ui::SettingsTabs tabs;
    tabs.setCurrent(QStringLiteral("language"));
    QSignalSpy changed(&tabs, &owl::presentation::ui::Tabs::currentChanged);
    tabs.setCurrent(QStringLiteral("nowhere"));
    tabs.tap(QStringLiteral("nowhere"));
    QCOMPARE(tabs.current(), QStringLiteral("language"));
    QCOMPARE(changed.count(), 0);
  }

  // Without MediaCodec (Termux:X11) there are no conversions: the tab goes,
  // and if it was open, the first one opens.
  void noConversionsNoTab() {
    owl::presentation::ui::SettingsTabs tabs;
    tabs.setCurrent(QStringLiteral("conversions"));
    QSignalSpy entries(&tabs, &owl::presentation::ui::Tabs::entriesChanged);
    tabs.setConversions(false);
    QCOMPARE(entries.count(), 1);
    QVERIFY(!keysOf(tabs).contains(QStringLiteral("conversions")));
    QCOMPARE(tabs.current(), QStringLiteral("playback"));
    tabs.setCurrent(QStringLiteral("bridge"));
    QCOMPARE(tabs.currentIndex(), 3);
    tabs.setConversions(true);
    // The open tab stays open; only its index moves.
    QCOMPARE(tabs.current(), QStringLiteral("bridge"));
    QCOMPARE(tabs.currentIndex(), 4);
  }

  // The file browser's tabs, as icons: the files, the downloads and the
  // conversions, the last two counting what is under way (no count: -1).
  void theFileBrowserTabs() {
    owl::presentation::ui::FileTabs tabs;
    QCOMPARE(keysOf(tabs),
             QStringList({QStringLiteral("files"), QStringLiteral("downloads"),
                          QStringLiteral("conversions")}));
    QCOMPARE(tabs.entries().at(0).icon, QStringLiteral("folder_closed"));
    QCOMPARE(tabs.entries().at(1).icon, QStringLiteral("download"));
    QCOMPARE(tabs.entries().at(2).icon, QStringLiteral("shrink"));
    QCOMPARE(tabs.entries().at(1).count, -1);
    tabs.setCurrent(QStringLiteral("downloads"));
    QSignalSpy entries(&tabs, &owl::presentation::ui::Tabs::entriesChanged);
    tabs.setDownloadCount(2);
    tabs.setConversionCount(1);
    QCOMPARE(entries.count(), 2);
    QCOMPARE(tabs.entries().at(1).count, 2);
    QCOMPARE(tabs.entries().at(2).count, 1);
    tabs.setDownloadCount(2);
    QCOMPARE(entries.count(), 2);
    tabs.setDownloadCount(0);
    QCOMPARE(tabs.entries().at(1).count, -1);
    // A count moving keeps the open tab.
    QCOMPARE(tabs.current(), QStringLiteral("downloads"));
    tabs.setConversions(false);
    QCOMPARE(keysOf(tabs).size(), 2);
    QCOMPARE(tabs.current(), QStringLiteral("downloads"));
  }

  // Home's tabs: For you first, where Back comes back to.
  void theHomeTabs() {
    owl::presentation::ui::HomeTabs tabs;
    QCOMPARE(keysOf(tabs),
             QStringList({QStringLiteral("foryou"), QStringLiteral("folders"),
                          QStringLiteral("playlists")}));
    QCOMPARE(tabs.first(), QStringLiteral("foryou"));
    QCOMPARE(tabs.current(), QStringLiteral("foryou"));
    QCOMPARE(tabs.entries().at(0).icon, QStringLiteral("house"));
    QCOMPARE(tabs.entries().at(2).icon, QStringLiteral("playlist"));
  }

  // A language switch: the titles again (C++'s tr() is read once).
  void theTitlesFollowTheLanguage() {
    owl::presentation::ui::SettingsTabs tabs;
    QSignalSpy entries(&tabs, &owl::presentation::ui::Tabs::entriesChanged);
    QEvent change(QEvent::LanguageChange);
    QCoreApplication::sendEvent(QCoreApplication::instance(), &change);
    QCOMPARE(entries.count(), 1);
    QCOMPARE(tabs.current(), QStringLiteral("playback"));
  }
};

QTEST_MAIN(TestTabs)
#include "tst_tabs.moc"
