// SPDX-License-Identifier: BSD-3-Clause

#ifndef TABS_H
#define TABS_H

#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>

class QEvent;

namespace owl::presentation::ui {

/**
 * One tab of a bar: its key (what Tabs::current holds), its title (tr()'s,
 * in the language in use), its icon (empty for none) and its count (-1 for
 * none). The icon is the name in `icons/<icon>.svg`.
 */
struct TabEntry {
  Q_GADGET
  QML_VALUE_TYPE(tabEntry)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString key MEMBER key FINAL)
  Q_PROPERTY(QString title MEMBER title FINAL)
  Q_PROPERTY(QString icon MEMBER icon FINAL)
  Q_PROPERTY(int count MEMBER count FINAL)

 public:
  QString key;
  QString title;
  QString icon;
  int count = -1;

  friend bool operator==(const TabEntry&, const TabEntry&) = default;
};

/**
 * Every tab bar's state and decision (the user's request of 2026-11-23:
 * "cria a classe mãe tabs para todas as abas"; the design canvas's "Tabs"
 * artboard, https://claude.ai/artifact/DNCjt3whAMbhijz7EWqdQn): which tab is
 * open, what a tap does (another tab opens; the one open says reselected,
 * and its list goes back to the top), the one Back comes back to (first).
 * No bar keeps its tab of its own: it draws entries and passes taps on. A
 * kind only says its tabs (entriesNow()), and calls refresh() when they
 * change; the titles come again on a language switch.
 */
class Tabs : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Tabs is abstract: use SettingsTabs…")
  Q_PROPERTY(
      QString current READ current WRITE setCurrent NOTIFY currentChanged FINAL)
  /**
   * current's place in entries (it moves when a tab before it comes or
   * goes).
   */
  Q_PROPERTY(
      int currentIndex READ currentIndex NOTIFY currentIndexChanged FINAL)
  Q_PROPERTY(QList<owl::presentation::ui::TabEntry> entries READ entries NOTIFY
                 entriesChanged FINAL)
  /** The tab at the start, where Back comes back to. */
  Q_PROPERTY(QString first READ first NOTIFY entriesChanged FINAL)

 public:
  explicit Tabs(QObject* parent = nullptr);
  ~Tabs() override;

  QString current() const { return current_; }
  /**
   * Opens key's tab; a key it doesn't have changes nothing. A kind with
   * more to do when a tab opens (MediaLists) does it here.
   */
  virtual void setCurrent(const QString& key);
  int currentIndex() const { return indexOf(current_); }
  QList<TabEntry> entries() const { return entries_; }
  QString first() const;

  /** A finger on key's tab: another one opens, the one open is reselected. */
  Q_INVOKABLE void tap(const QString& key);

 signals:
  void currentChanged();
  void currentIndexChanged();
  void entriesChanged();
  /** A tap on the tab already open. */
  void reselected(const QString& key);

 protected:
  /** The tabs as they are now, titles in the language in use. */
  virtual QList<TabEntry> entriesNow() const = 0;
  /** What refresh() does when the open tab is no longer among the entries. */
  enum class Missing {
    /** The first one opens. */
    First,
    /** It stays: the kind moves it itself (MediaLists, after a close). */
    Keep,
  };
  virtual Missing whenMissing() const { return Missing::First; }
  /**
   * Reads entriesNow() again (call it at the end of a kind's constructor
   * too: a constructor can't reach it): the open tab stays, or, if it
   * went, as whenMissing() says.
   */
  void refresh();
  /**
   * key as the open tab, unchecked (a kind whose entries come later, or
   * that moves its tab itself).
   */
  void adopt(const QString& key);
  int indexOf(const QString& key) const;

  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  QList<TabEntry> entries_;
  QString current_;
};

/**
 * The settings window's sections (SettingsPanel): Playback, Files,
 * Downloads, Conversions (only with MediaCodec), Image Board Helper,
 * Language, Appearance, Permissions.
 */
class SettingsTabs : public owl::presentation::ui::Tabs {
  Q_OBJECT
  QML_ELEMENT
  /** ReduceManager::available: false leaves Conversions out. */
  Q_PROPERTY(bool conversions READ conversions WRITE setConversions NOTIFY
                 conversionsChanged FINAL)

 public:
  explicit SettingsTabs(QObject* parent = nullptr);

  bool conversions() const { return conversions_; }
  void setConversions(bool conversions);

 signals:
  void conversionsChanged();

 protected:
  QList<TabEntry> entriesNow() const override;

 private:
  bool conversions_ = true;
};

/**
 * The file browser's tabs (FileBrowserPanel's header, IconTabs): the files,
 * the downloads and the conversions (only with MediaCodec), the last two
 * counting what is under way (DownloadManager's and ReduceManager's
 * active).
 */
class FileTabs : public owl::presentation::ui::Tabs {
  Q_OBJECT
  QML_ELEMENT
  /** ReduceManager::available: false leaves Conversions out. */
  Q_PROPERTY(bool conversions READ conversions WRITE setConversions NOTIFY
                 countsChanged FINAL)
  Q_PROPERTY(int downloadCount READ downloadCount WRITE setDownloadCount NOTIFY
                 countsChanged FINAL)
  Q_PROPERTY(int conversionCount READ conversionCount WRITE setConversionCount
                 NOTIFY countsChanged FINAL)

 public:
  explicit FileTabs(QObject* parent = nullptr);

  bool conversions() const { return conversions_; }
  void setConversions(bool conversions);
  int downloadCount() const { return download_count_; }
  void setDownloadCount(int count);
  int conversionCount() const { return conversion_count_; }
  void setConversionCount(int count);

 signals:
  void countsChanged();

 protected:
  QList<TabEntry> entriesNow() const override;

 private:
  bool conversions_ = true;
  int download_count_ = 0;
  int conversion_count_ = 0;
};

/**
 * Home's tabs (HomeScreen; the rail's first three lines): For you,
 * Folders, Playlists. For you is where Back comes back to.
 */
class HomeTabs : public owl::presentation::ui::Tabs {
  Q_OBJECT
  QML_ELEMENT

 public:
  explicit HomeTabs(QObject* parent = nullptr);

 protected:
  QList<TabEntry> entriesNow() const override;
};

}  // namespace owl::presentation::ui

#endif  // TABS_H
