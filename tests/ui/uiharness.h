// SPDX-License-Identifier: BSD-3-Clause

#ifndef UIHARNESS_H
#define UIHARNESS_H

#include <QPointF>
#include <QQuickItem>
#include <QQuickView>
#include <QSize>
#include <QString>
#include <QVariantMap>

// The screen tests' window (tst_ui_*): the app's own QML, loaded from its
// modules (MediaPlayer, MediaControls, Config, io.qt.filenameprovider, built
// for the tests with the same URIs), touched with QTest's mouse and keys at
// the items' places in the scene, as the user's finger would. Offscreen
// (QT_QPA_PLATFORM=offscreen), the phone's size in dp.
class UiHarness {
 public:
  explicit UiHarness(QSize window = QSize(360, 802));
  ~UiHarness();
  UiHarness(const UiHarness&) = delete;
  UiHarness& operator=(const UiHarness&) = delete;

  // type of module (QQmlComponent::loadFromModule) with its initial
  // properties (the required ones too), at the window's width; null, with
  // the component's errors printed, when it can't be made.
  QQuickItem* load(const QString& module, const QString& type,
                   const QVariantMap& properties);
  // The item named objectName anywhere in the scene; null if none.
  QQuickItem* find(const QString& objectName) const;
  // The item named objectName inside item.
  static QQuickItem* inside(QQuickItem* item, const QString& objectName);

  // A tap in the middle of item.
  void tap(QQuickItem* item);
  // A finger held in the middle of item past the hold time (2 × 400 ms),
  // then lifted.
  void hold(QQuickItem* item);
  // A finger put in the middle of item, moved by in steps (past the drag
  // threshold), then lifted.
  void drag(QQuickItem* item, QPointF by, int steps = 12);
  // Keys typed into the item with the focus.
  void type(const QString& text);

  QQuickView& view() { return view_; }

 private:
  QPoint centerOf(QQuickItem* item) const;

  QQuickView view_;
};

#endif  // UIHARNESS_H
