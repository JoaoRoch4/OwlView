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
import { type Point, Tab } from './tab.mts';

interface Screen {
  readonly name: string;
  /** Where to tap from the home screen, one after another. */
  readonly taps: readonly Point[];
  /** Held once those are done. */
  readonly hold?: Point;
  /** What the page says when that has worked. */
  readonly says?: string;
  /** Tapped once it has said so. */
  readonly after?: readonly Point[];
  readonly sideways?: boolean;
  /** Then the phone is turned, with the page open. */
  readonly turned?: boolean;
  /** Before the first tap, in ms: the files come a little after the rest. */
  readonly wait?: number;
}

/**
 * A screen behind the rail's button, counted from the top. Tapped early: the
 * rail folds by itself after 5 s (HomeRail.qml), and on a slow machine a later
 * tap fell on the picture under it.
 */
const rail = (name: string, at: number): Screen => ({ name, taps: [[18, 28 + 40 * at]], wait: 700 });
/**
 * The first card, then the video, for its controls. On the card's middle: a
 * little to the right its three dots open a menu, and for a day this showed
 * that menu, and passed.
 */
const PLAYER = { taps: [[120, 125], [180, 400]], says: 'shell: a file is open' } as const;
/** The demo's cube, by Dawn: a hold on the line of the info that says WebGPU. */
const cube = (name: string, after: readonly Point[]): Screen => ({
  ...rail(name, 12),
  hold: [240, 350],
  says: 'shell: the cube is drawn',
  after,
});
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
  { name: '12-player', ...PLAYER },
  { name: '13-player-sideways', ...PLAYER, taps: [[180, 170], [400, 120]], sideways: true },
  cube('14-cube-glass', []),
  cube('15-cube-stone', [[84, 28]]),
  { name: '16-home-turned', taps: [], turned: true },
  { name: '17-player-turned', ...PLAYER, turned: true },
];
const TROUBLE = /the cube isn't drawn|qrc:.*(Error|not a type|Unable to assign|Cannot (read|assign|call|find)|unavailable|non-existent)|shell: .*Error|has no property|didn't load/;
/** Nothing here holds a picture: a tap went astray (ScenePreview, app/player.mts). */
const HELD = 'shell: a picture is held';
const ON_SCREEN = 'shell: on the screen';

/** How much of the page the interface covers, or nothing when it is all of it. */
const UNCOVERED = `(() => {
  const inside = (node) => [...node.querySelectorAll('*')].flatMap((one) =>
    one.shadowRoot ? inside(one.shadowRoot) : one.localName === 'canvas' ? [one] : []);
  const boxes = inside(document).map((one) => one.getBoundingClientRect());
  const whole = boxes.some((box) => box.width === innerWidth && box.height === innerHeight);
  return whole ? '' : boxes.map((box) => box.width + 'x' + box.height) + ' of ' + innerWidth + 'x' + innerHeight;
})()`;

async function look(port: number, url: string, screen: Screen, shots: string): Promise<string[]> {
  const tab = await Tab.open(port);
  await tab.send('Runtime.enable');
  await tab.send('Page.enable');
  const size = (width: number, height: number): Promise<object> =>
    tab.send('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: 1, mobile: true });
  await (screen.sideways === true ? size(802, 360) : size(360, 802));
  await tab.send('Emulation.setTouchEmulationEnabled', { enabled: true });
  await tab.send('Page.navigate', { url });
  for (let tries = 0; tries < 300 && !tab.gone && !tab.said.includes(ON_SCREEN); ++tries) await sleep(200);
  const trouble: string[] = [];
  if (!tab.said.includes(ON_SCREEN)) trouble.push("the interface didn't come up");
  await sleep(screen.wait ?? 2500);
  for (const at of screen.taps) {
    await tab.tap(at);
    await sleep(1200);
  }
  if (screen.hold !== undefined) await tab.hold(screen.hold, 1200);
  if (screen.says !== undefined) {
    const line = screen.says;
    for (let tries = 0; tries < 150 && !tab.gone && !tab.said.includes(line); ++tries) await sleep(200);
    if (!tab.said.includes(line)) trouble.push(`it never said "${line}"`);
  }
  for (const at of screen.after ?? []) {
    await tab.tap(at);
    await sleep(1200);
  }
  if (screen.turned === true) await size(802, 360);
  // Whatever was still coming, or folding.
  await sleep(1500);
  const { data } = await tab.send('Page.captureScreenshot');
  writeFileSync(join(shots, `${screen.name}.png`), Buffer.from(String(data), 'base64'));
  const { result } = await tab.send('Runtime.evaluate', { expression: UNCOVERED });
  const uncovered = (result as { value?: unknown }).value;
  if (uncovered !== '') trouble.push(`the interface doesn't cover the page: ${uncovered}`);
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
      // WebGPU by the CPU too: Chrome has it only where it draws with Vulkan.
      '--enable-unsafe-webgpu',
      '--use-webgpu-adapter=swiftshader',
      '--enable-features=Vulkan',
      '--use-vulkan=swiftshader',
    ],
    { stdio: ['ignore', 'ignore', 'pipe'] },
  );
  // From the start: it may be gone long before the end, or never have come.
  const gone = new Promise((done) => chrome.once('exit', done).once('error', done));
  let failed = false;
  try {
    const port = await portOf(chrome);
    // Two at a time, each in its own tab: they are drawn by the CPU.
    const only = process.argv[2] ?? '';
    const left = SCREENS.filter((one) => one.name.includes(only));
    const work = async (): Promise<void> => {
      for (let screen = left.shift(); screen !== undefined; screen = left.shift()) {
        // A tab in trouble is that screen's, and the others are still seen.
        const trouble = new Set(await look(port, server.url, screen, shots).catch((why: unknown) => [String(why)]));
        console.log(`${trouble.size === 0 ? 'ok ' : 'BAD'} ${screen.name}`);
        for (const line of trouble) console.log(`    ${line.trim()}`);
        failed ||= trouble.size > 0;
      }
    };
    await Promise.all([work(), work()]);
  } finally {
    chrome.kill();
    await gone;
    server.close();
    try {
      rmSync(profile, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
    } catch (error) {
      // Chrome's own children can still be writing there: a folder left in
      // /tmp says nothing about the page.
      console.warn(String(error));
    }
  }
  process.exitCode = failed ? 1 : 0;
}

await main();
