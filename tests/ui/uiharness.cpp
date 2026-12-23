// SPDX-License-Identifier: BSD-3-Clause

#include "uiharness.h"

#include <QDebug>
#include <QDir>
#include <QImage>
#include <QList>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSGRendererInterface>
#include <QTest>
#include <QUrl>

#include "resourceaddresses.h"
#include "stripreader.h"

namespace {

void allIn(QQuickItem* item, const QString& name, QList<QQuickItem*>& found) {
  if (!item) return;
  if (item->objectName() == name) found.append(item);
  for (QQuickItem* child : item->childItems()) allIn(child, name, found);
}

// The visible one of the items named name: a list's old delegates linger,
// hidden, after it shows another list; else the first (a test may look at
// one hidden on purpose).
QQuickItem* findIn(QQuickItem* item, const QString& name) {
  QList<QQuickItem*> found;
  allIn(item, name, found);
  for (QQuickItem* candidate : std::as_const(found)) {
    if (candidate->isVisible()) return candidate;
  }
  return found.isEmpty() ? nullptr : found.constFirst();
}

}  // namespace

UiHarness::UiHarness(QSize window) {
  // Counted in a member, never on settle()'s stack: with a threaded render
  // loop (the cloud's) a frameSwapped already queued lands after settle()
  // returned, and wrote into a dead stack frame ("stack smashing detected").
  QObject::connect(
      &view_, &QQuickWindow::frameSwapped, &view_, [this] { ++frames_; },
      Qt::QueuedConnection);
  // A long picture's blocks (ComicView, LongPicture), as main.cpp adds them.
  view_.engine()->addImageProvider(
      QStringLiteral(OWL_STRIP_PROVIDER),
      new owl::media::images::StripProvider(
          owl::media::images::StripReader::shared()));
  view_.setResizeMode(QQuickView::SizeRootObjectToView);
  view_.resize(window);
  view_.show();
  if (!QTest::qWaitForWindowExposed(&view_)) {
    qWarning() << "UiHarness: the window was never exposed";
  }
}

UiHarness::~UiHarness() {
  // The loaded items go before the test's C++ objects they point to.
  qDeleteAll(popups_);
  const QList<QQuickItem*> items = view_.contentItem()->childItems();
  for (QQuickItem* item : items) delete item;
}

QQuickItem* UiHarness::load(const QString& module, const QString& type,
                            const QVariantMap& properties) {
  QQmlComponent component(view_.engine());
  component.loadFromModule(module, type);
  if (component.isError()) {
    qWarning().noquote() << "UiHarness: can't load" << module << type
                         << component.errorString();
    return nullptr;
  }
  QObject* object = component.createWithInitialProperties(properties);
  if (!object) {
    qWarning().noquote() << "UiHarness: can't make" << module << type
                         << component.errorString();
    return nullptr;
  }
  return adopt(object, module + QLatin1Char(' ') + type);
}

QQuickItem* UiHarness::loadInline(const QByteArray& qml,
                                  const QVariantMap& properties) {
  QQmlComponent component(view_.engine());
  component.setData(qml, QUrl(QStringLiteral("qrc:/tests/inline.qml")));
  QObject* object = component.isError()
                        ? nullptr
                        : component.createWithInitialProperties(properties);
  if (!object) {
    qWarning().noquote() << "UiHarness: can't make the inline QML"
                         << component.errorString();
    return nullptr;
  }
  return adopt(object, QStringLiteral("the inline QML"));
}

QQuickItem* UiHarness::adopt(QObject* object, const QString& what) {
  auto* item = qobject_cast<QQuickItem*>(object);
  if (!item) {
    qWarning().noquote() << "UiHarness:" << what << "is no item";
    delete object;
    return nullptr;
  }
  item->setParentItem(view_.contentItem());
  item->setWidth(view_.width());
  if (item->height() <= 0) item->setHeight(view_.height());
  settle();
  return item;
}

QObject* UiHarness::loadPopup(const QString& module, const QString& type,
                              const QVariantMap& properties) {
  QQmlComponent component(view_.engine());
  component.loadFromModule(module, type);
  QVariantMap with_parent = properties;
  with_parent.insert(QStringLiteral("parent"),
                     QVariant::fromValue(view_.contentItem()));
  QObject* popup = component.isError()
                       ? nullptr
                       : component.createWithInitialProperties(with_parent);
  if (!popup) {
    qWarning().noquote() << "UiHarness: can't make" << module << type
                         << component.errorString();
    return nullptr;
  }
  popups_.append(popup);
  settle();
  return popup;
}

bool UiHarness::drawsShaders() {
  // Known once the window has drawn a frame.
  if (!QTest::qWaitForWindowExposed(&view_)) return false;
  view_.grabWindow();
  const QSGRendererInterface* renderer = view_.rendererInterface();
  return renderer != nullptr &&
         renderer->graphicsApi() != QSGRendererInterface::Software;
}

QQuickItem* UiHarness::find(const QString& objectName) const {
  return findIn(view_.contentItem(), objectName);
}

QQuickItem* UiHarness::inside(QQuickItem* item, const QString& objectName) {
  return findIn(item, objectName);
}

QPoint UiHarness::centerOf(QQuickItem* item) const {
  return item->mapToScene(QPointF(item->width() / 2, item->height() / 2))
      .toPoint();
}

void UiHarness::settle() {
  // A frame drawn after this call: the render thread swaps, this thread
  // hears it (the constructor's connection).
  const int before = frames_;
  view_.update();
  constexpr int kFrameWaitMs = 2000;
  if (!QTest::qWaitFor([&] { return frames_ != before; }, kFrameWaitMs)) {
    qWarning() << "UiHarness: no frame drawn";
  }
}

void UiHarness::shot(const QString& what) {
  const QString folder = qEnvironmentVariable("UI_SHOTS");
  if (folder.isEmpty()) return;
  QDir().mkpath(folder);
  const QString name =
      QStringLiteral("%1/%2-%3-%4.png")
          .arg(folder, QString::fromLatin1(QTest::currentTestFunction()))
          .arg(++shots_, 2, 10, QLatin1Char('0'))
          .arg(what);
  if (!view_.grabWindow().save(name)) {
    qWarning().noquote() << "UiHarness: can't save" << name;
  }
}

void UiHarness::touched(const QString& what) {
  // Only to watch a run: the tests wait for their results with QTRY_*.
  const int pause = qEnvironmentVariableIntValue("UI_STEP_MS");
  if (pause > 0) QTest::qWait(pause);
  shot(what);
}

void UiHarness::tap(QQuickItem* item) {
  QVERIFY2(item, "UiHarness::tap: no item");
  settle();
  // Named before: the touch may destroy the item (a tab's ✕ closes it),
  // and reading it after was a use-after-free (the cloud's segfault).
  const QString what = QStringLiteral("tap-") + item->objectName();
  QTest::mouseClick(&view_, Qt::LeftButton, {}, centerOf(item));
  touched(what);
}

void UiHarness::hold(QQuickItem* item) {
  QVERIFY2(item, "UiHarness::hold: no item");
  settle();
  const QString what = QStringLiteral("hold-") + item->objectName();
  const QPoint at = centerOf(item);
  QTest::mousePress(&view_, Qt::LeftButton, {}, at);
  // The hold itself, not a wait for its result.
  QTest::qWait(900);
  QTest::mouseRelease(&view_, Qt::LeftButton, {}, at);
  touched(what);
}

void UiHarness::drag(QQuickItem* item, QPointF by, int steps) {
  QVERIFY2(item, "UiHarness::drag: no item");
  settle();
  const QString what = QStringLiteral("drag-") + item->objectName();
  const QPoint from = centerOf(item);
  QTest::mousePress(&view_, Qt::LeftButton, {}, from);
  for (int step = 1; step <= steps; ++step) {
    const QPointF at = QPointF(from) + by * step / steps;
    QTest::mouseMove(&view_, at.toPoint(), 16);
  }
  QTest::mouseRelease(&view_, Qt::LeftButton, {},
                      (QPointF(from) + by).toPoint(), 16);
  touched(what);
}

void UiHarness::type(const QString& text) {
  // QTest::keyClicks takes a QWidget only; a window gets one key at a time.
  for (const QChar c : text) QTest::keyClick(&view_, c.toLatin1());
}

void UiHarness::press(QQuickItem* item) {
  QVERIFY2(item, "UiHarness::press: no item");
  settle();
  finger_ = centerOf(item);
  QTest::mousePress(&view_, Qt::LeftButton, {}, finger_);
}

void UiHarness::keep(int ms) {
  // The gesture's own time (a finger kept still), not a wait for a result.
  QTest::qWait(ms);
  touched(QStringLiteral("kept"));
}

void UiHarness::slide(QPointF by, int steps) {
  const QPointF from(finger_);
  for (int step = 1; step <= steps; ++step) {
    QTest::mouseMove(&view_, (from + by * step / steps).toPoint(), 16);
  }
  finger_ = (from + by).toPoint();
  touched(QStringLiteral("slid"));
}

void UiHarness::lift() {
  QTest::mouseRelease(&view_, Qt::LeftButton, {}, finger_, 16);
  touched(QStringLiteral("lifted"));
}
