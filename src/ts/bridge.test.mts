// The protocol's tests, under Node's own runner (`npm test`): what
// tests/tst_scriptbridge.cpp checked of the C++ protocol before it moved here,
// case by case, plus what the move added (bytes in and out of the C++ side as
// Latin-1 strings, the event for the notification). The transport and the
// real engine (Qt's V4) are tst_scriptbridge's.

import assert from 'node:assert/strict'
import { describe, test } from 'node:test'

import {
  API,
  MAX_BODY,
  MAX_HEAD,
  MAX_TITLE,
  type BridgeRequest,
  type Reply,
  type Surface,
  feed,
  newParser,
  refusal,
  respond,
  route,
  routeOn,
  sameSecret,
  toHttp,
} from './bridge.mts'

const TOKEN = 's3cr3t-token_ABC'
const AUTH = `Bearer ${TOKEN}`

interface Order {
  url: string
  referer: string
  title: string
  reduce: boolean
}

// The managers' stand-in: what was asked of it, and what it answers.
class FakeApp implements BridgeApp {
  orders: Order[] = []
  // Each order's post: its page and the gallery-dl JSON, '' and '' for none.
  posts: Array<{ url: string; json: string }> = []
  nextId = 7
  states = new Map<number, BridgeDownloadState>()
  version(): string {
    return '1.2.3'
  }
  queueDownload(url: string, referer: string, title: string, reduce: boolean, postUrl: string, postJson: string): number {
    this.orders.push({ url, referer, title, reduce })
    this.posts.push({ url: postUrl, json: postJson })
    return this.nextId
  }
  downloadState(id: number): BridgeDownloadState | null {
    return this.states.get(id) ?? null
  }
  // Each login asked to keep; the key kept when it has an api_key, the
  // cookie when it has a user_id (BoardLogins' checks, roughly).
  logins: Array<{ site: string; apiKey: string; cookie: string }> = []
  saveLogin(site: string, apiKey: string, cookie: string): number {
    this.logins.push({ site, apiKey, cookie })
    return (apiKey.includes('api_key=') ? 1 : 0) | (cookie.includes('user_id=') ? 2 : 0)
  }
  // Each line of the script's log the app was given.
  scriptLines: Array<{ time: number; level: string; text: string }> = []
  scriptLog(time: number, level: string, text: string): void {
    this.scriptLines.push({ time, level, text })
  }
  // What the app has of each post, by "<site> <id>"; 'none' for the rest.
  known = new Map<string, AppPostKnown>()
  asked: string[] = []
  knownPost(site: string, id: string, md5: string): AppPostKnown {
    this.asked.push(md5 ? `${site} ${id} ${md5}` : `${site} ${id}`)
    return this.known.get(`${site} ${id}`) ?? this.known.get(md5) ?? 'none'
  }
  // The downloads under way, which a cancel stops; each id asked.
  running = new Set<number>()
  cancelAsked: number[] = []
  cancelDownload(id: number): boolean {
    this.cancelAsked.push(id)
    return this.running.delete(id)
  }
}

// A download as the app first lists it.
function state(fields: Partial<BridgeDownloadState> = {}): BridgeDownloadState {
  return { status: 'queued', progress: -1, file: '', error: '', reduce: null, ...fields }
}

function request(method: string, path: string, body = '', authorization = AUTH): BridgeRequest {
  return { method, path, authorization, body }
}

function json(reply: Reply): Record<string, unknown> {
  return JSON.parse(reply.body) as Record<string, unknown>
}

// The raw request, as curl or Firefox send it.
function wire(head: string, body = ''): string {
  const length = body === '' ? '' : `Content-Length: ${body.length}\r\n`
  return `${head}${length}\r\n${body}`
}

// Text as the C++ side hands it over: its UTF-8 bytes, one character each.
function bytes(text: string): string {
  return Buffer.from(text, 'utf8').toString('latin1')
}

// The managers' stand-in with a debug part, as the debug app hands it over:
// its state answers, the rest isn't these tests'.
function withDebug(): FakeApp & { debug: DebugApp } {
  const debug: DebugApp = {
    state: () => '{"memory":{"rssKb":1}}',
    log: () => '{"lines":[],"last":0}',
    tree: () => '{"items":[],"truncated":false}',
    gesture: () => '{"endsInMs":0}',
    find: () => '{"missing":true}',
    command: () => '{"done":true}',
    systemMissing: () => '',
  }
  return Object.assign(new FakeApp(), { debug })
}

describe('the parser', () => {
  test('parses a whole request', () => {
    const parser = newParser()
    const result = feed(
      parser,
      wire(
        'POST /v1/download HTTP/1.1\r\nHost: 127.0.0.1:8745\r\n' +
          'Authorization: Bearer abc\r\nContent-Type: application/json\r\n',
        '{"url":"https://x/y.mp4"}',
      ),
    )
    assert.equal(result, 'complete')
    assert.deepEqual(parser.request, {
      method: 'POST',
      path: '/v1/download',
      query: '',
      authorization: 'Bearer abc',
      body: '{"url":"https://x/y.mp4"}',
    })
  })

  // TCP hands the request over in pieces of any size, down to one byte.
  test('parses a request arriving byte by byte', () => {
    const all = wire('POST /v1/download HTTP/1.1\r\nAuthorization: Bearer abc\r\n', '{"reduce":true}')
    const parser = newParser()
    for (let i = 0; i < all.length - 1; ++i) assert.equal(feed(parser, all.charAt(i)), 'incomplete')
    assert.equal(feed(parser, all.slice(-1)), 'complete')
    assert.equal(parser.request.body, '{"reduce":true}')
  })

  test('waits for the whole body', () => {
    const parser = newParser()
    assert.equal(feed(parser, 'POST /v1/download HTTP/1.1\r\nContent-Length: 10\r\n\r\n12345'), 'incomplete')
    assert.equal(feed(parser, '67890extra'), 'complete')
    assert.equal(parser.request.body, '1234567890')
  })

  test('header names and values are loose', () => {
    const parser = newParser()
    assert.equal(
      feed(parser, 'GET /v1/status HTTP/1.0\r\nAUTHORIZATION:   Bearer abc  \r\ncontent-length: 0\r\n\r\n'),
      'complete',
    )
    assert.equal(parser.request.authorization, 'Bearer abc')
  })

  // A header value loses ASCII blanks only, as QByteArray::trimmed() did:
  // 0xA0 is a byte like any other (String.prototype.trim() would drop it).
  test('trims ASCII blanks only', () => {
    const parser = newParser()
    feed(parser, 'GET /v1/status HTTP/1.1\r\nAuthorization: \tBearer abc\xa0\r\n\r\n')
    assert.equal(parser.request.authorization, 'Bearer abc\xa0')
  })

  test('accepts bare line feeds', () => {
    const parser = newParser()
    assert.equal(feed(parser, 'GET /v1/status HTTP/1.1\nAuthorization: x\n\n'), 'complete')
    assert.equal(parser.request.authorization, 'x')
  })

  // The query never reaches the router: no token in the URL.
  test('keeps the query apart from the path', () => {
    const parser = newParser()
    feed(parser, 'GET /v1/status?token=abc HTTP/1.1\r\n\r\n')
    assert.equal(parser.request.path, '/v1/status')
    assert.equal(parser.request.query, 'token=abc')
    const fragment = newParser()
    feed(fragment, 'GET /v1/status#x HTTP/1.1\r\n\r\n')
    assert.equal(fragment.request.path, '/v1/status')
    assert.equal(fragment.request.query, '')
    const both = newParser()
    feed(both, 'GET /debug/log?since=3#top HTTP/1.1\r\n\r\n')
    assert.equal(both.request.query, 'since=3')
  })

  test('a token in the query never lets a request in', () => {
    const reply = route({ method: 'GET', path: '/v1/status', query: `token=${TOKEN}`, authorization: '', body: '' }, TOKEN, null)
    assert.equal(reply.status, 401)
  })

  const badHeads: Record<string, string> = {
    garbage: 'GARBAGE\r\n\r\n',
    'no slash': 'GET v1/status HTTP/1.1\r\n\r\n',
    absolute: 'GET http://127.0.0.1:8745/v1/status HTTP/1.1\r\n\r\n',
    'http/2': 'GET / HTTP/2.0\r\n\r\n',
    'two spaces': 'GET  / HTTP/1.1\r\n\r\n',
    'no colon': 'GET / HTTP/1.1\r\nHost\r\n\r\n',
    'space before colon': 'GET / HTTP/1.1\r\nHost : x\r\n\r\n',
    folded: 'GET / HTTP/1.1\r\nA: b\r\n c\r\n\r\n',
    'blank head': '\r\n\r\n',
  }
  for (const [name, head] of Object.entries(badHeads)) {
    test(`refuses a bad request line: ${name}`, () => {
      const parser = newParser()
      assert.equal(feed(parser, head), 'bad')
      assert.equal(refusal(parser).status, 400)
      assert.notEqual(parser.error, '')
    })
  }

  const badLengths: Record<string, string> = {
    letters: 'Content-Length: ten\r\n',
    negative: 'Content-Length: -1\r\n',
    empty: 'Content-Length: \r\n',
    conflicting: 'Content-Length: 2\r\nContent-Length: 3\r\n',
    chunked: 'Transfer-Encoding: chunked\r\n',
    'two authorizations': 'Authorization: a\r\nAuthorization: b\r\n',
  }
  for (const [name, headers] of Object.entries(badLengths)) {
    test(`refuses a bad Content-Length: ${name}`, () => {
      assert.equal(feed(newParser(), `POST /v1/download HTTP/1.1\r\n${headers}\r\n`), 'bad')
    })
  }

  test('the same Content-Length twice is fine', () => {
    assert.equal(
      feed(newParser(), 'POST /v1/download HTTP/1.1\r\nContent-Length: 2\r\nContent-Length: 2\r\n\r\nab'),
      'complete',
    )
  })

  // Refused from the header, before any of the body is kept.
  test('refuses a body past the cap', () => {
    const parser = newParser()
    assert.equal(feed(parser, `POST /v1/download HTTP/1.1\r\nContent-Length: ${MAX_BODY + 1}\r\n\r\n`), 'tooLarge')
    assert.equal(refusal(parser).status, 413)
    // Further bytes change nothing.
    assert.equal(feed(parser, 'x'), 'tooLarge')
  })

  // Past twelve digits the length is over the cap whatever its value.
  test('refuses an endless Content-Length', () => {
    const parser = newParser()
    assert.equal(feed(parser, 'POST / HTTP/1.1\r\nContent-Length: 0000000000000\r\n\r\n'), 'tooLarge')
  })

  test('takes a body at the cap', () => {
    const parser = newParser()
    assert.equal(feed(parser, wire('POST /v1/download HTTP/1.1\r\n', 'a'.repeat(MAX_BODY))), 'complete')
    assert.equal(parser.request.body.length, MAX_BODY)
  })

  test('refuses endless headers', () => {
    let head = 'GET /v1/status HTTP/1.1\r\n'
    while (head.length <= MAX_HEAD) head += 'X-Filler: abcdef\r\n'
    const parser = newParser()
    assert.equal(feed(parser, head), 'tooLarge')
    assert.equal(refusal(parser).status, 413)
  })

  // The blank line within the cap is enough, whatever comes after it.
  test('takes a head that ends at the cap', () => {
    let head = 'GET /v1/status HTTP/1.1\r\n'
    while (head.length < MAX_HEAD - 20) head += 'X: y\r\n'
    head += `X: ${'z'.repeat(MAX_HEAD - head.length - 7)}\r\n\r\n`
    assert.equal(head.length, MAX_HEAD)
    assert.equal(feed(newParser(), head), 'complete')
  })
})

describe('the token', () => {
  test('sameSecret compares whole values', () => {
    assert.ok(sameSecret('abc', 'abc'))
    assert.ok(!sameSecret('abc', 'abd'))
    assert.ok(!sameSecret('abc', 'abcd'))
    assert.ok(!sameSecret('abcd', 'abc'))
    assert.ok(!sameSecret('', 'abc'))
  })

  const wrong: Record<string, string> = {
    missing: '',
    wrong: 'Bearer nope',
    prefix: 'Bearer s3cr3t',
    longer: `${AUTH}x`,
    'no scheme': TOKEN,
    basic: `Basic ${TOKEN}`,
    'bearer alone': 'Bearer',
  }
  for (const [name, authorization] of Object.entries(wrong)) {
    test(`refuses a missing or wrong token: ${name}`, () => {
      const app = new FakeApp()
      const reply = route(request('GET', '/v1/status', '', authorization), TOKEN, app)
      assert.equal(reply.status, 401)
      assert.equal(json(reply).ok, false)
      assert.notEqual(json(reply).error, '')
      // Nothing reaches the managers.
      const post = route(
        request('POST', '/v1/download', '{"url":"https://x/y.mp4","reduce":false}', authorization),
        TOKEN,
        app,
      )
      assert.equal(post.status, 401)
      assert.deepEqual(app.orders, [])
    })
  }

  test('takes the right token, the scheme in any case', () => {
    const app = new FakeApp()
    assert.equal(route(request('GET', '/v1/status'), TOKEN, app).status, 200)
    assert.equal(route(request('GET', '/v1/status', '', `bearer   ${TOKEN}`), TOKEN, app).status, 200)
  })

  // No token set yet: nothing gets in, not even an empty one.
  test('an empty token lets nothing in', () => {
    const app = new FakeApp()
    assert.equal(route(request('GET', '/v1/status', '', 'Bearer '), '', app).status, 401)
    assert.equal(route(request('GET', '/v1/status', '', ''), '', app).status, 401)
  })
})

describe('the routes', () => {
  // The script's log in the app (the user, 2026-12-16: "Crie uma janela de
  // log do script"): each line kept, in order, at most 50 a request.
  // A page's posts at once (the user, 2026-12-16: "Faz o app já baixar 4
  // posts de uma vez", "Seria melhor o app guardar todos os links e baixar
  // por conta própria"): each one queued as /v1/download queues it, the
  // queue then downloading as many at once as it does.
  test('posts queues each post in order, its page standing in for a missing url', () => {
    const app = new FakeApp()
    let next = 20
    app.queueDownload = (url, referer, title, reduce, postUrl, postJson) => {
      app.orders.push({ url, referer, title, reduce })
      app.posts.push({ url: postUrl, json: postJson })
      return next++
    }
    const posts = [
      { post: { url: 'https://rule34.xxx/index.php?page=post&s=view&id=11', site: 'rule34.xxx', id: '11' },
        url: 'https://api-cdn.rule34.xxx/images/1/a.jpg', referer: 'https://rule34.xxx/' },
      { post: { url: 'https://rule34.xxx/index.php?page=post&s=view&id=12', site: 'rule34.xxx', id: '12' } },
    ]
    const reply = route(request('POST', '/v1/posts', JSON.stringify({ posts })), TOKEN, app)
    assert.equal(reply.status, 202)
    assert.equal(reply.event, 'queued')
    assert.deepEqual(json(reply), { ok: true, ids: [20, 21] })
    assert.deepEqual(app.orders, [
      { url: 'https://api-cdn.rule34.xxx/images/1/a.jpg', referer: 'https://rule34.xxx/', title: 'rule34 11', reduce: false },
      { url: 'https://rule34.xxx/index.php?page=post&s=view&id=12', referer: '', title: 'rule34 12', reduce: false },
    ])
    assert.equal(app.posts[1]?.url, 'https://rule34.xxx/index.php?page=post&s=view&id=12')
    assert.deepEqual(JSON.parse(app.posts[1]?.json ?? ''), { category: 'rule34', id: '12' })
  })

  // What the app has of a page's posts (the script, 2.9.0: the ✓ on the
  // thumbnails already in the app): one answer per post, in order; a post
  // that isn't one answers 'none' without asking the app.
  test('known answers each post in order, none for a malformed one', () => {
    const app = new FakeApp()
    app.known.set('rule34.xxx 11', 'saved')
    app.known.set('rule34.xxx 12', 'queued')
    app.known.set('gelbooru.com 13', 'failed')
    const posts = [
      { site: 'rule34.xxx', id: '11' },
      { site: 'rule34.xxx', id: '12' },
      { site: 'gelbooru.com', id: '13' },
      { site: 'rule34.xxx', id: '14' },
      { site: 'not a host', id: '15' },
      { site: 'rule34.xxx', id: 'has space' },
      { site: 'rule34.xxx' },
      'nope',
    ]
    const reply = route(request('POST', '/v1/known', JSON.stringify({ posts })), TOKEN, app)
    assert.equal(reply.status, 200)
    assert.equal(reply.event, 'known')
    assert.deepEqual(json(reply), { ok: true, known: ['saved', 'queued', 'failed', 'none', 'none', 'none', 'none', 'none'] })
    assert.deepEqual(app.asked, ['rule34.xxx 11', 'rule34.xxx 12', 'gelbooru.com 13', 'rule34.xxx 14'])
  })

  // The file's md5, when the script knows it (the thumbnail's name): the
  // app answers 'saved' for a file it has under any post (the user,
  // 2026-12-22: "faz ele mandar um ping pro app para ver se o MD5 já foi
  // baixado"). One that isn't 32 hex digits is left out.
  test('known passes on the md5, lowercase, and leaves out a malformed one', () => {
    const app = new FakeApp()
    const md5 = '0123456789abcdef0123456789abcdef'
    app.known.set(md5, 'saved')
    const posts = [
      { site: 'rule34.xxx', id: '21', md5 },
      { site: 'rule34.xxx', id: '22', md5: md5.toUpperCase() },
      { site: 'rule34.xxx', id: '23', md5: 'not one' },
      { site: 'rule34.xxx', id: '24', md5: 42 },
    ]
    const reply = route(request('POST', '/v1/known', JSON.stringify({ posts })), TOKEN, app)
    assert.deepEqual(json(reply), { ok: true, known: ['saved', 'saved', 'none', 'none'] })
    assert.deepEqual(app.asked, [`rule34.xxx 21 ${md5}`, `rule34.xxx 22 ${md5}`, 'rule34.xxx 23', 'rule34.xxx 24'])
  })

  test('known refuses a bad body, more than 500 posts and GET; 404 for an app without it', () => {
    const app = new FakeApp()
    const many = Array.from({ length: 501 }, (_, i) => ({ site: 'rule34.xxx', id: String(i) }))
    assert.equal(route(request('POST', '/v1/known', JSON.stringify({ posts: many })), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/known', JSON.stringify({ posts: many.slice(0, 500) })), TOKEN, app).status, 200)
    assert.equal(route(request('POST', '/v1/known', '{}'), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/known', '[]'), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/known', 'not json'), TOKEN, app).status, 400)
    assert.equal(route(request('GET', '/v1/known'), TOKEN, app).status, 405)
    const bare = new FakeApp() as BridgeApp
    Object.defineProperty(bare, 'knownPost', { value: undefined })
    assert.equal(route(request('POST', '/v1/known', '{"posts":[]}'), TOKEN, bare).status, 404)
  })

  // Downloads stopped from the script (2.9.0's "cancel" of a page's posts):
  // each id asked once, and the reply counts the ones that stopped.
  test('cancel stops each download asked and counts the ones that stopped', () => {
    const app = new FakeApp()
    app.running = new Set([20, 21, 22])
    const reply = route(request('POST', '/v1/cancel', JSON.stringify({ ids: [20, 22, 99, 20, 0, -1, 1.5, '21'] })), TOKEN, app)
    assert.equal(reply.status, 200)
    assert.equal(reply.event, 'cancelled')
    assert.deepEqual(json(reply), { ok: true, cancelled: 2 })
    assert.deepEqual(app.cancelAsked, [20, 22, 99])
    assert.deepEqual([...app.running], [21])
  })

  test('cancel refuses a bad body, more than 500 ids and GET; 404 for an app without it', () => {
    const app = new FakeApp()
    const many = Array.from({ length: 501 }, (_, i) => i + 1)
    assert.equal(route(request('POST', '/v1/cancel', JSON.stringify({ ids: many })), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/cancel', '{}'), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/cancel', '{"ids":"1"}'), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/cancel', 'not json'), TOKEN, app).status, 400)
    assert.equal(route(request('GET', '/v1/cancel'), TOKEN, app).status, 405)
    assert.deepEqual(app.cancelAsked, [])
    const bare = new FakeApp() as BridgeApp
    Object.defineProperty(bare, 'cancelDownload', { value: undefined })
    assert.equal(route(request('POST', '/v1/cancel', '{"ids":[1]}'), TOKEN, bare).status, 404)
  })

  test('posts answers 0 for a post it refused and keeps the order; refuses a bad body', () => {
    const app = new FakeApp()
    const good = { post: { url: 'https://rule34.xxx/p', site: 'rule34.xxx', id: '5' } }
    const posts = [{ post: { url: 'ftp://x', site: 'rule34.xxx', id: '1' } }, good, { post: good.post, url: 'not a link' }, 'nope']
    assert.deepEqual(json(route(request('POST', '/v1/posts', JSON.stringify({ posts })), TOKEN, app)), { ok: true, ids: [0, 7, 0, 0] })
    assert.equal(app.orders.length, 1)
    const many = Array.from({ length: 201 }, () => good)
    assert.equal(route(request('POST', '/v1/posts', JSON.stringify({ posts: many })), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/posts', '{}'), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/posts', 'not json'), TOKEN, app).status, 400)
    assert.equal(route(request('GET', '/v1/posts', ''), TOKEN, app).status, 405)
    assert.equal(app.orders.length, 1)
  })

  test('log keeps the script lines', () => {
    const app = new FakeApp()
    const lines = [
      { time: 1000, level: 'info', text: 'feed: 42 cards' },
      { time: 2000, level: 'warn', text: 'video: decoder busy' },
    ]
    const reply = route(request('POST', '/v1/log', JSON.stringify({ lines })), TOKEN, app)
    assert.equal(reply.status, 200)
    assert.equal(reply.event, 'log')
    assert.deepEqual(json(reply), { ok: true, kept: 2 })
    assert.deepEqual(app.scriptLines, lines)
  })

  test('log drops what is past 50 or malformed, refuses a bad body', () => {
    const app = new FakeApp()
    const many = Array.from({ length: 60 }, (_, i) => ({ time: i, level: 'debug', text: `line ${i}` }))
    assert.deepEqual(json(route(request('POST', '/v1/log', JSON.stringify({ lines: many })), TOKEN, app)), { ok: true, kept: 50 })
    assert.equal(app.scriptLines.length, 50)
    assert.equal(app.scriptLines[49]?.text, 'line 49')
    const mixed = [
      { time: 1, level: 'loud', text: 'a' },
      { time: 'x', level: 'info', text: 'b' },
      { time: 2, level: 'error', text: 3 },
      { time: 3, level: 'error', text: 'kept' },
      'nope',
    ]
    assert.deepEqual(json(route(request('POST', '/v1/log', JSON.stringify({ lines: mixed })), TOKEN, app)), { ok: true, kept: 1 })
    assert.equal(app.scriptLines[50]?.text, 'kept')
    assert.equal(route(request('POST', '/v1/log', '{}'), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/log', '[]'), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/log', 'not json'), TOKEN, app).status, 400)
    assert.equal(route(request('GET', '/v1/log'), TOKEN, app).status, 405)
    assert.equal(route(request('POST', '/v1/log', '{"lines":[]}', 'Bearer nope'), TOKEN, app).status, 401)
    assert.equal(app.scriptLines.length, 51)
  })

  test('log is 404 in an app without it', () => {
    const app = new FakeApp() as BridgeApp
    const without: BridgeApp = { version: app.version, queueDownload: app.queueDownload, downloadState: app.downloadState }
    assert.equal(route(request('POST', '/v1/log', '{"lines":[]}'), TOKEN, without).status, 404)
  })

  // The script's board login: the app keeps it and says what it kept.
  test('login keeps the board key and cookie', () => {
    const app = new FakeApp()
    const body = JSON.stringify({ site: 'rule34.xxx', apiKey: ' &api_key=ab&user_id=1 ', cookie: 'r34_uid=1' })
    const reply = route(request('POST', '/v1/login', body), TOKEN, app)
    assert.equal(reply.status, 200)
    assert.equal(reply.event, 'login')
    assert.deepEqual(json(reply), { ok: true, apiKey: true, cookie: false })
    assert.deepEqual(app.logins, [{ site: 'rule34.xxx', apiKey: '&api_key=ab&user_id=1', cookie: 'r34_uid=1' }])
  })

  test('login leaves out what it lacks, refuses a bad body', () => {
    const app = new FakeApp()
    const only = route(request('POST', '/v1/login', JSON.stringify({ site: 'rule34.xxx' })), TOKEN, app)
    assert.deepEqual(json(only), { ok: true, apiKey: false, cookie: false })
    assert.deepEqual(app.logins, [{ site: 'rule34.xxx', apiKey: '', cookie: '' }])
    assert.equal(route(request('POST', '/v1/login', JSON.stringify({ site: 'a b' })), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/login', JSON.stringify({ site: 'x.y', apiKey: 3 })), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/v1/login', '[]'), TOKEN, app).status, 400)
    assert.equal(route(request('GET', '/v1/login'), TOKEN, app).status, 405)
    assert.equal(route(request('POST', '/v1/login', '{"site":"x.y"}', 'Bearer nope'), TOKEN, app).status, 401)
    assert.equal(app.logins.length, 1)
  })

  test('status says who answers', () => {
    const reply = route(request('GET', '/v1/status'), TOKEN, new FakeApp())
    assert.equal(reply.status, 200)
    assert.deepEqual(json(reply), { ok: true, app: 'QtMediaPlayer', version: '1.2.3', api: API })
    assert.equal(API, 1)
  })

  // A browser's preflight carries no token: refused as a method all the same.
  for (const method of ['OPTIONS', 'PUT', 'DELETE', 'HEAD', 'get']) {
    test(`refuses ${method} before the token`, () => {
      for (const authorization of ['', AUTH]) {
        const reply = route(request(method, '/v1/download', '', authorization), TOKEN, new FakeApp())
        assert.equal(reply.status, 405)
        assert.equal(json(reply).ok, false)
        assert.ok(toHttp(reply).includes('\r\nAllow: GET, POST\r\n'))
      }
    })
  }

  const wrongMethods: Array<[string, string, string]> = [
    ['POST', '/v1/status', 'GET'],
    ['GET', '/v1/download', 'POST'],
    ['POST', '/v1/download/7', 'GET'],
  ]
  for (const [method, path, allow] of wrongMethods) {
    test(`a wrong method on a route: ${method} ${path}`, () => {
      const app = new FakeApp()
      app.states.set(7, state())
      const reply = route(request(method, path), TOKEN, app)
      assert.equal(reply.status, 405)
      assert.ok(toHttp(reply).includes(`\r\nAllow: ${allow}\r\n`))
      assert.deepEqual(app.orders, [])
    })
  }

  const unknown: Record<string, string> = {
    root: '/',
    other: '/v1/other',
    'trailing slash': '/v1/status/',
    v2: '/v2/status',
    'no id': '/v1/download/',
    letters: '/v1/download/abc',
    negative: '/v1/download/-7',
    zero: '/v1/download/0',
    huge: '/v1/download/99999999999999999999',
    'ten digits': '/v1/download/1000000007',
    'unknown id': '/v1/download/8',
    deeper: '/v1/download/7/x',
  }
  for (const [name, path] of Object.entries(unknown)) {
    test(`an unknown route is 404: ${name}`, () => {
      const app = new FakeApp()
      app.states.set(7, state())
      const reply = route(request('GET', path), TOKEN, app)
      assert.equal(reply.status, 404)
      assert.equal(json(reply).ok, false)
      assert.notEqual(json(reply).error, '')
    })
  }

  // A bad id is a missing download before it is a wrong method.
  test('a bad id is 404 whatever the method', () => {
    assert.equal(route(request('POST', '/v1/download/abc'), TOKEN, new FakeApp()).status, 404)
  })

  test('queues a download', () => {
    const app = new FakeApp()
    const reply = route(
      request(
        'POST',
        '/v1/download',
        '{"url":"https://api-cdn-mp4.rule34.xxx/images/1/a.mp4","referer":"https://rule34.xxx/",' +
          '"title":"rule34   1234567","reduce":true}',
      ),
      TOKEN,
      app,
    )
    assert.equal(reply.status, 202)
    assert.deepEqual(json(reply), { ok: true, id: 7 })
    assert.deepEqual(app.orders, [
      {
        url: 'https://api-cdn-mp4.rule34.xxx/images/1/a.mp4',
        referer: 'https://rule34.xxx/',
        title: 'rule34 1234567',
        reduce: true,
      },
    ])
  })

  // referer and title may be left out; reduce false by default.
  test('optional fields may be missing', () => {
    const app = new FakeApp()
    assert.equal(route(request('POST', '/v1/download', '{"url":"http://x/y.webm"}'), TOKEN, app).status, 202)
    assert.deepEqual(app.orders, [{ url: 'http://x/y.webm', referer: '', title: '', reduce: false }])
    // Null as missing, and fields the contract doesn't name are let through.
    const body = '{"url":"http://x/y.webm","referer":null,"title":null,"reduce":false,"position":0}'
    assert.equal(route(request('POST', '/v1/download', body), TOKEN, app).status, 202)
  })

  test('links are trimmed, the scheme in any case', () => {
    const app = new FakeApp()
    const body = '{"url":"  HTTPS://user@x.y:8080/a b?c#d ","referer":"http://[::1]/","reduce":false}'
    assert.equal(route(request('POST', '/v1/download', body), TOKEN, app).status, 400)
    const fine = '{"url":"  HTTPS://user@x.y:8080/a?c#d ","referer":"http://[::1]/","reduce":false}'
    assert.equal(route(request('POST', '/v1/download', fine), TOKEN, app).status, 202)
    assert.equal(app.orders[0]?.url, 'HTTPS://user@x.y:8080/a?c#d')
    assert.equal(app.orders[0]?.referer, 'http://[::1]/')
  })

  // The post the script read (the contract's AppPost), as the gallery-dl
  // JSON the app already reads: the site's host as gallery-dl's category.
  test('a post with its tags', () => {
    const app = new FakeApp()
    const post = {
      url: 'https://rule34.xxx/index.php?page=post&s=view&id=1234567',
      site: 'rule34.xxx',
      id: '1234567',
      tags: { artist: ['an_artist'], character: ['a', 'b'], copyright: [], metadata: ['animated'], general: ['blue_sky', 'two words', ''] },
      rating: 'Explicit',
      source: 'https://www.pixiv.net/artworks/1',
    }
    const body = JSON.stringify({ url: 'https://x/y.mp4', reduce: false, post })
    assert.equal(route(request('POST', '/v1/download', body), TOKEN, app).status, 202)
    assert.equal(app.posts[0]?.url, post.url)
    assert.deepEqual(JSON.parse(app.posts[0]?.json ?? 'null'), {
      category: 'rule34',
      id: '1234567',
      source: 'https://www.pixiv.net/artworks/1',
      rating: 'Explicit',
      tags_artist: 'an_artist',
      tags_character: 'a b',
      tags_copyright: '',
      tags_metadata: 'animated',
      // A name with a space can't go in a list split on spaces; an empty one goes.
      tags_general: 'blue_sky two_words',
    })
  })

  // Without tags the app asks gallery-dl: no rating either, and a missing
  // kind or a source that isn't a link is left out.
  test('a post without its tags', () => {
    const app = new FakeApp()
    const send = (post: unknown): unknown => {
      route(request('POST', '/v1/download', JSON.stringify({ url: 'https://x/y.mp4', reduce: false, post })), TOKEN, app)
      return JSON.parse(app.posts.pop()?.json ?? 'null')
    }
    const page = 'https://gelbooru.com/index.php?page=post&s=view&id=9'
    assert.deepEqual(send({ url: page, site: 'www.gelbooru.com', id: '9', rating: 'safe' }), { category: 'gelbooru', id: '9' })
    assert.deepEqual(send({ url: page, site: 'gelbooru.com', id: '9', source: 'not a link' }), { category: 'gelbooru', id: '9' })
    assert.deepEqual(send({ url: page, site: 'gelbooru.com', id: '9', tags: { general: ['x'] } }), {
      category: 'gelbooru',
      id: '9',
      tags_artist: '',
      tags_character: '',
      tags_copyright: '',
      tags_metadata: '',
      tags_general: 'x',
    })
  })

  test('no post, or a null one: none to the app', () => {
    const app = new FakeApp()
    route(request('POST', '/v1/download', '{"url":"https://x/y.mp4"}'), TOKEN, app)
    route(request('POST', '/v1/download', '{"url":"https://x/y.mp4","post":null}'), TOKEN, app)
    assert.deepEqual(app.posts, [
      { url: '', json: '' },
      { url: '', json: '' },
    ])
  })

  const badDownloads: Record<string, string> = {
    empty: '',
    'not JSON': 'url=https://x/y.mp4',
    array: '[]',
    null: 'null',
    'no url': '{"reduce":false}',
    'empty url': '{"url":"","reduce":false}',
    ftp: '{"url":"ftp://x/y.mp4","reduce":false}',
    javascript: '{"url":"javascript:alert(1)","reduce":false}',
    file: '{"url":"file:///sdcard/x.mp4","reduce":false}',
    'no host': '{"url":"https:///y.mp4","reduce":false}',
    'no slashes': '{"url":"https:x/y.mp4","reduce":false}',
    'bad port': '{"url":"https://x:99999/y.mp4","reduce":false}',
    'control character': '{"url":"https://x/y\\u0001.mp4","reduce":false}',
    'bad referer': '{"url":"https://x/y.mp4","referer":"site","reduce":false}',
    'referer as number': '{"url":"https://x/y.mp4","referer":5,"reduce":false}',
    'title as number': '{"url":"https://x/y.mp4","title":5,"reduce":false}',
    'reduce as text': '{"url":"https://x/y.mp4","reduce":"yes"}',
    'reduce as null': '{"url":"https://x/y.mp4","reduce":null}',
    'post as text': '{"url":"https://x/y.mp4","post":"rule34 1"}',
    'post as array': '{"url":"https://x/y.mp4","post":[]}',
    'post without url': '{"url":"https://x/y.mp4","post":{"site":"rule34.xxx","id":"1"}}',
    'post url not a link': '{"url":"https://x/y.mp4","post":{"url":"rule34","site":"rule34.xxx","id":"1"}}',
    'post without site': '{"url":"https://x/y.mp4","post":{"url":"https://rule34.xxx/","id":"1"}}',
    'post site not a host': '{"url":"https://x/y.mp4","post":{"url":"https://rule34.xxx/","site":"a b","id":"1"}}',
    'post without id': '{"url":"https://x/y.mp4","post":{"url":"https://rule34.xxx/","site":"rule34.xxx"}}',
    'post id as number': '{"url":"https://x/y.mp4","post":{"url":"https://rule34.xxx/","site":"rule34.xxx","id":1}}',
    'post id with a space': '{"url":"https://x/y.mp4","post":{"url":"https://rule34.xxx/","site":"rule34.xxx","id":"1 2"}}',
    'post tags as array': '{"url":"https://x/y.mp4","post":{"url":"https://rule34.xxx/","site":"rule34.xxx","id":"1","tags":[]}}',
    'post tag kind as text':
      '{"url":"https://x/y.mp4","post":{"url":"https://rule34.xxx/","site":"rule34.xxx","id":"1","tags":{"general":"a b"}}}',
    'post tag as number':
      '{"url":"https://x/y.mp4","post":{"url":"https://rule34.xxx/","site":"rule34.xxx","id":"1","tags":{"general":[5]}}}',
    'post rating as number': '{"url":"https://x/y.mp4","post":{"url":"https://rule34.xxx/","site":"rule34.xxx","id":"1","rating":5}}',
    'post source as number': '{"url":"https://x/y.mp4","post":{"url":"https://rule34.xxx/","site":"rule34.xxx","id":"1","source":5}}',
    'url as number': '{"url":5}',
    'not UTF-8': '{"url":"https://x/y.mp4","title":"\xff"}',
    'a lone surrogate': `{"url":"https://x/y.mp4","title":"${'\xed\xa0\x80'}"}`,
    'overlong UTF-8': `{"url":"https://x/y.mp4","title":"${'\xc0\xaf'}"}`,
    'cut UTF-8': '{"url":"https://x/y.mp4","title":"\xe2\x82"}',
  }
  for (const [name, body] of Object.entries(badDownloads)) {
    test(`refuses a bad download: ${name}`, () => {
      const app = new FakeApp()
      const reply = route(request('POST', '/v1/download', body), TOKEN, app)
      assert.equal(reply.status, 400)
      assert.equal(json(reply).ok, false)
      assert.notEqual(json(reply).error, '')
      assert.deepEqual(app.orders, [])
    })
  }

  // The body is UTF-8: the title reaches the app as text.
  test('reads the body as UTF-8', () => {
    const app = new FakeApp()
    const body = bytes('{"url":"https://x/y.mp4","title":"ação 🦊 €"}')
    assert.equal(route(request('POST', '/v1/download', body), TOKEN, app).status, 202)
    assert.equal(app.orders[0]?.title, 'ação 🦊 €')
  })

  // Whitespace runs become one space, control characters go, and the title
  // stops at MAX_TITLE without splitting a character in two.
  test('titles are cleaned and cut', () => {
    const app = new FakeApp()
    const send = (title: string): string => {
      const body = JSON.stringify({ url: 'https://x/y.mp4', title, reduce: false })
      route(request('POST', '/v1/download', bytes(body)), TOKEN, app)
      return app.orders.pop()?.title ?? '(none)'
    }
    assert.equal(send('  a\t\n b\u0001c\u009f  '), 'a bc')
    assert.equal(send('x'.repeat(MAX_TITLE + 10)).length, MAX_TITLE)
    const cut = send(`${'x'.repeat(MAX_TITLE - 1)}🦊`)
    assert.equal(cut, 'x'.repeat(MAX_TITLE - 1))
  })

  test('a refused queue is 500', () => {
    const app = new FakeApp()
    app.nextId = 0
    assert.equal(route(request('POST', '/v1/download', '{"url":"https://x/y.mp4"}'), TOKEN, app).status, 500)
  })

  test('no app is 500, after the token', () => {
    assert.equal(route(request('GET', '/v1/status'), TOKEN, null).status, 500)
    assert.equal(route(request('GET', '/v1/status', '', ''), TOKEN, null).status, 401)
  })

  // The C++ side failing is a reply too, never an exception into the transport.
  test('an app that throws is 500', () => {
    const app = new FakeApp()
    app.version = () => {
      throw new Error('boom')
    }
    const reply = route(request('GET', '/v1/status'), TOKEN, app)
    assert.equal(reply.status, 500)
    assert.equal(json(reply).ok, false)
    assert.match(String(json(reply).error), /boom/)
  })

  // Under way: no file, error nor reduce in the reply.
  test('the state of a download under way', () => {
    const app = new FakeApp()
    app.states.set(7, state({ status: 'running', progress: 0.25 }))
    const reply = route(request('GET', '/v1/download/7'), TOKEN, app)
    assert.equal(reply.status, 200)
    assert.deepEqual(json(reply), { ok: true, id: 7, status: 'running', progress: 0.25 })
  })

  test('the state of a done download with its conversion', () => {
    const app = new FakeApp()
    const file = '/storage/emulated/0/Download/a [a].mp4'
    app.states.set(7, state({ status: 'done', progress: 1, file, reduce: { status: 'running', progress: 0.5 } }))
    assert.deepEqual(json(route(request('GET', '/v1/download/7'), TOKEN, app)), {
      ok: true,
      id: 7,
      status: 'done',
      progress: 1,
      file,
      reduce: { status: 'running', progress: 0.5 },
    })
  })

  test('the state of a failed download', () => {
    const app = new FakeApp()
    app.states.set(3, state({ status: 'failed', error: 'HTTP Error 403: Forbidden' }))
    assert.deepEqual(json(route(request('GET', '/v1/download/3'), TOKEN, app)), {
      ok: true,
      id: 3,
      status: 'failed',
      progress: -1,
      error: 'HTTP Error 403: Forbidden',
    })
  })

  // A progress the app doesn't know as a number is unknown.
  test('a progress that is no number is -1', () => {
    const app = new FakeApp()
    app.states.set(1, state({ progress: Number.NaN, reduce: { status: 'running', progress: Number.POSITIVE_INFINITY } }))
    const body = json(route(request('GET', '/v1/download/1'), TOKEN, app))
    assert.equal(body.progress, -1)
    assert.deepEqual(body.reduce, { status: 'running', progress: -1 })
  })

  const jobs: AppJobStatus[] = ['queued', 'running', 'done', 'failed', 'cancelled']
  for (const status of jobs) {
    test(`every status has its name: ${status}`, () => {
      const app = new FakeApp()
      app.states.set(1, state({ status }))
      assert.equal(json(route(request('GET', '/v1/download/1'), TOKEN, app)).status, status)
    })
  }

  const conversions: Array<AppJobStatus | 'waiting' | 'fits'> = [
    'waiting',
    'fits',
    'queued',
    'running',
    'done',
    'failed',
    'cancelled',
  ]
  for (const status of conversions) {
    test(`every conversion has its name: ${status}`, () => {
      const app = new FakeApp()
      app.states.set(1, state({ status: 'done', reduce: { status, progress: -1 } }))
      assert.deepEqual(json(route(request('GET', '/v1/download/1'), TOKEN, app)).reduce, { status, progress: -1 })
    })
  }
})

describe('the bytes sent back', () => {
  test('replies are JSON and close', () => {
    const http = toHttp(route(request('POST', '/v1/download', '{"url":"https://x/y.mp4"}'), TOKEN, new FakeApp()))
    assert.ok(http.startsWith('HTTP/1.1 202 Accepted\r\n'))
    assert.ok(http.includes('\r\nContent-Type: application/json\r\n'))
    assert.ok(http.includes('\r\nCache-Control: no-store\r\n'))
    assert.ok(http.includes('\r\nX-Content-Type-Options: nosniff\r\n'))
    assert.ok(http.includes('\r\nConnection: close\r\n'))
    const split = http.indexOf('\r\n\r\n')
    assert.ok(split > 0)
    const body = http.slice(split + 4)
    assert.ok(http.includes(`\r\nContent-Length: ${body.length}\r\n`))
    assert.equal((JSON.parse(body) as { id: number }).id, 7)
  })

  // The C++ side writes the reply as Latin-1: anything past ASCII travels as
  // a JSON escape, so no character is lost and Content-Length is the length.
  test('replies are ASCII whatever the text', () => {
    const app = new FakeApp()
    const file = '/storage/emulated/0/Download/ação 🦊.mp4'
    app.states.set(7, state({ status: 'failed', file, error: 'não achou €\u2028' }))
    const http = toHttp(route(request('GET', '/v1/download/7'), TOKEN, app))
    assert.match(http, /^[\x00-\x7f]*$/)
    const body = http.slice(http.indexOf('\r\n\r\n') + 4)
    assert.ok(http.includes(`\r\nContent-Length: ${body.length}\r\n`))
    assert.deepEqual(JSON.parse(body), { ok: true, id: 7, status: 'failed', progress: -1, file, error: 'não achou €\u2028' })
  })

  test('a 401 asks for the bearer', () => {
    const http = toHttp(route(request('GET', '/v1/status', '', ''), TOKEN, new FakeApp()))
    assert.ok(http.startsWith('HTTP/1.1 401 Unauthorized\r\n'))
    assert.ok(http.includes('\r\nWWW-Authenticate: Bearer\r\n'))
  })

  // A page may send to 127.0.0.1, but never reads a reply: no CORS header
  // in any of them.
  test('no reply has CORS headers', () => {
    const app = new FakeApp()
    app.states.set(7, state())
    const replies = [
      route(request('GET', '/v1/status'), TOKEN, app),
      route(request('GET', '/v1/status', '', ''), TOKEN, app),
      route(request('OPTIONS', '/v1/download', '', ''), TOKEN, app),
      route(request('POST', '/v1/download', '{"url":"https://x/y.mp4"}'), TOKEN, app),
      route(request('POST', '/v1/download', '{'), TOKEN, app),
      route(request('GET', '/v1/download/7'), TOKEN, app),
      route(request('GET', '/v1/download/9'), TOKEN, app),
      route(request('GET', '/v1/status'), TOKEN, null),
    ]
    const bad = newParser()
    feed(bad, 'NONSENSE\r\n\r\n')
    replies.push(refusal(bad))
    const large = newParser()
    feed(large, 'POST / HTTP/1.1\r\nContent-Length: 999999999\r\n\r\n')
    replies.push(refusal(large))
    for (const reply of replies) {
      const http = toHttp(reply).toLowerCase()
      assert.ok(!http.includes('access-control-'), http)
      // Every reply is JSON with ok.
      assert.ok('ok' in json(reply), reply.body)
    }
  })
})

// What the transport calls: the bytes to write back, the line for the log and
// the event the notification shows.
describe('respond', () => {
  function answer(raw: string, token = TOKEN, app: BridgeApp | null = new FakeApp(), surface: Surface = 'script') {
    const parser = newParser()
    feed(parser, raw)
    return respond(parser, token, app, surface)
  }

  // The script sends its log every few seconds: a line each would fill the
  // app's log with its own reads, as the debug routes would.
  test('no log line for /v1/log', () => {
    const a = answer(wire(`POST /v1/log HTTP/1.1\r\nAuthorization: ${AUTH}\r\n`, '{"lines":[]}'))
    assert.equal(a.status, 200)
    assert.equal(a.event, 'log')
    assert.equal(a.log, '')
  })

  test('each kind of reply has its event', () => {
    const app = new FakeApp()
    app.states.set(7, state())
    const auth = `Authorization: ${AUTH}\r\n`
    const events: Array<[string, number, string]> = [
      [wire(`GET /v1/status HTTP/1.1\r\n${auth}`), 200, 'status'],
      [wire(`POST /v1/download HTTP/1.1\r\n${auth}`, '{"url":"https://x/y.mp4"}'), 202, 'queued'],
      [wire(`GET /v1/download/7 HTTP/1.1\r\n${auth}`), 200, 'progress'],
      [wire('GET /v1/status HTTP/1.1\r\nAuthorization: Bearer nope\r\n'), 401, 'unauthorized'],
      [wire(`POST /v1/download HTTP/1.1\r\n${auth}`, '{}'), 400, 'badRequest'],
      [wire(`OPTIONS /v1/download HTTP/1.1\r\n`), 405, 'badRequest'],
      ['NONSENSE\r\n\r\n', 400, 'badRequest'],
      [`POST / HTTP/1.1\r\nContent-Length: ${MAX_BODY + 1}\r\n\r\n`, 413, 'badRequest'],
      [wire(`GET /v1/download/8 HTTP/1.1\r\n${auth}`), 404, 'notFound'],
    ]
    for (const [raw, status, event] of events) {
      const result = answer(raw, TOKEN, app)
      assert.equal(result.status, status, raw)
      assert.equal(result.event, event, raw)
      assert.ok(result.http.startsWith(`HTTP/1.1 ${status} `), raw)
    }
    assert.equal(answer(wire(`GET /v1/status HTTP/1.1\r\n${auth}`), TOKEN, null).event, 'error')
  })

  test('the log line names the request, never the token nor the body', () => {
    const ok = answer(wire(`POST /v1/download?x HTTP/1.1\r\nAuthorization: ${AUTH}\r\n`, '{"url":"https://x/secret.mp4"}'))
    assert.equal(ok.log, 'POST /v1/download: 202')
    const refused = answer('NONSENSE\r\n\r\n')
    assert.equal(refused.log, 'refused (400): bad request line')
    // Bytes that could mangle the log are shown as "?", the path cut at 64.
    const odd = answer(`GET /\x1b[2J${'a'.repeat(100)} HTTP/1.1\r\n\r\n`)
    assert.equal(odd.log, `GET /?[2J${'a'.repeat(59)}: 401`)
    assert.ok(!odd.log.includes(TOKEN))
  })

  // The debug routes are read in a loop (GET /debug/log?since=N): a line for
  // each would fill the very log they read. Empty: the transport logs none.
  test('a debug route has no log line', () => {
    const auth = `Authorization: ${AUTH}\r\n`
    const app = withDebug()
    assert.equal(answer(wire(`GET /debug/log?since=3 HTTP/1.1\r\n${auth}`), TOKEN, app, 'debug').log, '')
    assert.equal(answer(wire(`POST /debug/tap HTTP/1.1\r\n${auth}`, '{"x":1,"y":1}'), TOKEN, app, 'debug').log, '')
    assert.equal(answer(wire(`GET /v1/status HTTP/1.1\r\n${auth}`)).log, 'GET /v1/status: 200')
  })

  // The page the app opens for the script to learn the address from: no
  // bearer yet, and on the script's listener alone.
  test('GET /connect is a page, without the token', () => {
    const page = answer(wire('GET /connect HTTP/1.1\r\n'), TOKEN, null)
    assert.equal(page.status, 200)
    assert.equal(page.event, 'connect')
    assert.ok(page.http.includes('\r\nContent-Type: text/html; charset=utf-8\r\n'))
    assert.ok(page.http.includes('\r\nX-Frame-Options: DENY\r\n'))
    assert.ok(page.http.includes('<p id="ibh">'))
    assert.ok(!page.http.includes(TOKEN))
    assert.ok(!page.http.toLowerCase().includes('access-control-'))
    const body = page.http.slice(page.http.indexOf('\r\n\r\n') + 4)
    assert.ok(page.http.includes(`\r\nContent-Length: ${body.length}\r\n`))
    // eslint-disable-next-line no-control-regex
    assert.ok(!/[^\x00-\x7f]/.test(body))
    assert.equal(answer(wire('POST /connect HTTP/1.1\r\n')).status, 401)
    assert.equal(answer(wire('GET /connect/x HTTP/1.1\r\n')).status, 401)
    assert.equal(answer(wire('GET /connect HTTP/1.1\r\n'), TOKEN, withDebug(), 'debug').status, 401)
  })

  // Each listener answers its own routes alone (routeOn()).
  test('the surface picks the routes', () => {
    const auth = `Authorization: ${AUTH}\r\n`
    const app = withDebug()
    assert.equal(answer(wire(`GET /debug/state HTTP/1.1\r\n${auth}`), TOKEN, app, 'debug').status, 200)
    assert.equal(answer(wire(`GET /debug/state HTTP/1.1\r\n${auth}`), TOKEN, app, 'script').status, 404)
    assert.equal(answer(wire(`GET /v1/status HTTP/1.1\r\n${auth}`), TOKEN, app, 'debug').status, 404)
    assert.equal(answer(wire(`GET /v1/status HTTP/1.1\r\n${auth}`), TOKEN, app, 'script').status, 200)
  })
})

// The app has two listeners (BridgeServer): the script's, whose token the
// notification shows, and the debug bridge's. Each answers its own routes
// alone, and the other's are 404 there, past the method and the token.
describe('routeOn', () => {
  test('the script listener never answers /debug/*', () => {
    const app = withDebug()
    assert.equal(routeOn(request('GET', '/debug/state'), TOKEN, app, 'script').status, 404)
    assert.equal(routeOn(request('POST', '/debug/tap', '{"x":1,"y":1}'), TOKEN, app, 'script').status, 404)
    assert.equal(routeOn(request('GET', '/v1/status'), TOKEN, app, 'script').status, 200)
  })

  test('the debug listener answers /debug/* alone', () => {
    const app = withDebug()
    assert.equal(routeOn(request('GET', '/debug/state'), TOKEN, app, 'debug').status, 200)
    assert.equal(routeOn(request('GET', '/v1/status'), TOKEN, app, 'debug').status, 404)
    assert.equal(routeOn(request('POST', '/v1/download', '{"url":"https://x/y.mp4"}'), TOKEN, app, 'debug').status, 404)
    assert.equal(app.orders.length, 0)
  })

  // The other listener's routes give nothing away: the method and the
  // token come first, as on any route.
  test('the method and the token come first on either listener', () => {
    const app = withDebug()
    assert.equal(routeOn(request('GET', '/debug/state', '', 'Bearer nope'), TOKEN, app, 'script').status, 401)
    assert.equal(routeOn(request('GET', '/v1/status', '', 'Bearer nope'), TOKEN, app, 'debug').status, 401)
    assert.equal(routeOn(request('OPTIONS', '/debug/state'), TOKEN, app, 'script').status, 405)
    assert.equal(routeOn(request('OPTIONS', '/v1/status'), TOKEN, app, 'debug').status, 405)
  })

  test('an empty token lets nothing in on either listener', () => {
    const app = withDebug()
    assert.equal(routeOn(request('GET', '/debug/state', '', 'Bearer '), '', app, 'debug').status, 401)
    assert.equal(routeOn(request('GET', '/v1/status', '', 'Bearer '), '', app, 'script').status, 401)
  })
})
