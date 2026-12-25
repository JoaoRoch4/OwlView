// SPDX-License-Identifier: BSD-3-Clause
/**
 * The page while the interface is being changed: the QML is packed again at
 * every load, and the TypeScript is served as it is, so an edit needs only
 * the page reloaded. The engine is the one built (web/build.sh), or a site
 * downloaded: node serve.mts [port].
 */

import { existsSync, readFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { stripTypeScriptTypes } from 'node:module';
import { extname, join, normalize } from 'node:path';
import { gunzipSync } from 'node:zlib';
import { bundle, demo } from './bundle.mts';
import { BUILD, index } from './site.mts';

const TYPES: Readonly<Record<string, string>> = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript',
  '.mjs': 'text/javascript',
  '.wasm': 'application/wasm',
};

/** A file of the engine's, from the build or from a site. */
function engine(name: string): Uint8Array {
  const built = join(BUILD, 'wasm', name);
  if (existsSync(built)) return readFileSync(built);
  const kept = join(BUILD, 'site', name);
  if (existsSync(kept)) return readFileSync(kept);
  return gunzipSync(readFileSync(`${kept}.gz.bin`));
}

/** A module of the page's, its types taken out. */
function script(name: string): Uint8Array {
  const text = readFileSync(join(import.meta.dirname, name.replace(/\.mjs$/, '.mts')), 'utf8');
  return Buffer.from(
    stripTypeScriptTypes(text).replace(/(from '\.[^']*)\.mts'/g, "$1.mjs'"),
  );
}

function answer(path: string): Uint8Array {
  if (path === 'index.html') return Buffer.from(index(false));
  if (path === 'interface.rcc') return bundle();
  if (path === 'demo.rcc') return demo();
  return path.endsWith('.mjs') ? script(path) : engine(path);
}

export interface Server {
  readonly url: string;
  close(): void;
}

/** Serves the page on this machine alone; port 0 is any free one. */
export async function serve(port: number): Promise<Server> {
  const server = createServer((request, reply) => {
    const asked = decodeURIComponent(new URL(request.url ?? '/', 'http://local').pathname);
    const path = normalize(asked === '/' ? '/index.html' : asked).slice(1);
    try {
      const body = answer(path);
      reply.writeHead(200, {
        'content-type': TYPES[extname(path)] ?? 'application/octet-stream',
        'content-length': body.length,
        'cache-control': 'no-store',
      });
      reply.end(body);
    } catch (error) {
      if (path !== 'favicon.ico') {
        console.warn(`${path}: ${error instanceof Error ? error.message : String(error)}`);
      }
      reply.writeHead(404).end();
    }
  });
  await new Promise<void>((done) => server.listen(port, '127.0.0.1', done));
  const held = server.address();
  const at = held !== null && typeof held === 'object' ? held.port : port;
  return { url: `http://127.0.0.1:${at}/`, close: () => server.close() };
}

if (process.argv[1] === import.meta.filename) {
  const { url } = await serve(Number(process.argv[2] ?? 8790));
  console.log(`the interface: ${url} (an edit shows when the page is reloaded)`);
}
