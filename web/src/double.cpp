// SPDX-License-Identifier: BSD-3-Clause

#include "double.h"

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <QJsonDocument>
#include <QMetaProperty>
#include <QPointer>
#include <map>
#include <string>
#include <utility>

namespace owl::shell {

QString next_role;

namespace {

struct Enrolled {
  QPointer<QObject> object;
  Double* self = nullptr;
};

std::map<int, Enrolled>& all() {
  static std::map<int, Enrolled> held;
  return held;
}

/** The page's side: web/ts/doubles.mts. */
emscripten::val page() { return emscripten::val::global("owlDoubles"); }

std::string text(const QJsonValue& value) {
  // A document holds an array or an object: any value goes in one.
  return QJsonDocument(QJsonArray{value})
      .toJson(QJsonDocument::Compact)
      .toStdString();
}

QJsonValue value(const emscripten::val& said) {
  if (!said.isString()) return QJsonValue(QJsonValue::Undefined);
  return QJsonDocument::fromJson(
             QByteArray::fromStdString(said.as<std::string>()))
      .array()
      .at(0);
}

/** What goes with the page's call: a name, and a value or none. */
QJsonArray said() {
  return QJsonDocument::fromJson(
             QByteArray::fromStdString(page().call<std::string>("said")))
      .array();
}

/** A row's value, where {$type: "homeItem", …} is a value type. */
QVariant cell(const QJsonValue& from) {
  if (from.isObject()) {
    const QJsonObject held = from.toObject();
    const QString type = held["$type"].toString();
    if (!type.isEmpty()) return valueNamed(type, held);
  }
  return from.toVariant();
}

}  // namespace

Double::~Double() {
  if (number_ == 0) return;
  all().erase(number_);
  page().call<void>("gone", number_);
}

bool Double::take(const QString& name, const QJsonValue& value) {
  Q_UNUSED(name)
  Q_UNUSED(value)
  return false;
}

bool Double::tell(const QString& name, const QJsonArray& with) {
  Q_UNUSED(name)
  Q_UNUSED(with)
  return false;
}

QJsonValue Double::ask(const char* function, const QJsonArray& with) const {
  if (number_ == 0) return QJsonValue(QJsonValue::Undefined);
  return value(page().call<emscripten::val>("ask", number_,
                                            std::string(function), text(with)));
}

void Double::wrote(const char* property, const QJsonValue& value) {
  changed(QString::fromLatin1(property));
  if (number_ == 0 || taking_) return;
  page().call<void>("wrote", number_, std::string(property), text(value));
}

int numberOf(const QObject* object) {
  const auto* self = dynamic_cast<const Double*>(object);
  return self ? self->number() : 0;
}

QJsonValue jsonOf(const QVariant& value) {
  const QMetaType type = value.metaType();
  if (type.flags().testFlag(QMetaType::IsGadget)) {
    QJsonObject made;
    const QMetaObject* const meta = type.metaObject();
    for (int i = 0; i < meta->propertyCount(); ++i) {
      made.insert(QString::fromLatin1(meta->property(i).name()),
                  jsonOf(meta->property(i).readOnGadget(value.constData())));
    }
    return made;
  }
  if (type == QMetaType::fromType<QUrl>()) return toJson(value.toUrl());
  if (type != QMetaType::fromType<QString>() &&
      type != QMetaType::fromType<QByteArray>() &&
      value.canConvert<QVariantList>()) {
    QJsonArray made;
    const QVariantList all = value.toList();
    for (const QVariant& one : all) made.append(jsonOf(one));
    return made;
  }
  return QJsonValue::fromVariant(value);
}

void enroll(QObject* object, Double& self, const char* kind) {
  static int last = 0;
  self.number_ = ++last;
  all()[self.number_] = {object, &self};
  const std::string role = std::exchange(next_role, QString()).toStdString();
  const QJsonValue first = value(
      page().call<emscripten::val>("made", self.number_, std::string(kind),
                                   numberOf(object->parent()), role));
  const QJsonObject values = first.toObject();
  for (auto one = values.begin(); one != values.end(); ++one) {
    put(self.number_, one.key(), one.value());
  }
}

void put(int number, const QString& name, const QJsonValue& value) {
  Double* const self = find(number);
  if (!self) return;
  const bool before = std::exchange(self->taking_, true);
  if (!self->take(name, value)) {
    qWarning("the shell: %s has no property %s",
             findObject(number)->metaObject()->className(), qPrintable(name));
  }
  // The object can be gone by what its change set off.
  if (find(number) == self) self->taking_ = before;
}

Double* find(int number) {
  const auto found = all().find(number);
  return found == all().end() ? nullptr : found->second.self;
}

QObject* findObject(int number) {
  const auto found = all().find(number);
  return found == all().end() ? nullptr : found->second.object.data();
}

int ModelDouble::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

QVariant ModelDouble::data(const QModelIndex& index, int role) const {
  if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
  return rows_.at(index.row())
      .value(QString::fromUtf8(roleNames().value(role)));
}

bool ModelDouble::take(const QString& name, const QJsonValue& value) {
  if (name != QLatin1StringView("rows")) return Double::take(name, value);
  QList<QVariantMap> next;
  const QJsonArray rows = value.toArray();
  for (const QJsonValue& row : rows) {
    const QJsonObject held = row.toObject();
    QVariantMap made;
    for (auto one = held.begin(); one != held.end(); ++one) {
      made.insert(one.key(), cell(one.value()));
    }
    next.append(made);
  }
  // As many as before: the views keep their place.
  if (next.size() == rows_.size() && !next.isEmpty()) {
    rows_ = next;
    emit dataChanged(index(0), index(rowCount() - 1));
    return true;
  }
  beginResetModel();
  rows_ = next;
  endResetModel();
  tell(QStringLiteral("countChanged"), {});
  return true;
}

QHash<int, QByteArray> ModelDouble::withRoles(
    std::initializer_list<const char*> names) {
  QHash<int, QByteArray> made;
  int role = Qt::UserRole + 1;
  for (const char* const name : names) made.insert(role++, name);
  return made;
}

QVariant ProxyDouble::data(const QModelIndex& index, int role) const {
  if (roleNames().value(role) == "listRow") return mapToSource(index).row();
  return QSortFilterProxyModel::data(index, role);
}

QHash<int, QByteArray> ProxyDouble::withRoles(
    std::initializer_list<const char*> names) const {
  QHash<int, QByteArray> made = QSortFilterProxyModel::roleNames();
  int role = Qt::UserRole + 100;
  for (const char* const name : names) made.insert(role++, name);
  return made;
}

bool ProxyDouble::filterAcceptsRow(int row, const QModelIndex& parent) const {
  const QString text = property("text").toString();
  const QAbstractItemModel* const list = sourceModel();
  if (text.isEmpty() || !list) return true;
  const int role = list->roleNames().key("name", -1);
  return list->index(row, 0, parent)
      .data(role)
      .toString()
      .contains(text, Qt::CaseInsensitive);
}

void ProxyDouble::changed(const QString& property) {
  if (property == QLatin1StringView("list")) {
    setSourceModel(qobject_cast<QAbstractItemModel*>(
        this->property("list").value<QObject*>()));
  } else if (property == QLatin1StringView("text")) {
    beginFilterChange();
    endFilterChange();
  }
}

}  // namespace owl::shell

/**
 * What the page calls (web/ts/doubles.mts). Numbers alone: the texts are
 * asked for (`said`), since embind without eval keeps every call's texts in
 * one list, and a call from inside another (a property set, its signal, the
 * page's answer) freed the outer one's twice (AddressSanitizer, 2026-12-24).
 */
EMSCRIPTEN_BINDINGS(owl_doubles) {
  emscripten::function(
      "owlPut", +[](int number) {
        const QJsonArray said = owl::shell::said();
        owl::shell::put(number, said.at(0).toString(), said.at(1));
      });
  emscripten::function(
      "owlTell", +[](int number) {
        const QJsonArray said = owl::shell::said();
        if (owl::shell::Double* const self = owl::shell::find(number)) {
          self->tell(said.at(0).toString(), said.at(1).toArray());
        }
      });
  emscripten::function(
      "owlLook", +[](int number) {
        const QByteArray name = owl::shell::said().at(0).toString().toUtf8();
        const QObject* const object = owl::shell::findObject(number);
        return object
                   ? owl::shell::numberOf(
                         object->property(name.constData()).value<QObject*>())
                   : 0;
      });
}
