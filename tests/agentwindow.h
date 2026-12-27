// SPDX-License-Identifier: BSD-3-Clause
// A window for owl::qt-agent's tests (tst_agent*.cpp): a QQuickView of
// 360x640 showing the QML given, exposed before the test goes on.
#ifndef AGENTWINDOW_H
#define AGENTWINDOW_H

#include <QByteArray>
#include <QFile>
#include <QQuickItem>
#include <QQuickView>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

class AgentWindow {
 public:
  /** qml: a whole file's text, its root item an Item of any size. */
  explicit AgentWindow(const QByteArray& qml) {
    const QString path = dir_.filePath(QStringLiteral("Window.qml"));
    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) file.write(qml);
    file.close();
    view_.setResizeMode(QQuickView::SizeRootObjectToView);
    view_.resize(360, 640);
    view_.setSource(QUrl::fromLocalFile(path));
    view_.show();
    exposed_ = QTest::qWaitForWindowExposed(&view_);
  }

  QQuickView* view() { return &view_; }
  bool exposed() const { return exposed_; }
  bool loaded() const { return view_.status() == QQuickView::Ready; }

  /** The item of that objectName, or nullptr. */
  QQuickItem* item(const QString& name) {
    if (view_.rootObject() == nullptr) return nullptr;
    if (view_.rootObject()->objectName() == name) return view_.rootObject();
    return view_.rootObject()->findChild<QQuickItem*>(name);
  }

 private:
  QTemporaryDir dir_;
  QQuickView view_;
  bool exposed_ = false;
};

#endif  // AGENTWINDOW_H
