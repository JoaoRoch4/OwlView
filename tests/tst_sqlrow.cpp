// SPDX-License-Identifier: BSD-3-Clause

// owl::library::database::sqlrow: a query's row as a struct, SQLite
// answering and reflect-cpp building it. An in-memory database: the
// column list from the fields, each type read, an AS naming a field, and
// the debug check of the names.

#include <sqlite3.h>

#include <QByteArray>
#include <QString>
#include <QTest>

#include "sqlrow.h"

namespace sqlrow = owl::library::database::sqlrow;

namespace {

/** A row of every type a field can be. */
struct Row {
  qint64 id = 0;
  QString name;
  int uses = 0;
  bool shown = false;
  double score = 0;
};

/** An in-memory database with one row of t, closed when it goes. */
class Database {
 public:
  Database() {
    sqlite3_open(":memory:", &db_);
    sqlite3_exec(db_,
                 "CREATE TABLE t(id INTEGER, name TEXT, uses INTEGER,"
                 " shown INTEGER, score REAL, type TEXT);"
                 "INSERT INTO t VALUES(7, 'café_(tag)', 3, 1, 2.5, 'creator');",
                 nullptr, nullptr, nullptr);
  }
  ~Database() {
    sqlite3_finalize(statement_);
    sqlite3_close(db_);
  }
  Database(const Database&) = delete;
  Database& operator=(const Database&) = delete;

  /** The statement of sql, on its first row; null when it has none. */
  sqlite3_stmt* firstRow(const QString& sql) {
    const QByteArray utf8 = sql.toUtf8();
    sqlite3_finalize(statement_);
    statement_ = nullptr;
    if (sqlite3_prepare_v2(db_, utf8.constData(), -1, &statement_, nullptr) !=
            SQLITE_OK ||
        sqlite3_step(statement_) != SQLITE_ROW) {
      return nullptr;
    }
    return statement_;
  }

 private:
  sqlite3* db_ = nullptr;
  sqlite3_stmt* statement_ = nullptr;
};

}  // namespace

class TestSqlRow : public QObject {
  Q_OBJECT

 private slots:
  // The SELECT's list is the fields' names, in order.
  void columnsAreTheFields() {
    QCOMPARE(sqlrow::columnsOf<Row>(),
             QStringLiteral("id, name, uses, shown, score"));
  }

  // Each field read by its type: an integer, UTF-8 text, a flag, a real.
  void aRowBuildsTheStruct() {
    Database db;
    sqlite3_stmt* row =
        db.firstRow(QStringLiteral("SELECT ") + sqlrow::columnsOf<Row>() +
                    QStringLiteral(" FROM t"));
    QVERIFY(row);
    QVERIFY(sqlrow::namesMatch<Row>(row));
    const Row read = sqlrow::rowAs<Row>(row);
    QCOMPARE(read.id, qint64{7});
    QCOMPARE(read.name, QStringLiteral("café_(tag)"));
    QCOMPARE(read.uses, 3);
    QVERIFY(read.shown);
    QCOMPARE(read.score, 2.5);
  }

  // A column named otherwise than its field: an AS gives the field's name
  // (MediaDb's tags.type is TagUse's ns).
  void anAliasNamesAField() {
    struct Use {
      QString name;
      QString ns;
      int uses = 0;
    };
    Database db;
    sqlite3_stmt* row =
        db.firstRow(QStringLiteral("SELECT name, type AS ns, uses FROM t"));
    QVERIFY(row);
    const Use read = sqlrow::rowAs<Use>(row);
    QCOMPARE(read.ns, QStringLiteral("creator"));
    QCOMPARE(read.uses, 3);
  }

  // The debug check: a column out of order or missing is no match.
  void mismatchedColumnsAreCaught() {
    Database db;
    sqlite3_stmt* swapped = db.firstRow(
        QStringLiteral("SELECT name, id, uses, shown, score FROM t"));
    QVERIFY(swapped);
    QVERIFY(!sqlrow::namesMatch<Row>(swapped));
    sqlite3_stmt* fewer = db.firstRow(QStringLiteral("SELECT id, name FROM t"));
    QVERIFY(fewer);
    QVERIFY(!sqlrow::namesMatch<Row>(fewer));
  }
};

QTEST_GUILESS_MAIN(TestSqlRow)
#include "tst_sqlrow.moc"
