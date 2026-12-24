// SPDX-License-Identifier: BSD-3-Clause

#ifndef DOUBLE_H
#define DOUBLE_H

/**
 * @file
 * What a double is made of (web/tools/make_doubles.py writes the doubles).
 *
 * A double has the shape of a class of the app's and nothing behind it: its
 * values and its functions' answers are TypeScript's (web/ts/app), asked for
 * by the object's number. JSON goes both ways.
 */

#include <QAbstractListModel>
#include <QByteArray>
#include <QColor>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QMetaEnum>
#include <QObject>
#include <QPointF>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRectF>
#include <QSize>
#include <QSortFilterProxyModel>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariant>
#include <initializer_list>
#include <type_traits>

namespace owl::shell {

/** A constructor that leaves the enrolling to the class below it. */
struct Quiet {};

/** A value type from its name in QML and TypeScript's object. */
QVariant valueNamed(const QString& type, const QJsonObject& from);

/** Fills a value type (make_doubles.py writes one for each). */
template <typename T>
void read(const QJsonObject& from, T& to);

template <typename T>
struct IsList : std::false_type {};
template <typename T>
struct IsList<QList<T>> : std::true_type {};

/** A value of T out of what TypeScript said; T's own zero for nothing. */
template <typename T>
T fromJson(const QJsonValue& from) {
  if constexpr (std::is_same_v<T, bool>) {
    return from.toBool();
  } else if constexpr (std::is_enum_v<T>) {
    if (!from.isString()) return static_cast<T>(from.toInt());
    const QByteArray key = from.toString().toUtf8();
    return static_cast<T>(QMetaEnum::fromType<T>().keyToValue(key.constData()));
  } else if constexpr (std::is_arithmetic_v<T>) {
    return static_cast<T>(from.toDouble());
  } else if constexpr (std::is_pointer_v<T>) {
    return nullptr;
  } else if constexpr (std::is_same_v<T, QString>) {
    return from.toString();
  } else if constexpr (std::is_same_v<T, QUrl>) {
    return QUrl(from.toString());
  } else if constexpr (std::is_same_v<T, QColor>) {
    return QColor::fromString(from.toString());
  } else if constexpr (std::is_same_v<T, QPointF>) {
    return {from["x"].toDouble(), from["y"].toDouble()};
  } else if constexpr (std::is_same_v<T, QSize>) {
    return {from["width"].toInt(), from["height"].toInt()};
  } else if constexpr (std::is_same_v<T, QRectF>) {
    return {from["x"].toDouble(), from["y"].toDouble(),
            from["width"].toDouble(), from["height"].toDouble()};
  } else if constexpr (IsList<T>::value) {
    T made;
    const QJsonArray all = from.toArray();
    for (const QJsonValue& one : all) {
      made.append(fromJson<typename T::value_type>(one));
    }
    return made;
  } else {
    T made{};
    read(from.toObject(), made);
    return made;
  }
}

/** The object's number, 0 for none or for one TypeScript doesn't know. */
int numberOf(const QObject* object);

/** The same for a value of any type: a value type by its properties. */
QJsonValue jsonOf(const QVariant& value);

/** What TypeScript gets of a value: an object by its number. */
template <typename T>
QJsonValue toJson(const T& value) {
  if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, QString>) {
    return QJsonValue(value);
  } else if constexpr (std::is_enum_v<T>) {
    return QJsonValue(static_cast<int>(value));
  } else if constexpr (std::is_arithmetic_v<T>) {
    return QJsonValue(static_cast<double>(value));
  } else if constexpr (std::is_pointer_v<T>) {
    if constexpr (std::is_base_of_v<QObject, std::remove_pointer_t<T>>) {
      return QJsonValue(numberOf(value));
    } else {
      return {};
    }
  } else if constexpr (std::is_same_v<T, QUrl>) {
    return QJsonValue(value.toString(QUrl::FullyEncoded));
  } else if constexpr (IsList<T>::value) {
    QJsonArray made;
    for (const auto& one : value) made.append(toJson(one));
    return made;
  } else if constexpr (requires { T::staticMetaObject; }) {
    return jsonOf(QVariant::fromValue(value));
  } else {
    return {};
  }
}

/** TypeScript's side of an object. */
class Double {
 public:
  Double() = default;
  virtual ~Double();
  Double(const Double&) = delete;
  Double& operator=(const Double&) = delete;

  /** Sets a property by its name; false when there is none. */
  virtual bool take(const QString& name, const QJsonValue& value);
  /** Emits a signal by its name; false when there is none. */
  virtual bool tell(const QString& name, const QJsonArray& with);

  [[nodiscard]] int number() const { return number_; }

 protected:
  /** TypeScript's answer to a call; undefined when it has none. */
  QJsonValue ask(const char* function, const QJsonArray& with) const;
  /** Says a property changed, unless TypeScript changed it. */
  void wrote(const char* property, const QJsonValue& value);
  /** The same, for the class itself. */
  virtual void changed(const QString& property) { Q_UNUSED(property) }

 private:
  friend void enroll(QObject* object, Double& self, const char* kind);
  friend void put(int number, const QString& name, const QJsonValue& value);
  int number_ = 0;
  bool taking_ = false;
};

/** Gives the object its number and its first values. */
void enroll(QObject* object, Double& self, const char* kind);
/** TypeScript sets a property. */
void put(int number, const QString& name, const QJsonValue& value);
/** An enrolled object, by its number. */
Double* find(int number);
QObject* findObject(int number);

/** The name the next object enrolled has in its parent. */
extern QString next_role;

/** The parent's child of that name, made the first time; none for "". */
template <typename T>
T* child(QObject* parent, const QString& name) {
  if (name.isEmpty()) return nullptr;
  if (T* const held = parent->findChild<T*>(name, Qt::FindDirectChildrenOnly)) {
    return held;
  }
  next_role = name;
  T* const made = new T(parent);
  made->setObjectName(name);
  return made;
}
template <typename T>
T* child(QObject* parent, const char* name) {
  return child<T>(parent, QString::fromLatin1(name));
}

/** The object TypeScript points to: a number, or a child's name. */
template <typename T>
T* pointed(QObject* parent, const QJsonValue& to) {
  if (to.isString()) return child<T>(parent, to.toString());
  return qobject_cast<T*>(findObject(to.toInt()));
}

class ObjectDouble : public QObject, public Double {
  Q_OBJECT

 public:
  ObjectDouble(QObject* parent, Quiet) : QObject(parent) {}
};

/** An item that draws nothing. */
class ItemDouble : public QQuickItem, public Double {
  Q_OBJECT

 public:
  ItemDouble(QObject* parent, Quiet)
      : QQuickItem(qobject_cast<QQuickItem*>(parent)) {}
};

/** A list whose rows are TypeScript's objects, a key for each role. */
class ModelDouble : public QAbstractListModel, public Double {
  Q_OBJECT

 public:
  ModelDouble(QObject* parent, Quiet) : QAbstractListModel(parent) {}

  [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
  [[nodiscard]] QVariant data(const QModelIndex& index,
                              int role) const override;
  /** "rows" sets the list, beside the class's properties. */
  bool take(const QString& name, const QJsonValue& value) override;

 protected:
  /** The app's roles, in its order. */
  static QHash<int, QByteArray> withRoles(
      std::initializer_list<const char*> names);

 private:
  QList<QVariantMap> rows_;
};

/** Another list, filtered by "text" as the drawer's search does. */
class ProxyDouble : public QSortFilterProxyModel, public Double {
  Q_OBJECT

 public:
  ProxyDouble(QObject* parent, Quiet) : QSortFilterProxyModel(parent) {}

  [[nodiscard]] QVariant data(const QModelIndex& index,
                              int role) const override;

 protected:
  [[nodiscard]] QHash<int, QByteArray> withRoles(
      std::initializer_list<const char*> names) const;
  bool filterAcceptsRow(int row, const QModelIndex& parent) const override;
  void changed(const QString& property) override;
};

}  // namespace owl::shell

#endif  // DOUBLE_H
