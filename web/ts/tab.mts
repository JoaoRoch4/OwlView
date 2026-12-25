// SPDX-License-Identifier: BSD-3-Clause
/**
 * A tab of Chrome's, for check.mts: its DevTools protocol, over a WebSocket.
 * Nothing here waits for ever: a request ends with its answer, with the tab
 * gone or after LIMIT. Five runs of the cloud hung on a tab that had closed
 * (2026-12-24 and 25), two of them for their whole 40 minutes.
 */

import { setTimeout as sleep } from 'node:timers/promises';

export type Point = readonly [x: number, y: number];

/** What a tab needs of a WebSocket; the tests stand in one of their own. */
export interface Socket extends EventTarget {
  send(text: string): void;
  close(): void;
}

/** For one request, in ms: the slowest, a picture, takes about a second. */
const LIMIT = 30_000;

interface Message {
  readonly id?: number;
  readonly method?: string;
  readonly params?: Record<string, unknown>;
  readonly result?: Record<string, unknown>;
  readonly error?: { readonly message: string };
}

interface Waiting {
  readonly method: string;
  readonly done: (reply: Message) => void;
  readonly failed: (why: Error) => void;
}

/** What the work gives, or an error that names it once the limit is up. */
async function within<T>(limit: number, name: string, work: Promise<T>): Promise<T> {
  let late: NodeJS.Timeout | undefined;
  const never = new Promise<never>((_, failed) => {
    late = setTimeout(() => failed(new Error(`${name}: no answer in ${limit / 1000} s`)), limit);
  });
  try {
    return await Promise.race([work, never]);
  } finally {
    clearTimeout(late);
  }
}

/** One tab, spoken to in Chrome's DevTools protocol. */
export class Tab {
  readonly said: string[] = [];
  private readonly socket: Socket;
  private readonly limit: number;
  private readonly waiting = new Map<number, Waiting>();
  private last = 0;
  private left = false;

  constructor(socket: Socket, limit = LIMIT) {
    this.socket = socket;
    this.limit = limit;
    socket.addEventListener('close', () => this.leave());
    socket.addEventListener('message', (event) => this.heard(JSON.parse(String((event as MessageEvent).data)) as Message));
  }

  static async open(port: number): Promise<Tab> {
    const reply = await fetch(`http://127.0.0.1:${port}/json/new?about:blank`, {
      method: 'PUT',
      signal: AbortSignal.timeout(LIMIT),
    });
    const { webSocketDebuggerUrl } = (await reply.json()) as { webSocketDebuggerUrl: string };
    const socket = new WebSocket(webSocketDebuggerUrl);
    const opened = new Promise((done, failed) => {
      socket.addEventListener('open', done, { once: true });
      socket.addEventListener('error', () => failed(new Error("the tab didn't open")), { once: true });
    });
    await within(LIMIT, 'the tab', opened);
    return new Tab(socket);
  }

  private heard(message: Message): void {
    if (message.id !== undefined) this.waiting.get(message.id)?.done(message);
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

  /** The socket closed: no answer can come through it any more. */
  get gone(): boolean {
    return this.left;
  }

  private leave(): void {
    this.left = true;
    for (const { method, failed } of this.waiting.values()) failed(new Error(`${method}: the tab is gone`));
  }

  async send(method: string, params: object = {}): Promise<Record<string, unknown>> {
    // A closed WebSocket drops what it is given, and says nothing.
    if (this.gone) throw new Error(`${method}: the tab is gone`);
    this.last += 1;
    const id = this.last;
    const answer = new Promise<Message>((done, failed) => {
      this.waiting.set(id, { method, done, failed });
      this.socket.send(JSON.stringify({ id, method, params }));
    });
    let reply: Message;
    try {
      reply = await within(this.limit, method, answer);
    } finally {
      this.waiting.delete(id);
    }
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

  /** A long press: down for so many ms. */
  async hold([x, y]: Point, ms: number): Promise<void> {
    await this.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y }] });
    await sleep(ms);
    await this.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
  }

  /** Closed is closed: Chrome's socket often goes before its answer gets out. */
  async close(): Promise<void> {
    try {
      await this.send('Page.close');
    } catch (error) {
      if (!this.gone) throw error;
    }
    this.socket.close();
  }
}
