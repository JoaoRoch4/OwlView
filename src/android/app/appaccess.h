// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPACCESS_H
#define APPACCESS_H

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
 * and Shizuku's, asked in the app; battery optimization off (Android's own
 * question) and background activity not restricted (the app's page in
 * Android's Settings), both also asked at every start while off
 * (AppAccess.kt); "All files access", media management,
 * modifying system settings, usage access, drawing over other apps,
 * picture-in-picture and Wi-Fi control, which Android only grants on its own
 * Settings screens, opened by request(). Their state is read again whenever
 * the app comes back on screen. Off Android every one is granted.
 */
class AppAccess : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QList<owl::android::app::AccessItem> items READ items NOTIFY
                 itemsChanged FINAL)

 public:
  explicit AppAccess(QObject* parent = nullptr);

  QList<AccessItem> items() const { return items_; }

  /**
   * Asks for the access named key, in the app or on its Settings screen; an
   * unknown key does nothing.
   */
  Q_INVOKABLE void request(const QString& key);
  /** Reads every access's state again. */
  Q_INVOKABLE void refresh();

 signals:
  void itemsChanged();

 protected:
  /**
   * The titles again in the new language: a translator installed or removed
   * sends the app a LanguageChange, and the QML's retranslate() doesn't
   * reach strings C++ already made.
   */
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  QList<AccessItem> items_;
};

}  // namespace owl::android::app

#endif  // APPACCESS_H
