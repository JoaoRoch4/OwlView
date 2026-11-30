-- The code index's database (codeindex/, openSqlite) for docmcp's tests: the
-- schema exactly as codeindex creates it (codeindex/tests/test_index.py's
-- test_schema_matches_docmcp_fixture compares the two), then the lamp of
-- codeindex's own fixture (codeindex/tests/fixtures/src/lamp.h and
-- desklamp.h), with a property and a signal from moc's metatypes.

CREATE TABLE IF NOT EXISTS "meta" ("key" TEXT NOT NULL, "value" TEXT NOT NULL, PRIMARY KEY ("key"));
CREATE TABLE IF NOT EXISTS "file" ("path" TEXT NOT NULL, "hash" TEXT NOT NULL, "kind" TEXT NOT NULL, "parse_ms" INTEGER NOT NULL, "indexed_at" INTEGER NOT NULL, PRIMARY KEY ("path"));
CREATE TABLE IF NOT EXISTS "symbol" ("usr" TEXT NOT NULL, "kind" TEXT NOT NULL, "name" TEXT NOT NULL, "qualified" TEXT NOT NULL, "signature" TEXT NOT NULL, "access" TEXT NOT NULL, "parent_usr" TEXT NOT NULL, "file" TEXT NOT NULL, "line" INTEGER NOT NULL, "is_static" INTEGER NOT NULL, "is_virtual" INTEGER NOT NULL, "is_const" INTEGER NOT NULL, "is_override" INTEGER NOT NULL, "brief" TEXT NOT NULL, "doc" TEXT NOT NULL, PRIMARY KEY ("usr"));
CREATE TABLE IF NOT EXISTS "include" ("tu" TEXT NOT NULL, "header" TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS "definition" ("usr" TEXT NOT NULL, "file" TEXT NOT NULL, "line" INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS "relation" ("from_usr" TEXT NOT NULL, "to_usr" TEXT NOT NULL, "to_name" TEXT NOT NULL, "kind" TEXT NOT NULL, "file" TEXT NOT NULL, "line" INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS "qt_type" ("qualified" TEXT NOT NULL, "qml_name" TEXT NOT NULL, "file" TEXT NOT NULL, "line" INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS "qt_member" ("owner" TEXT NOT NULL, "kind" TEXT NOT NULL, "name" TEXT NOT NULL, "type" TEXT NOT NULL, "read" TEXT NOT NULL, "write" TEXT NOT NULL, "notify" TEXT NOT NULL, "file" TEXT NOT NULL, "line" INTEGER NOT NULL, "constant" INTEGER NOT NULL, "is_final" INTEGER NOT NULL);
CREATE VIRTUAL TABLE IF NOT EXISTS "symbol_fts" USING fts5(
         qualified, brief, doc, content='symbol', content_rowid='rowid');
CREATE INDEX IF NOT EXISTS "symbol_name" ON "symbol"("name");
CREATE INDEX IF NOT EXISTS "symbol_file" ON "symbol"("file");
CREATE INDEX IF NOT EXISTS "relation_to" ON "relation"("to_usr");
CREATE INDEX IF NOT EXISTS "relation_from" ON "relation"("from_usr");
CREATE INDEX IF NOT EXISTS "relation_file" ON "relation"("file");

-- The rows.

INSERT INTO "meta" VALUES ('schema_version', '1'), ('indexed_at', '1796000000');

INSERT INTO "file" VALUES
  ('src/lamp.h', '00000000000000000000000000000001', 'header', 0, 1796000000),
  ('src/desklamp.h', '00000000000000000000000000000002', 'header', 0, 1796000000),
  ('src/lamp.cpp', '00000000000000000000000000000003', 'source', 120, 1796000000);

INSERT INTO "include" VALUES ('src/lamp.cpp', 'src/lamp.h'), ('src/lamp.cpp', 'src/desklamp.h');

INSERT INTO "symbol" VALUES
  ('c:@S@Lamp', 'class', 'Lamp', 'Lamp', 'class Lamp : public QObject', '', '', 'src/lamp.h', 7, 0, 0, 0, 0,
   'The light.', 'The light. Kept in `lamp/<id>.json`.'),
  ('c:@S@DeskLamp', 'class', 'DeskLamp', 'DeskLamp', 'class DeskLamp : public Lamp', '', '', 'src/desklamp.h', 7, 0, 0, 0, 0,
   'A lamp for a desk.', 'A lamp for a desk.'),
  ('c:@S@Lamp@F@glow#I#', 'method', 'glow', 'Lamp::glow', 'void glow(int ms)', 'public', 'c:@S@Lamp', 'src/lamp.h', 12, 0, 0, 0, 0,
   'Glows once for `ms` milliseconds.', 'Glows once for `ms` milliseconds.'),
  ('c:@S@Lamp@F@glow#I#I#', 'method', 'glow', 'Lamp::glow', 'void glow(int ms, int times)', 'public', 'c:@S@Lamp', 'src/lamp.h', 14, 0, 0, 0, 0,
   'Glows `times` times.', 'Glows `times` times. Each lasts `ms` milliseconds.'),
  ('c:@S@Lamp@F@event#I#', 'method', 'event', 'Lamp::event', 'bool event(int e) override', 'public', 'c:@S@Lamp', 'src/lamp.h', 15, 0, 1, 0, 1,
   '', ''),
  ('c:@S@Lamp@F@levelChanged#I#', 'method', 'levelChanged', 'Lamp::levelChanged', 'void levelChanged(int level)', 'public', 'c:@S@Lamp', 'src/lamp.h', 17, 0, 0, 0, 0,
   'The level moved.', 'The level moved.'),
  ('c:@S@Lamp@FI@level_', 'field', 'level_', 'Lamp::level_', 'int level_ = 0', 'private', 'c:@S@Lamp', 'src/lamp.h', 20, 0, 0, 0, 0,
   'The level, 0 to 100.', 'The level, 0 to 100.'),
  ('c:lamp.cpp@aN@S@Glow', 'struct', 'Glow', '(anonymous namespace)::Glow', 'struct Glow', '', 'c:lamp.cpp@aN', 'src/lamp.cpp', 3, 0, 0, 0, 0,
   'One glow in flight.', 'One glow in flight.'),
  ('c:@F@lampCount#', 'function', 'lampCount', 'lampCount', 'int lampCount()', '', '', 'src/lamp.h', 24, 0, 0, 0, 0,
   'How many lamps exist.', 'How many lamps exist.');

INSERT INTO "definition" VALUES
  ('c:@S@Lamp@F@glow#I#', 'src/lamp.cpp', 5),
  ('c:@S@Lamp@F@glow#I#I#', 'src/lamp.cpp', 7),
  ('c:@S@Lamp@F@event#I#', 'src/lamp.cpp', 9);

INSERT INTO "relation" VALUES
  ('c:@S@Lamp', '', 'QObject', 'base', 'src/lamp.h', 7),
  ('c:@S@DeskLamp', 'c:@S@Lamp', 'Lamp', 'base', 'src/desklamp.h', 7),
  ('c:@S@Lamp@F@event#I#', '', 'QObject::event', 'override', 'src/lamp.h', 15),
  ('c:@S@Lamp@F@glow#I#I#', 'c:@S@Lamp@F@glow#I#', 'Lamp::glow', 'calls', 'src/lamp.cpp', 8);

INSERT INTO "qt_type" VALUES ('Lamp', 'Lamp', 'src/lamp.h', 7);

INSERT INTO "qt_member" VALUES
  ('Lamp', 'property', 'level', 'int', 'level', 'setLevel', 'levelChanged', 'src/lamp.h', 9, 0, 1),
  ('Lamp', 'signal', 'levelChanged(int level)', 'void', '', '', '', 'src/lamp.h', 17, 0, 0);

INSERT INTO "symbol_fts"("symbol_fts") VALUES ('rebuild');
