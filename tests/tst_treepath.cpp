// SPDX-License-Identifier: BSD-3-Clause

#include <QString>
#include <QTest>

#include "treepath.h"

namespace {

const QString kRoot = QStringLiteral("/storage/emulated/0");

QString pathOf(const QString& tree_uri) {
  return owl::storage::treeUriPath(tree_uri, kRoot)
      .value_or(QStringLiteral("<none>"));
}

}  // namespace

// The downloads' folders, as Android's folder picker names them.
class TestTreePath : public QObject {
  Q_OBJECT

 private slots:
  void aFolderOnThePhonesStorage() {
    QCOMPARE(pathOf(QStringLiteral("content://com.android.externalstorage."
                                   "documents/tree/primary%3AMovies%2FIBH")),
             QStringLiteral("/storage/emulated/0/Movies/IBH"));
    QCOMPARE(pathOf(QStringLiteral("content://com.android.externalstorage."
                                   "documents/tree/primary%3APictures")),
             QStringLiteral("/storage/emulated/0/Pictures"));
  }

  // The downloads write by path: no path, no folder.
  void noneElsewhere() {
    // An SD card.
    QCOMPARE(pathOf(QStringLiteral("content://com.android.externalstorage."
                                   "documents/tree/1234-5678%3ADCIM")),
             QStringLiteral("<none>"));
    // Another app's provider (Termux's home).
    QCOMPARE(
        pathOf(QStringLiteral("content://com.termux.documents/tree/"
                              "%2Fdata%2Fdata%2Fcom.termux%2Ffiles%2Fhome")),
        QStringLiteral("<none>"));
    QCOMPARE(pathOf(QStringLiteral("not a uri")), QStringLiteral("<none>"));
  }
};

QTEST_GUILESS_MAIN(TestTreePath)
#include "tst_treepath.moc"
