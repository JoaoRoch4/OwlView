// SPDX-License-Identifier: BSD-3-Clause
/**
 * Puts the page together in build/web/site: the engine (web/build.py built
 * it), the interface as it is now and the page. Files alone: any server, or
 * claude.ai, can hold it.
 */

import { cpSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { gzipSync } from 'node:zlib';
import { bundle, demo, ROOT } from './bundle.mts';

export const BUILD = join(ROOT, 'build/web');

export function index(packed: boolean): string {
  return `<!DOCTYPE html>
<html lang="pt-BR"${packed ? ' data-packed' : ''}>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>OwlView: a casca da interface</title>
<meta name="claude:search" content="The interface of OwlView, a media player for Android, running in the browser with invented files: its real QML on Qt for WebAssembly, to look at the screens and tap through them without building the app.">
<style>
  html, body { margin: 0; height: 100%; background: #121212; color: #e0e0e0;
    font: 16px system-ui, sans-serif; overflow: hidden; overscroll-behavior: none; }
  #screen { position: fixed; inset: 0; touch-action: none; }
  #loading { position: fixed; inset: 0; display: grid; place-content: center; text-align: center;
    background: #121212; pointer-events: none; }
  #loading[hidden] { display: none; }
  /* Over the interface, not in its place. */
  #loading.over { background: none; }
</style>
</head>
<body>
<div id="screen"></div>
<div id="loading"><p id="status">Abrindo…</p></div>
<script src="qtloader.js"></script>
<script src="owlview.js"></script>
<script type="module" src="page.mjs"></script>
</body>
</html>
`;
}

function site(): void {
  const out = join(BUILD, 'site');
  rmSync(out, { recursive: true, force: true });
  mkdirSync(out, { recursive: true });
  const engine = join(BUILD, 'wasm');
  for (const file of ['owlview.js', 'qtloader.js']) cpSync(join(engine, file), join(out, file));
  cpSync(join(BUILD, 'page'), out, { recursive: true });
  const pack = (name: string, data: Uint8Array): void => {
    const packed = gzipSync(data, { level: 9 });
    writeFileSync(join(out, `${name}.gz.bin`), packed);
    console.log(`${name}: ${(packed.length / 1e6).toFixed(1)} MB (${(data.length / 1e6).toFixed(1)} unpacked)`);
  };
  pack('owlview.wasm', readFileSync(join(engine, 'owlview.wasm')));
  pack('interface.rcc', bundle());
  pack('demo.rcc', demo());
  writeFileSync(join(out, 'index.html'), index(true));
  console.log(`the page: ${out}`);
}

if (process.argv[1] === import.meta.filename) site();
