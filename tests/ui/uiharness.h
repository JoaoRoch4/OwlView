// SPDX-License-Identifier: BSD-3-Clause

#ifndef UIHARNESS_H
#define UIHARNESS_H

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QPoint>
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
// To watch a run (the user's request of 2026-11-16), on an X server
// (QT_QPA_PLATFORM=xcb: a private Xvfb, or Termux:X11): UI_STEP_MS=<ms>
// pauses after each touch, and UI_SHOTS=<folder> saves the window after
// each one, as <test>-<n>-<touch>.png.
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
  // A popup type of module (a dialog, a menu: no item) with its initial
  // properties, on this window; null, with the errors printed, when it
  // can't be made. Its items show in the window's overlay, where find()
  // reaches them.
  QObject* loadPopup(const QString& module, const QString& type,
                     const QVariantMap& properties);
  // A test's own QML (qml: a document importing the app's modules, to put
  // an app type where the app puts it, such as in a sideways list), as
  // load() does.
  QQuickItem* loadInline(const QByteArray& qml, const QVariantMap& properties);
  // The item named objectName anywhere in the scene, a visible one first;
  // null if none.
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
  // A gesture in parts, to look at the screen in the middle of it: a finger
  // put in the middle of item, kept still for ms (a hold's time; the gesture
  // itself, not a wait for its result), slid by in steps, lifted.
  void press(QQuickItem* item);
  void keep(int ms);
  void slide(QPointF by, int steps = 12);
  void lift();
  // Keys typed into the item with the focus.
  void type(const QString& text);
  // The window as it is now, into UI_SHOTS (when set) as
  // <test>-<n>-<what>.png.
  void shot(const QString& what);

  QQuickView& view() { return view_; }
  // Whether the scene graph runs shaders (OpenGL, Vulkan…): offscreen it is
  // the software one, which leaves a RectangularShadow or a MultiEffect
  // undrawn. Not const: QQuickWindow::rendererInterface() isn't.
  bool drawsShaders();

 private:
  QPoint centerOf(QQuickItem* item) const;
  // Waits for a frame drawn: by then the layouts (polished before a frame)
  // have placed their items, and a touch lands where the item is now.
  void settle();
  // After a touch: UI_STEP_MS's pause, then a shot.
  void touched(const QString& what);

  QQuickItem* adopt(QObject* object, const QString& what);

  QQuickView view_;
  QList<QObject*> popups_;
  QPoint finger_;  // Where press() put the finger, slide() moved it.
  int shots_ = 0;
  int frames_ = 0;  // Frames swapped so far (settle()).
};

#endif  // UIHARNESS_H
