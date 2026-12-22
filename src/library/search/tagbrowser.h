// SPDX-License-Identifier: BSD-3-Clause

#ifndef TAGBROWSER_H
#define TAGBROWSER_H

#include <qqmlregistration.h>

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <optional>

#include "modalthread.h"
#include "statefile.h"
#include "tagentry.h"

namespace owl::library::search {

/** A namespace's chip in the tags window: all, general or a namespace. */
struct TagSpace {
  Q_GADGET
  QML_VALUE_TYPE(tagSpace)
  Q_PROPERTY(QString id MEMBER id FINAL)
  Q_PROPERTY(int count MEMBER count FINAL)
  Q_PROPERTY(bool on MEMBER on FINAL)

 public:
  QString id;    /**< "all", "general" or the namespace. */
  int count = 0; /**< The library's tags in it, whatever the filter. */
  bool on = false;
  bool operator==(const TagSpace&) const = default;
};

/** A tag the user marked in the tags window, in the order marked. */
struct PickedTag {
  Q_GADGET
  QML_VALUE_TYPE(pickedTag)
  Q_PROPERTY(QString name MEMBER name FINAL)
  Q_PROPERTY(QString ns MEMBER ns FINAL)
  Q_PROPERTY(bool excluded MEMBER excluded FINAL)

 public:
  QString name;
  QString ns;
  bool excluded = false; /**< `-`: the search leaves it out. */
  bool operator==(const PickedTag&) const = default;
};

/**
 * The tags window's list (TagWindow.qml; the design of 2026-12-09): every
 * tag of the library in memory, read off the GUI thread (the tags' cache
 * first, then the database when the cache is late), and the filter, the
 * namespaces' chips, the order and the marks over it, at once. A tap on a
 * row cycles its mark (included, excluded, loose); searchText() is what the
 * home screen's search gets. The order and the chip are kept in
 * `tagwindow.json`.
 */
class TagBrowser : public QAbstractListModel {
  Q_OBJECT
  QML_ELEMENT
  /** The name filter: a row's name holds it (spaces as `_`). */
  Q_PROPERTY(
      QString filter READ filter WRITE setFilter NOTIFY listChanged FINAL)
  /** A–Z (naturalCompare) instead of the most used first. */
  Q_PROPERTY(bool byName READ byName WRITE setByName NOTIFY listChanged FINAL)
  /** The chip on: TagSpace::id. */
  Q_PROPERTY(QString space READ space WRITE setSpace NOTIFY listChanged FINAL)
  Q_PROPERTY(QList<owl::library::search::TagSpace> spaces READ spaces NOTIFY
                 listChanged FINAL)
  /** The library's tags. */
  Q_PROPERTY(int total READ total NOTIFY listChanged FINAL)
  /** The rows now (the filter's and the chip's). */
  Q_PROPERTY(int shown READ shown NOTIFY listChanged FINAL)
  /** The first list hasn't come yet. */
  Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged FINAL)
  Q_PROPERTY(QList<owl::library::search::PickedTag> picked READ picked NOTIFY
                 pickedChanged FINAL)

 public:
  enum Role {
    NameRole = Qt::UserRole + 1,
    LabelRole, /**< The name with spaces for `_`. */
    NsRole,
    UsesRole,
    MarkRole, /**< Mark. */
  };
  Q_ENUM(Role)
  enum Mark { kLoose = 0, kIncluded = 1, kExcluded = 2 };

  explicit TagBrowser(QObject* parent = nullptr);
  /** Waits for a read under way. */
  ~TagBrowser() override;

  int rowCount(const QModelIndex& parent = {}) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  QString filter() const { return filter_; }
  void setFilter(const QString& filter);
  bool byName() const { return by_name_; }
  void setByName(bool by_name);
  QString space() const { return space_; }
  void setSpace(const QString& space);
  QList<TagSpace> spaces() const;
  int total() const { return static_cast<int>(all_.size()); }
  int shown() const { return static_cast<int>(rows_.size()); }
  bool loading() const { return loading_; }
  QList<PickedTag> picked() const { return picked_; }

  /** The tags read again, on the window's thread: at each opening. */
  Q_INVOKABLE void load();
  /** The window closed: its thread ends. */
  Q_INVOKABLE void closed();
  /**
   * A new opening from the bar's text: no marks, then the bar's terms
   * that name a tag of the library marked (a `-` one excluded); applied
   * when the list comes, if it hasn't yet.
   */
  Q_INVOKABLE void begin(const QString& barText);
  /** row's mark: loose, included, excluded, loose again. */
  Q_INVOKABLE void cycle(int row);
  /** No marks. */
  Q_INVOKABLE void clear();
  /**
   * The search for the bar: its words that are no mark (a title's, a `~`
   * group, a `*` prefix) as they were, the included tags, the excluded
   * ones with `-`; a namespace's tag as `ns:name`.
   */
  Q_INVOKABLE QString searchText() const;

  /** The library's tags, as if read (load()'s end; tests). */
  void setTags(QList<owl::library::database::TagEntry> tags);

 signals:
  void listChanged();
  void loadingChanged();
  void pickedChanged();

 private:
  /** A read's answer, on the GUI thread; an older opening's is dropped. */
  void take(int generation, QList<owl::library::database::TagEntry> tags);
  /** all_ in the order chosen. */
  void sortAll();
  /** The rows from all_, the filter and the chip. */
  void filterRows();
  /** begin()'s text over the list. */
  void markFrom(const QString& barText);
  /** The mark of the tag at all_'s index. */
  int markOf(qsizetype at) const;
  /** at's mark set to mark, picked_ along. */
  void setMark(qsizetype at, int mark);

  QList<owl::library::database::TagEntry> all_;
  QList<qsizetype> rows_; /**< Indexes into all_. */
  /** The marks, by ns and name (kLoose: absent). */
  QHash<QString, int> marks_;
  QList<PickedTag> picked_;
  /** The bar's words that are no mark. */
  QStringList kept_;
  std::optional<QString> waiting_begin_;
  QString filter_;
  QString needle_; /**< filter_ as names are: lower case, `_` for spaces. */
  bool by_name_ = false;
  QString space_;
  bool loading_ = false;
  bool loaded_ = false;
  int generation_ = 0;
  owl::core::ModalThread thread_{"tags"}; /**< While the window is open. */
  owl::core::StateFile state_;
};

}  // namespace owl::library::search

#endif  // TAGBROWSER_H
