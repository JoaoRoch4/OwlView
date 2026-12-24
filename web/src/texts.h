// SPDX-License-Identifier: BSD-3-Clause

#ifndef TEXTS_H
#define TEXTS_H

#include <QHash>
#include <QMetaObject>
#include <QString>
#include <QStringList>
#include <QTranslator>

class QQmlEngine;

namespace owl::core {
class Preferences;
}

namespace owl::shell {

/**
 * The app's Portuguese straight from i18n's .ts file: the app reads lrelease's
 * .qm, which would be one more step before a text changed shows. In place of
 * AppTranslator.
 */
class Texts : public QTranslator {
 public:
  Texts(owl::core::Preferences& preferences, QQmlEngine& engine);
  ~Texts() override;

  [[nodiscard]] QString translate(const char* context, const char* source,
                                  const char* note, int n) const override;
  [[nodiscard]] bool isEmpty() const override { return texts_.isEmpty(); }

 private:
  void load();
  void follow();

  owl::core::Preferences& preferences_;
  QQmlEngine& engine_;
  QMetaObject::Connection connection_;
  bool on_ = false;
  /** By context, source and note: a text, or its singular and plural. */
  QHash<QString, QStringList> texts_;
};

}  // namespace owl::shell

#endif  // TEXTS_H
