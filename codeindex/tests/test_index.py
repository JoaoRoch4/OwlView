# /// script
# requires-python = ">=3.15"
# dependencies = []
# ///
# pyright: strict
"""`codeindex index` over a mini project (fixtures/project).

Each test copies the project to a temporary folder, writes there the
build's files the index needs (the clangd compile database, moc's
metatypes, the autogen folder), runs the binary and reads the database.
CODEINDEX_BIN is the binary, CODEINDEX_CXX the compiler the compile
database names (the driver finds the standard library from it). ctest
runs this with uv (`uv run --script`), on uv's own Python.
"""

from __future__ import annotations

import json
import os
import re
import shutil
import signal
import sqlite3
import subprocess
import tempfile
import unittest
from contextlib import closing
from pathlib import Path
from typing import TypedDict, cast

BIN = os.environ.get("CODEINDEX_BIN", "codeindex")
CXX = os.environ.get("CODEINDEX_CXX", "clang++")
PROJECT = Path(__file__).parent / "fixtures" / "project"
UNITS = ("a.cpp", "b.cpp")
ADVICE = "configure and build the app first"
# docmcp reads the database; its tests build one from this file.
DOCMCP_SQL = Path(__file__).parents[2] / "docmcp" / "tests" / "fixtures" / "index.sql"


class Report(TypedDict):
    """What `codeindex index` prints on stdout."""

    units: int
    reparsed: int
    skipped: int
    symbols: int
    jobs: int
    seconds: float
    removed: list[str]
    errors: list[str]
    warnings: list[str]
    interrupted: bool


# moc's metatypes for the mini project, as moc writes them (JSON, which the
# index reads, under the app's own name): A as a QML type with one property.
METATYPES: list[dict[str, object]] = [
    {
        "inputFile": "a.h",
        "outputRevision": 69,
        "classes": [
            {
                "className": "A",
                "qualifiedClassName": "A",
                "object": True,
                "lineNumber": 10,
                "classInfos": [{"name": "QML.Element", "value": "auto"}],
                "properties": [
                    {
                        "name": "count",
                        "type": "int",
                        "read": "count",
                        "lineNumber": 16,
                        "index": 0,
                        "constant": True,
                        "final": True,
                    }
                ],
            }
        ],
    }
]


def write_build(root: Path, units: tuple[str, ...] = UNITS) -> None:
    """The build's files: one compile command per unit, moc's metatypes."""
    build = root / "build"
    (build / "clangd").mkdir(parents=True, exist_ok=True)
    (build / "MediaPlayerApp_autogen" / "include").mkdir(parents=True, exist_ok=True)
    (build / "meta_types").mkdir(parents=True, exist_ok=True)
    commands = [
        {
            "directory": str(build),
            "file": str(root / "src" / unit),
            "arguments": [
                CXX,
                "-std=c++23",
                f"-I{root / 'src'}",
                "-c",
                str(root / "src" / unit),
                "-o",
                f"{unit}.o",
            ],
        }
        for unit in units
    ]
    (build / "clangd" / "compile_commands.json").write_text(json.dumps(commands, indent=2))
    (build / "meta_types" / "qt6mediaplayerapp_metatypes.json").write_text(json.dumps(METATYPES, indent=2))


def remove_db(db: Path) -> None:
    """The database with its WAL: a stale -wal or -shm would be read as part
    of the next database made under the same name."""
    for path in (db, db.with_name(db.name + "-wal"), db.with_name(db.name + "-shm")):
        path.unlink(missing_ok=True)


def schema(conn: sqlite3.Connection) -> dict[str, str]:
    """The DDL sqlite_master keeps, by its text without spacing (key) and as
    written (value): without the autoindexes, which have none, and the text
    search's own tables, which its virtual table makes."""
    out: dict[str, str] = {}
    for name, sql in conn.execute("SELECT name, sql FROM sqlite_master WHERE sql IS NOT NULL"):
        if str(name).startswith("symbol_fts_"):
            continue
        flat = re.sub(r"\s*([(),])\s*", r"\1", " ".join(str(sql).split()))
        out[flat] = f"{sql};"
    return out


def schema_version(conn: sqlite3.Connection) -> list[tuple[object, ...]]:
    return conn.execute("SELECT value FROM meta WHERE key = 'schema_version'").fetchall()


def dump(db: Path) -> dict[str, list[tuple[object, ...]]]:
    """Every table's rows, sorted, without the columns a run's time sets."""
    tables = ("file", "symbol", "include", "definition", "relation", "qt_type", "qt_member")
    out: dict[str, list[tuple[object, ...]]] = {}
    # closing(): sqlite3's own `with` only ends a transaction, and a
    # connection left open keeps the WAL of a database the test removes.
    with closing(sqlite3.connect(db)) as conn:
        for table in tables:
            columns = [
                str(row[1])
                for row in conn.execute(f'PRAGMA table_info("{table}")')
                if row[1] not in ("indexed_at", "parse_ms")
            ]
            if not columns:
                raise AssertionError(f"{db} has no table {table}")
            names = ", ".join(f'"{column}"' for column in columns)
            rows = conn.execute(f'SELECT {names} FROM "{table}"').fetchall()
            out[table] = sorted((tuple(cast(tuple[object, ...], row)) for row in rows), key=repr)
        # The text search, by what it finds: its rowids may differ.
        found = conn.execute(
            'SELECT qualified FROM symbol_fts WHERE symbol_fts MATCH ?', ("runs OR calls",)
        ).fetchall()
        out["symbol_fts"] = sorted(tuple(cast(tuple[object, ...], row)) for row in found)
    return out


class IndexTest(unittest.TestCase):
    """One copy of the mini project per test."""

    def setUp(self) -> None:
        self.tmp = Path(tempfile.mkdtemp(prefix="codeindex-index-"))
        self.root = self.tmp / "project"
        shutil.copytree(PROJECT, self.root)
        write_build(self.root)
        self.db = self.tmp / "i.db"

    def tearDown(self) -> None:
        shutil.rmtree(self.tmp, ignore_errors=True)

    def run_index(self, *extra: str, db: Path | None = None) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            [
                BIN,
                "index",
                "--root",
                str(self.root),
                "--build",
                str(self.root / "build"),
                "--db",
                str(db or self.db),
                *extra,
            ],
            capture_output=True,
            text=True,
            timeout=300,
        )

    def index(self, *extra: str, db: Path | None = None) -> Report:
        """A run that must end well; its report."""
        done = self.run_index(*extra, db=db)
        self.assertEqual(done.returncode, 0, done.stderr)
        report = cast(Report, json.loads(done.stdout))
        self.assertEqual(report["errors"], [], done.stderr)
        return report

    def interrupted(self) -> None:
        """A run with one reader stopped by SIGINT after its first unit."""
        process = subprocess.Popen(
            [
                BIN,
                "index",
                "--root",
                str(self.root),
                "--build",
                str(self.root / "build"),
                "--db",
                str(self.db),
                "--jobs",
                "1",
            ],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        assert process.stderr is not None
        seen: list[str] = []
        for line in process.stderr:
            seen.append(line)
            if line.startswith("[1/"):
                process.send_signal(signal.SIGINT)
                break
        out, err = process.communicate(timeout=300)
        self.assertEqual(process.returncode, 130, "".join(seen) + err)
        self.assertTrue(cast(Report, json.loads(out))["interrupted"])

    def query(self, sql: str, *args: object) -> list[tuple[object, ...]]:
        with closing(sqlite3.connect(self.db)) as conn:
            return [tuple(cast(tuple[object, ...], row)) for row in conn.execute(sql, args)]

    def full_dump(self) -> dict[str, list[tuple[object, ...]]]:
        """The dump of a --full run over the same tree, in a new database."""
        fresh = self.tmp / f"full-{len(list(self.tmp.glob('full-*')))}.db"
        self.index("--full", db=fresh)
        return dump(fresh)

    def test_first_run_reads_all(self) -> None:
        report = self.index()
        self.assertEqual(report["reparsed"], 2)
        self.assertEqual(report["skipped"], 0)
        self.assertEqual(
            self.query("SELECT file, brief FROM symbol WHERE qualified = 'A::run'"),
            [("src/a.h", "Runs once.")],
        )

    def test_second_run_reads_nothing(self) -> None:
        self.index()
        report = self.index()
        self.assertEqual(report["reparsed"], 0)
        self.assertEqual(report["skipped"], 2)

    def test_touching_a_cpp_rereads_only_it(self) -> None:
        self.index()
        with (self.root / "src" / "b.cpp").open("a") as out:
            out.write("\nint more() { return callA(); }\n")
        self.assertEqual(self.index()["reparsed"], 1)

    def test_header_change_rereads_includers(self) -> None:
        self.index()
        header = self.root / "src" / "a.h"
        header.write_text(header.read_text().replace("Runs things.", "Runs many things."))
        self.assertEqual(self.index()["reparsed"], 2)
        self.assertEqual(self.query("SELECT brief FROM symbol WHERE qualified = 'A'"), [("Runs many things.",)])

    def test_header_rows_once(self) -> None:
        self.index("--full")
        self.index("--full")
        self.assertEqual(
            self.query(
                "SELECT from_usr, to_usr, kind, file, line FROM relation "
                "GROUP BY from_usr, to_usr, kind, file, line HAVING COUNT(*) > 1"
            ),
            [],
        )
        self.assertEqual(self.query("SELECT usr FROM symbol GROUP BY usr HAVING COUNT(*) > 1"), [])
        self.assertEqual(self.query("SELECT COUNT(*) FROM symbol WHERE qualified = 'A::run'"), [(1,)])

    def test_removed_file(self) -> None:
        self.index()
        (self.root / "src" / "b.cpp").unlink()
        write_build(self.root, ("a.cpp",))
        report = self.index()
        self.assertIn("src/b.cpp", report["removed"])
        for table in ("symbol", "definition", "relation"):
            self.assertEqual(self.query(f'SELECT COUNT(*) FROM "{table}" WHERE file = ?', "src/b.cpp"), [(0,)])
        self.assertEqual(self.query("SELECT COUNT(*) FROM file WHERE path = 'src/b.cpp'"), [(0,)])

    def test_resume_after_kill(self) -> None:
        self.interrupted()
        self.assertEqual(self.index()["reparsed"], 1)
        symbols = self.query("SELECT COUNT(*) FROM symbol")
        fresh = self.tmp / "whole.db"
        self.index(db=fresh)
        with closing(sqlite3.connect(fresh)) as conn:
            self.assertEqual(symbols, conn.execute("SELECT COUNT(*) FROM symbol").fetchall())

    def test_missing_build_says_so(self) -> None:
        (self.root / "build" / "clangd" / "compile_commands.json").unlink()
        done = self.run_index()
        self.assertEqual(done.returncode, 1)
        self.assertIn(ADVICE, done.stderr)

    def test_incremental_equals_full(self) -> None:
        self.index()
        with (self.root / "src" / "b.cpp").open("a") as out:
            out.write("\nint more() { return callA(); }\n")
        self.index()
        self.assertEqual(dump(self.db), self.full_dump(), "after touching a .cpp")

        header = self.root / "src" / "a.h"
        header.write_text(header.read_text().replace("How many times", "How often"))
        self.index()
        self.assertEqual(dump(self.db), self.full_dump(), "after touching the header")

        remove_db(self.db)
        self.interrupted()
        self.index()
        self.assertEqual(dump(self.db), self.full_dump(), "after an interrupted run")

        (self.root / "src" / "b.cpp").unlink()
        write_build(self.root, ("a.cpp",))
        self.index()
        self.assertEqual(dump(self.db), self.full_dump(), "after removing a file")

    def test_metatypes(self) -> None:
        self.index()
        member = "SELECT owner, type, read, is_final FROM qt_member WHERE kind = 'property'"
        self.assertEqual(self.query(member), [("A", "int", "count", 1)])
        self.assertEqual(self.query("SELECT qualified, qml_name, file FROM qt_type"), [("A", "A", "src/a.h")])
        self.index()
        self.assertEqual(self.query("SELECT COUNT(*) FROM qt_member"), [(1,)])

    def test_schema_matches_docmcp_fixture(self) -> None:
        self.index()
        with closing(sqlite3.connect(self.db)) as conn:
            real, version = schema(conn), schema_version(conn)
        with closing(sqlite3.connect(":memory:")) as conn:
            conn.executescript(DOCMCP_SQL.read_text("utf-8"))
            fixture, fixture_version = schema(conn), schema_version(conn)
        ddl = "\n".join(real[key] for key in sorted(real))
        self.assertEqual(sorted(fixture), sorted(real), f"{DOCMCP_SQL} lags a fresh database's schema, which is:\n{ddl}")
        self.assertEqual(fixture_version, version)


if __name__ == "__main__":
    unittest.main()
