// SPDX-License-Identifier: BSD-3-Clause
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { type Socket, Tab } from './tab.mts';

interface Request {
  readonly id: number;
  readonly method: string;
}

/** Chrome's side of a tab: what it does with each request. */
class Chrome extends EventTarget implements Socket {
  private readonly answer: (request: Request, chrome: Chrome) => void;

  constructor(answer: (request: Request, chrome: Chrome) => void) {
    super();
    this.answer = answer;
  }

  send(text: string): void {
    const request = JSON.parse(text) as Request;
    queueMicrotask(() => this.answer(request, this));
  }

  close(): void {
    this.dispatchEvent(new Event('close'));
  }

  says(message: object): void {
    this.dispatchEvent(new MessageEvent('message', { data: JSON.stringify(message) }));
  }
}

const SOON = { timeout: 2000 };

test('closing ends when the tab goes before its answer', SOON, async () => {
  // Chrome 159, now and then: the socket closes 3 ms after the request, and
  // the reply never comes.
  const tab = new Tab(new Chrome((_, chrome) => chrome.close()));
  await tab.close();
});

test('closing ends when the answer comes', SOON, async () => {
  const tab = new Tab(new Chrome(({ id }, chrome) => chrome.says({ id, result: {} })));
  await tab.close();
});

test('each answer goes to its own request', SOON, async () => {
  const asked: Request[] = [];
  const tab = new Tab(
    new Chrome((request, chrome) => {
      asked.push(request);
      // Backwards: the last one asked is the first one answered.
      if (asked.length === 2) {
        for (const { id, method } of asked.reverse()) chrome.says({ id, result: { method } });
      }
    }),
  );
  const both = await Promise.all([tab.send('One'), tab.send('Two')]);
  assert.deepEqual(both, [{ method: 'One' }, { method: 'Two' }]);
});

test("Chrome's own error names the request", SOON, async () => {
  const tab = new Tab(new Chrome(({ id }, chrome) => chrome.says({ id, error: { message: 'no' } })));
  await assert.rejects(tab.send('Page.navigate'), /^Error: Page\.navigate: no$/);
});

test('a request with no answer fails at the limit, by its name', SOON, async () => {
  const tab = new Tab(new Chrome(() => {}), 50);
  await assert.rejects(tab.send('Page.captureScreenshot'), /Page\.captureScreenshot: no answer in 0\.05 s/);
});

test('a tab that goes fails what was asked of it, at once', SOON, async () => {
  const tab = new Tab(new Chrome((_, chrome) => chrome.close()));
  await assert.rejects(tab.send('Page.enable'), /Page\.enable: the tab is gone/);
  await assert.rejects(tab.send('Page.navigate'), /Page\.navigate: the tab is gone/);
});

test('closing a tab that is there and says nothing still ends', SOON, async () => {
  const tab = new Tab(new Chrome(() => {}), 50);
  await assert.rejects(tab.close(), /Page\.close: no answer/);
});
