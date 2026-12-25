// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPACCESS_H
#define APPACCESS_H

#include <owl/async/errand.h>
#include <qqmlregistration.h>

#include <QList>
#include <QObject>
#include <QString>

namespace owl::android::app {

/**
 * One of Android's accesses the app may hold, as the settings panel lists it.
 */
struct AccessItem {
  Q_GADGET
  QML_VALUE_TYPE(accessItem)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString key MEMBER key FINAL)
  Q_PROPERTY(QString title MEMBER title FINAL)
  Q_PROPERTY(QString detail MEMBER detail FINAL)
  Q_PROPERTY(bool granted MEMBER granted FINAL)

 public:
  QString key;    /**< What request() takes ("media", "manageMedia"…). */
  QString title;  /**< "Videos, music and pictures". */
  QString detail; /**< What it is for. */
  bool granted = false;

  bool operator==(const AccessItem&) const = default;
};

/**
 * The Android accesses the app asks for (the user's requests of 2026-11-16),
 * for the settings panel's Permissions section: the gallery's permissions
 * and Shizuku's, asked in the app; the phone's own ADB, paired with by a
 * notification (AdbPairReceiver.kt); battery optimization off (Android's own
 * question) and background activity not restricted (the app's page in
 * Android's Settings), both also asked at every start while off
 * (AppAccess.kt); "All files access", media management,
 * modifying system settings, usage access, drawing over other apps,
 * picture-in-picture and Wi-Fi control, which Android only grants on its own
 * Settings screens, opened by request(). Off Android every one is granted.
 *
 * Since 2026-12-23 also bubbles, live updates (the progress notifications as
 * live alerts), nearby devices and external storage with USB drives, which is
 * "All files access" under the name a card's owner looks for. The user:
 * "Pede a permissao no menu de permissões", so these are asked only here,
 * never at start.
 *
 * Their state is asked only while the Permissions screen is up (watched):
 * as it opens and each time the app comes back to it. Never on the GUI
 * thread, which until 0.1.120 waited for all eleven answers, each from
 * another process, every time the app came back (the user, 2026-12-23:
 * "essas chamadas de JNI elas dão uma travada"). ADB's and Shizuku's are
 * asked apart, each on its own: one connects, the other's service may be
 * frozen, and only their own rows wait for them.
 */
class AppAccess : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QList<owl::android::app::AccessItem> items READ items NOTIFY
                 itemsChanged FINAL)
  /** The Permissions screen is up: the states are read, and kept fresh. */
  Q_PROPERTY(
      bool watched READ watched WRITE setWatched NOTIFY watchedChanged FINAL)

 public:
  /** Whether Android grants the access named key; it may take its time. */
  using Reader = bool (*)(const char* key);

  /** Has Android ask the user for the access named key. */
  using Asker = void (*)(const QString& key);

  explicit AppAccess(QObject* parent = nullptr);
  /** reader and asker stand in for Android (the tests). */
  AppAccess(Reader reader, Asker asker, QObject* parent = nullptr);

  QList<AccessItem> items() const { return items_; }
  bool watched() const { return watched_; }
  void setWatched(bool watched);

  /**
   * Asks for the access named key, in the app or on its Settings screen; an
   * unknown key does nothing.
   */
  Q_INVOKABLE void request(const QString& key);
  /**
   * What isn't an access but is done where they are (the settings' Permissions
   * page): `appPage` opens the app's page in Android's Settings,
   * `resetPermissions` gives back what Android asked about and closes the
   * app, `resetApp` erases all the app holds, which closes it too. The page
   * asks before the last two; anything else does nothing.
   */
  Q_INVOKABLE void run(const QString& action);
  /** Asks every access's state again; the answers come later. */
  Q_INVOKABLE void refresh();

 signals:
  void itemsChanged();
  void watchedChanged();

 protected:
  /**
   * The titles again in the new language: a translator installed or removed
   * sends the app a LanguageChange, and the QML's retranslate() doesn't
   * reach strings C++ already made.
   */
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  /** Reads the items from first up to (not including) end on errand. */
  void read(owl::async::Errand& errand, qsizetype first, qsizetype end);

  Reader reader_;
  Asker asker_;
  bool watched_ = false;
  QList<AccessItem> items_;
  // Last: destroyed first, each waits for the answer it is out for.
  owl::async::Errand errand_{"access"};
  owl::async::Errand adb_{"adb-access"};
  owl::async::Errand shizuku_{"shizuku-access"};
};

}  // namespace owl::android::app

#endif  // APPACCESS_H
