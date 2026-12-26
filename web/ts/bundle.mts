// SPDX-License-Identifier: BSD-3-Clause
/**
 * The app's interface files as they are in the repository right now, packed
 * for the engine: the three QML modules with their icons, and the texts.
 * Which files a module has is what its CMakeLists.txt says, as in the app.
 */

import { readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { pack } from './rcc.mts';

export const ROOT = join(import.meta.dirname, '..', '..');

interface Module {
  readonly uri: string;
  readonly folder: string;
}
export const MODULES: readonly Module[] = [
  { uri: 'Ui', folder: 'qml/ui' },
  { uri: 'MediaControls', folder: 'qml/controls' },
  { uri: 'Config', folder: 'qml/config' },
];

/** Where qt_add_qml_module() puts a module in the app's resources. */
const MODULES_AT = 'qt/qml';

export function filesOf(module: Module): { qml: string[]; other: string[]; singletons: Set<string> } {
  const text = readFileSync(join(ROOT, module.folder, 'CMakeLists.txt'), 'utf8').replace(
    /#.*$/gm,
    '',
  );
  const named = [...text.matchAll(/"([^"\s]+\.\w+)"/g)].map((found) => found[1] ?? '');
  const singletons = new Set<string>();
  // One call may name several files.
  for (const found of text.matchAll(
    /set_source_files_properties\(([^()]+?)\sPROPERTIES\s+QT_QML_SINGLETON_TYPE\s+true/gi,
  )) {
    for (const file of (found[1] ?? '').trim().split(/\s+/)) singletons.add(file);
  }
  // The shaders are compiled into the engine (web/CMakeLists.txt).
  return {
    qml: named.filter((file) => file.endsWith('.qml')),
    other: named.filter((file) => /\.(svg|png)$/.test(file)),
    singletons,
  };
}

/** The Qt modules the QML imports that the engine wasn't linked with. */
export function missingImports(sources: Iterable<string>): string[] {
  const importsOf = (text: string): string[] =>
    [...text.matchAll(/^\s*import\s+(Qt[\w.]*)/gm)].map((found) => found[1] ?? '');
  const linked = new Set(importsOf(readFileSync(join(ROOT, 'web/src/imports.qml'), 'utf8')));
  // The shell's own (mediaplayer.h), and what the engine has by itself.
  linked.add('QtMultimedia');
  const missing = new Set<string>();
  for (const text of sources) {
    for (const name of importsOf(text)) if (!linked.has(name)) missing.add(name);
  }
  return [...missing].sort();
}

/**
 * What the app says where it can't draw the demo's cube, and what a page says:
 * there it is WebGPU that is missing (web/src/webgpu).
 */
const NO_CUBE: readonly (readonly [app: string, page: string])[] = [
  ['This needs OpenGL ES 3.2', 'This browser has no WebGPU: open the page in Chrome'],
  ['Isto precisa do OpenGL ES 3.2', 'Este navegador não tem WebGPU: abra a página no Chrome'],
];

function asInAPage(text: string): string {
  return NO_CUBE.reduce((said, [app, page]) => said.replaceAll(app, page), text);
}

/** The QML as the phone runs it: the page's system is "wasm". */
function asOnThePhone(text: string): string {
  return asInAPage(text.replaceAll('Qt.platform.os === "android"', 'true'));
}

export function bundle(): Uint8Array {
  const files = new Map<string, Uint8Array>();
  const sources: string[] = [];
  for (const module of MODULES) {
    const at = `${MODULES_AT}/${module.uri}`;
    const held = filesOf(module);
    const types: string[] = [];
    for (const file of [...held.qml, ...held.other]) {
      const data = readFileSync(join(ROOT, module.folder, file));
      if (!file.endsWith('.qml')) {
        files.set(`${at}/${file}`, data);
        continue;
      }
      const text = asOnThePhone(data.toString('utf8'));
      files.set(`${at}/${file}`, Buffer.from(text));
      sources.push(text);
      const name = file.slice(file.lastIndexOf('/') + 1, -'.qml'.length);
      types.push(`${held.singletons.has(file) ? 'singleton ' : ''}${name} 1.0 ${file}`);
    }
    const qmldir = [`module ${module.uri}`, `prefer :/${at}/`, ...types, ''].join('\n');
    files.set(`${at}/qmldir`, Buffer.from(qmldir));
    // A folder of the module's sees the whole module (CMake's QTP0004).
    const folders = new Set(held.qml.map((file) => file.slice(0, Math.max(0, file.lastIndexOf('/')))));
    for (const folder of folders) {
      if (folder === '') continue;
      files.set(`${at}/${folder}/qmldir`, Buffer.from(`prefer :/${at}/\n`));
    }
  }
  const missing = missingImports(sources);
  if (missing.length > 0) {
    console.warn(`web/src/imports.qml lacks ${missing.join(', ')}: add it and build the engine`);
  }
  for (const file of readdirSync(join(ROOT, 'i18n'))) {
    if (!file.endsWith('.ts')) continue;
    files.set(`i18n/${file}`, Buffer.from(asInAPage(readFileSync(join(ROOT, 'i18n', file), 'utf8'))));
  }
  const licences = 'src/presentation/ui/licences';
  for (const file of readdirSync(join(ROOT, licences))) {
    files.set(`credits/licences/${file}`, readFileSync(join(ROOT, licences, file)));
  }
  return pack(files);
}

/** What the demo's cube is made of, for the page to bring when it is opened. */
export function demo(): Uint8Array {
  const textures = 'src/presentation/demo/textures';
  const files = new Map<string, Uint8Array>();
  for (const file of readdirSync(join(ROOT, textures))) {
    if (/\.(jpg|hdr)$/.test(file)) files.set(`demo/${file}`, readFileSync(join(ROOT, textures, file)));
  }
  files.set('demo/cube.wgsl', readFileSync(join(ROOT, 'web/src/webgpu/cube.wgsl')));
  return pack(files);
}
