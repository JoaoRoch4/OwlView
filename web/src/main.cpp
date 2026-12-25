// SPDX-License-Identifier: BSD-3-Clause

/**
 * @file
 * The app's interface alone, in a page (web/README.md): the app's QML and the
 * C++ that draws it, with doubles for the rest (double.h). The QML isn't
 * compiled in: the page hands it over as it starts (web/ts/page.mts), so a
 * change in it needs no build.
 */

#include <emscripten/val.h>

#include <QByteArray>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QResource>
#include <QScreen>
#include <bit>

#include "bytes.h"
#include "drawtext.h"
#include "pictures.h"
#include "preferences.h"
#include "resourceaddresses.h"
#include "settingswriter.h"
#include "texts.h"

namespace {

/**
 * Keeps window over the whole page, however it turns or grows. The app asks
 * for a normal window (UiMain.qml), which on a phone is the whole screen; in
 * a page it is one with a size of its own, that Qt leaves as it is.
 */
void fillThePage(QWindow* window) {
  const auto fill = [window] {
    const QRect page = window->screen()->geometry();
    if (window->geometry() != page) window->setGeometry(page);
  };
  QObject::connect(window->screen(), &QScreen::geometryChanged, window, fill);
  // Out of full screen Qt goes back to the size from before, once it has said
  // so: that page may have been turned since.
  QObject::connect(window, &QWindow::windowStateChanged, window, fill,
                   Qt::QueuedConnection);
}

}  // namespace

int main(int argc, char* argv[]) {
  // The interface's, as the page packed them (web/ts/rcc.mts). Kept to the
  // end: Qt reads them where they are.
  static const QByteArray files =
      owl::shell::bytesOf(emscripten::val::global("owlInterface"));
  if (!QResource::registerResource(
          std::bit_cast<const uchar*>(files.constData()))) {
    qFatal("the interface's files can't be read");
  }
  emscripten::val::global("owlDoubles")
      .call<void>("start", emscripten::val::module_property("owlPut"),
                  emscripten::val::module_property("owlTell"),
                  emscripten::val::module_property("owlLook"));
  QGuiApplication app(argc, argv);
  QCoreApplication::setApplicationName(QStringLiteral("OwlView shell"));
  QCoreApplication::setOrganizationName(QStringLiteral("Rocha"));

  owl::core::Preferences preferences(nullptr);
  const owl::core::SettingsWriter settings_writer;
  owl::presentation::style::DrawText::drawEveryTextAsCurves();

  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral(OWL_THUMB_PROVIDER),
                          new owl::shell::Pictures);
  engine.addImageProvider(QStringLiteral(OWL_STRIP_PROVIDER),
                          new owl::shell::Pictures);
  engine.addImageProvider(QStringLiteral(OWL_SEEK_PROVIDER),
                          new owl::shell::Pictures);
  const owl::shell::Texts texts(preferences, engine);

  // The whole page from the start, as the app has the whole phone: no title
  // bar, and nothing laid out for another size first.
  const QSize page = QGuiApplication::primaryScreen()->size();
  engine.setInitialProperties(
      {{QStringLiteral("source"), QUrl()},
       {QStringLiteral("browse"), false},
       {QStringLiteral("width"), page.width()},
       {QStringLiteral("height"), page.height()},
       {QStringLiteral("flags"),
        QVariant::fromValue(Qt::Window | Qt::FramelessWindowHint)},
       {QStringLiteral("visibility"),
        QVariant::fromValue(QWindow::Maximized)}});
  engine.loadFromModule("Ui", "Main");
  if (engine.rootObjects().isEmpty()) qCritical("the interface didn't load");
  for (QObject* root : engine.rootObjects()) {
    if (auto* window = qobject_cast<QWindow*>(root)) fillThePage(window);
  }
  emscripten::val::global("owlDoubles").call<void>("shown");
  return QGuiApplication::exec();
}
