// SPDX-License-Identifier: BSD-3-Clause
/**
 * Qt's binary resource, what `rcc --binary` writes: files by their path, which
 * QResource::registerResource() then finds at qrc:/<path>.
 */

const FORMAT = 3;
const HEADER = 24;
const NODE = 22;
const DIRECTORY = 2;
/** QLocale::C, "for any language" in a resource. */
const ANY_LANGUAGE = 1;

interface Node {
  readonly name: string;
  readonly children: Map<string, Node>;
  data?: Uint8Array;
}

function hashOf(name: string): number {
  let hash = 0;
  for (let i = 0; i < name.length; ++i) {
    hash = ((hash << 4) + name.charCodeAt(i)) | 0;
    hash ^= (hash & 0xf0000000) >>> 23;
    hash &= 0x0fffffff;
  }
  return hash;
}

function treeOf(files: ReadonlyMap<string, Uint8Array>): Node {
  const root: Node = { name: '', children: new Map() };
  for (const [path, data] of files) {
    let at = root;
    for (const name of path.split('/').filter((part) => part !== '')) {
      let next = at.children.get(name);
      if (next === undefined) {
        next = { name, children: new Map() };
        at.children.set(name, next);
      }
      at = next;
    }
    at.data = data;
  }
  return root;
}

export function pack(files: ReadonlyMap<string, Uint8Array>): Uint8Array {
  // Level by level, each folder's children together and by their hash: how
  // Qt looks one up.
  const order: Node[] = [treeOf(files)];
  const firstChild = new Map<Node, number>();
  for (const node of order) {
    if (node.data !== undefined) continue;
    firstChild.set(node, order.length);
    order.push(
      ...[...node.children.values()].sort((a, b) => hashOf(a.name) - hashOf(b.name)),
    );
  }

  const names = new Map<string, number>();
  let namesSize = 0;
  let dataSize = 0;
  for (const node of order) {
    if (node !== order[0] && !names.has(node.name)) {
      names.set(node.name, namesSize);
      namesSize += 6 + 2 * node.name.length;
    }
    if (node.data !== undefined) dataSize += 4 + node.data.length;
  }

  const dataAt = HEADER;
  const namesAt = dataAt + dataSize;
  const treeAt = namesAt + namesSize;
  const made = new Uint8Array(treeAt + NODE * order.length);
  const out = new DataView(made.buffer);
  made.set([0x71, 0x72, 0x65, 0x73]); // "qres"
  out.setUint32(4, FORMAT);
  out.setUint32(8, treeAt);
  out.setUint32(12, dataAt);
  out.setUint32(16, namesAt);

  for (const [name, at] of names) {
    out.setUint16(namesAt + at, name.length);
    out.setUint32(namesAt + at + 2, hashOf(name));
    for (let i = 0; i < name.length; ++i) {
      out.setUint16(namesAt + at + 6 + 2 * i, name.charCodeAt(i));
    }
  }

  let data = 0;
  order.forEach((node, index) => {
    const at = treeAt + NODE * index;
    out.setUint32(at, names.get(node.name) ?? 0);
    if (node.data === undefined) {
      out.setUint16(at + 4, DIRECTORY);
      out.setUint32(at + 6, node.children.size);
      out.setUint32(at + 10, firstChild.get(node) ?? 0);
    } else {
      out.setUint16(at + 8, ANY_LANGUAGE);
      out.setUint32(at + 10, data);
      out.setUint32(dataAt + data, node.data.length);
      made.set(node.data, dataAt + data + 4);
      data += 4 + node.data.length;
    }
  });
  return made;
}
