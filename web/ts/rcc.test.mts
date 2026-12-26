// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { test } from 'node:test';
import { bundle, filesOf, MODULES, ROOT } from './bundle.mts';
import { pack } from './rcc.mts';

test('two files in a folder: the header, the tree and the data', () => {
  const made = pack(
    new Map([
      ['a/x.txt', new Uint8Array([1, 2, 3])],
      ['a/y.txt', new Uint8Array([4])],
    ]),
  );
  const out = new DataView(made.buffer);
  assert.equal(new TextDecoder().decode(made.subarray(0, 4)), 'qres');
  assert.equal(out.getUint32(4), 3);
  // The root, "a", and the two files.
  assert.equal((made.length - out.getUint32(8)) / 22, 4);
  // The first file's length, then its bytes.
  assert.equal(out.getUint32(out.getUint32(12)), 3);
  assert.deepEqual([...made.subarray(28, 31)], [1, 2, 3]);
});

test("the app's interface packs", () => {
  assert.ok(bundle().length > 500_000);
});

// One left out is a type like any other to the engine: every call on it fails
// ("Property 'shown' of object FileNames is not a function", 2026-12-26: two
// files in one set_source_files_properties, and neither was found).
test('a file that says pragma Singleton is one in its module', () => {
  for (const module of MODULES) {
    const held = filesOf(module);
    const said = held.qml.filter((file) =>
      /^pragma Singleton$/m.test(readFileSync(join(ROOT, module.folder, file), 'utf8')),
    );
    assert.deepEqual([...held.singletons].sort(), said.sort(), module.uri);
  }
});
