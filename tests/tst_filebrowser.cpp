// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include "filebrowser.h"
#include "mediadb.h"

namespace {

// The names of the browser's rows, in order.
QStringList namesOf(const owl::storage::FileBrowser& browser) {
  QStringList names;
  for (int row = 0; row < browser.rowCount({}); ++row) {
    names.append(
        browser.data(browser.index(row), owl::storage::FileBrowser::kNameRole)
            .toString());
  }
  return names;
}

}  // namespace

// The in-app file browser, the real one (on the desktop it lists with
// QDirListing): its search by the name and by tags.
class TestFileBrowser : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

  // The search by tags (2026-12-08): a tag of the folder's files finds
  // them, the name still counts, and plain text stays by the name.
  void browserFiltersByTag() {
    QTemporaryDir data;
    owl::library::database::MediaDb db(
        data.filePath(QStringLiteral("media.db")));
    QTemporaryDir media;
    const QString folder = QDir::cleanPath(media.path());
    for (const char* name : {"a.mp4", "b.mp4", "blonde_c.mp4"}) {
      QFile file(folder + QLatin1Char('/') + QLatin1String(name));
      QVERIFY(file.open(QIODevice::WriteOnly));
      file.write("x");
    }
    QVERIFY(db.putFileTags(folder + QStringLiteral("/a.mp4"), 1,
                           {{QString(), QStringLiteral("blonde")}}));
    owl::storage::FileBrowser browser;
    browser.openFolderUrl(QUrl::fromLocalFile(folder));
    QTRY_COMPARE(browser.rowCount({}), 3);
    browser.setSearch(QStringLiteral("blonde"));
    QTRY_COMPARE(
        namesOf(browser),
        QStringList({QStringLiteral("a.mp4"), QStringLiteral("blonde_c.mp4")}));
    browser.setSearch(QStringLiteral("-blonde"));
    QTRY_COMPARE(
        namesOf(browser),
        QStringList({QStringLiteral("b.mp4"), QStringLiteral("blonde_c.mp4")}));
    browser.setSearch(QStringLiteral("b."));
    QCOMPARE(namesOf(browser), QStringList({QStringLiteral("b.mp4")}));
  }
};

QTEST_GUILESS_MAIN(TestFileBrowser)
#include "tst_filebrowser.moc"
