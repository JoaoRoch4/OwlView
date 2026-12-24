// SPDX-License-Identifier: BSD-3-Clause
/**
 * Opens the page in a Chrome with no window, taps its way through the screens
 * and keeps a picture of each in build/web/shots: red when the interface
 * doesn't come up or its QML gives an error. Chrome's own protocol, and
 * nothing to install: node check.mts [part of a screen's name], with $CHROME
 * or google-chrome.
 */

import { type ChildProcess, spawn } from 'node:child_process';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { serve } from './serve.mts';
import { BUILD } from './site.mts';

type Point = readonly [x: number, y: number];
interface Screen {
  readonly name: string;
  /** Where to tap from the home screen, one after another. */
  readonly taps: readonly Point[];
  readonly sideways?: boolean;
  /** Before the first tap, in ms: the files come a little after the rest. */
  readonly wait?: number;
}

/**
 * A screen behind the rail's button, counted from the top. Tapped early: the
 * rail folds by itself after 5 s (HomeRail.qml), and on a slow machine a later
 * tap fell on the picture under it.
 */
const rail = (name: string, at: number): Screen => ({ name, taps: [[18, 28 + 40 * at]], wait: 700 });
const SCREENS: readonly Screen[] = [
  { name: '01-home', taps: [] },
  { name: '02-home-sideways', taps: [], sideways: true },
  rail('03-folders', 2),
  rail('04-playlists', 3),
  rail('05-search', 4),
  rail('06-tags', 5),
  rail('07-lists', 6),
  rail('08-files', 7),
  rail('09-downloads', 8),
  rail('10-settings', 11),
  rail('11-info', 12),
  { name: '12-player', taps: [[180, 110], [180, 400]] },
  { name: '13-player-sideways', taps: [[180, 170], [400, 120]], sideways: true },
];
const TROUBLE = /qrc:.*(Error|not a type|Unable to assign|Cannot (read|assign|call|find)|unavailable|non-existent)|shell: .*Error|has no property|didn't load/;
/** Nothing here holds a picture: a tap went astray (ScenePreview, app/player.mts). */
const HELD = 'shell: a picture is held';
const ON_SCREEN = 'shell: on the screen';

interface Message {
  readonly id?: number;
  readonly method?: string;
  readonly params?: Record<string, unknown>;
  readonly result?: Record<string, unknown>;
  readonly error?: { readonly message: string };
}

/** One tab, spoken to in Chrome's DevTools protocol. */
class Tab {
  readonly said: string[] = [];
  private readonly socket: WebSocket;
  private readonly waiting = new Map<number, (reply: Message) => void>();
  private last = 0;

  private constructor(socket: WebSocket) {
    this.socket = socket;
    socket.addEventListener('message', (event) => this.heard(JSON.parse(String(event.data)) as Message));
  }

  static async open(port: number): Promise<Tab> {
    const reply = await fetch(`http://127.0.0.1:${port}/json/new?about:blank`, { method: 'PUT' });
    const { webSocketDebuggerUrl } = (await reply.json()) as { webSocketDebuggerUrl: string };
    const socket = new WebSocket(webSocketDebuggerUrl);
    await new Promise((done, failed) => {
      socket.addEventListener('open', done, { once: true });
      socket.addEventListener('error', failed, { once: true });
    });
    return new Tab(socket);
  }

  private heard(message: Message): void {
    if (message.id !== undefined) this.waiting.get(message.id)?.(message);
    if (message.method === 'Runtime.consoleAPICalled') {
      const args = message.params?.['args'] as readonly { value?: unknown; description?: string }[];
      this.said.push(args.map((one) => String(one.value ?? one.description ?? '')).join(' '));
    }
    if (message.method === 'Runtime.exceptionThrown') {
      const { exception, text } = message.params?.['exceptionDetails'] as {
        text: string;
        exception?: { description?: string };
      };
      this.said.push(`shell: Error ${exception?.description ?? text}`);
    }
  }

  async send(method: string, params: object = {}): Promise<Record<string, unknown>> {
    this.last += 1;
    const id = this.last;
    const reply = await new Promise<Message>((done) => {
      this.waiting.set(id, done);
      this.socket.send(JSON.stringify({ id, method, params }));
    });
    this.waiting.delete(id);
    if (reply.error !== undefined) throw new Error(`${method}: ${reply.error.message}`);
    return reply.result ?? {};
  }

  /** Down and up in one go: waiting between them on a slow machine is a hold. */
  async tap([x, y]: Point): Promise<void> {
    await Promise.all([
      this.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y }] }),
      this.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] }),
    ]);
  }

  async close(): Promise<void> {
    await this.send('Page.close');
    this.socket.close();
  }
}

async function look(port: number, url: string, screen: Screen, shots: string): Promise<string[]> {
  const tab = await Tab.open(port);
  await tab.send('Runtime.enable');
  await tab.send('Page.enable');
  const [width, height] = screen.sideways === true ? [802, 360] : [360, 802];
  await tab.send('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: 1, mobile: true });
  await tab.send('Emulation.setTouchEmulationEnabled', { enabled: true });
  await tab.send('Page.navigate', { url });
  for (let tries = 0; tries < 300 && !tab.said.includes(ON_SCREEN); ++tries) await sleep(200);
  const trouble: string[] = [];
  if (!tab.said.includes(ON_SCREEN)) trouble.push("the interface didn't come up");
  await sleep(screen.wait ?? 2500);
  for (const at of screen.taps) {
    await tab.tap(at);
    await sleep(1200);
  }
  // Whatever was still coming, or folding.
  await sleep(1500);
  const { data } = await tab.send('Page.captureScreenshot');
  writeFileSync(join(shots, `${screen.name}.png`), Buffer.from(String(data), 'base64'));
  trouble.push(...tab.said.filter((line) => TROUBLE.test(line) || line === HELD));
  await tab.close();
  return trouble;
}

/** Chrome's debugging port, which it writes to its stderr. */
async function portOf(chrome: ChildProcess): Promise<number> {
  return new Promise((done, failed) => {
    let text = '';
    chrome.stderr?.on('data', (piece: Buffer) => {
      text += piece.toString();
      const found = /ws:\/\/127\.0\.0\.1:(\d+)\//.exec(text);
      if (found !== null) done(Number(found[1]));
    });
    chrome.on('error', failed);
    chrome.on('exit', () => failed(new Error(`Chrome didn't start: ${text}`)));
  });
}

async function main(): Promise<void> {
  const shots = join(BUILD, 'shots');
  rmSync(shots, { recursive: true, force: true });
  mkdirSync(shots, { recursive: true });
  const profile = mkdtempSync(join(tmpdir(), 'owlview-shell-'));
  const server = await serve(0);
  const chrome = spawn(
    process.env['CHROME'] ?? 'google-chrome',
    [
      '--headless',
      '--no-sandbox',
      '--remote-debugging-port=0',
      `--user-data-dir=${profile}`,
      '--accept-lang=pt-BR',
      '--use-gl=angle',
      '--use-angle=swiftshader',
      '--enable-unsafe-swiftshader',
    ],
    { stdio: ['ignore', 'ignore', 'pipe'] },
  );
  let failed = false;
  try {
    const port = await portOf(chrome);
    // Two at a time, each in its own tab: they are drawn by the CPU.
    const only = process.argv[2] ?? '';
    const left = SCREENS.filter((one) => one.name.includes(only));
    const work = async (): Promise<void> => {
      for (let screen = left.shift(); screen !== undefined; screen = left.shift()) {
        const trouble = new Set(await look(port, server.url, screen, shots));
        console.log(`${trouble.size === 0 ? 'ok ' : 'BAD'} ${screen.name}`);
        for (const line of trouble) console.log(`    ${line.trim()}`);
        failed ||= trouble.size > 0;
      }
    };
    await Promise.all([work(), work()]);
  } finally {
    const gone = new Promise((done) => chrome.once('exit', done));
    chrome.kill();
    await gone;
    server.close();
    // Chrome's own children can still be writing there.
    rmSync(profile, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
  }
  process.exitCode = failed ? 1 : 0;
}

await main();
