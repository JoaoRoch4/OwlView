// SPDX-License-Identifier: BSD-3-Clause
/**
 * The page: it fetches the engine and the interface's files, and starts them.
 * index.html (site.mts) has the elements it names.
 */

import { kinds } from './app/kinds.mts';
import { owlDoubles } from './doubles.mts';

declare global {
  /** Qt's loader (qtloader.js) and the engine's entry (owlview.js). */
  function qtLoad(config: object): Promise<unknown>;
  var owlview_entry: unknown;
  var owlInterface: Uint8Array;
  var owlDoubles: unknown;
  /** For web/src/webgpu/cubeview.cpp: the demo's files, or null; and how it went. */
  var owlDemo: () => Promise<Uint8Array | null>;
  var owlDemoShown: (drawn: boolean) => void;
}

function element(id: string): HTMLElement {
  const found = document.getElementById(id);
  if (found === null) throw new Error(`the page has no #${id}`);
  return found;
}

/** A message over the page; none once the interface is there. */
function say(text: string): void {
  element('status').textContent = text;
  element('loading').hidden = text === '';
}

/** A file, unpacked when the site keeps it packed (site.mts), with its progress. */
async function fetched(name: string, label: string): Promise<Uint8Array<ArrayBuffer>> {
  const packed = document.documentElement.dataset['packed'] !== undefined;
  // As .bin: a host that has never heard of .wasm or .gz still serves it.
  const reply = await fetch(packed ? `${name}.gz.bin` : name, { cache: 'no-cache' });
  if (!reply.ok || reply.body === null) throw new Error(`${name}: ${reply.status}`);
  const whole = Number(reply.headers.get('content-length') ?? 0);
  let got = 0;
  const counted = reply.body.pipeThrough(
    new TransformStream<Uint8Array<ArrayBuffer>, Uint8Array<ArrayBuffer>>({
      transform(piece, to) {
        got += piece.length;
        const share = whole > 0 ? ` ${Math.min(100, Math.round((100 * got) / whole))}%` : '';
        say(`${label}${share}`);
        to.enqueue(piece);
      },
    }),
  );
  const plain = packed ? counted.pipeThrough(new DecompressionStream('gzip')) : counted;
  return new Uint8Array(await new Response(plain).arrayBuffer());
}

/** Only once the cube is opened: they weigh as much as the interface. */
globalThis.owlDemo = async () => {
  element('loading').classList.add('over');
  try {
    const files = await fetched('demo.rcc', 'Baixando o cubo…');
    // Decoding them stops the page a moment: this is on the screen first.
    say('Montando o cubo…');
    await new Promise((done) => requestAnimationFrame(() => setTimeout(done)));
    return files;
  } catch (error) {
    console.error(error);
    return null;
  }
};
globalThis.owlDemoShown = (drawn) => {
  say('');
  if (drawn) console.info('shell: the cube is drawn');
};

async function start(): Promise<void> {
  globalThis.owlDoubles = owlDoubles(kinds, () => {
    say('');
    console.info('shell: on the screen');
  });
  const [engine, files] = await Promise.all([
    fetched('owlview.wasm', 'Baixando o motor…'),
    fetched('interface.rcc', 'Baixando a interface…'),
  ]);
  globalThis.owlInterface = files;
  say('Abrindo…');
  await qtLoad({
    qt: {
      entryFunction: globalThis.owlview_entry,
      containerElements: [element('screen')],
      module: WebAssembly.compile(engine),
      onExit: (exit: { text?: string; code?: number }) =>
        say(`O motor parou: ${exit.text ?? exit.code ?? 'sem motivo'}. Recarregue a página.`),
    },
  });
}

start().catch((error: unknown) => {
  console.error(error);
  say(`Não abriu: ${error instanceof Error ? error.message : String(error)}`);
});
