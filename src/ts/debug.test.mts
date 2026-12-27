// The debug routes (debug.mts, through bridge.mts's route()), under Node's
// own runner: what the debug app's server answers its caller (Claude, by
// curl), over a stand-in for the app's DebugBridge.

import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { describe, test } from 'node:test'

import { type Answer, type BridgeRequest, feed, newParser, type Reply, respond, route } from './bridge.mts'
import { COMMANDS, FILM_EVERY_MS, FILM_FRAMES } from './debug.mts'

const TOKEN = 's3cr3t-token_ABC'
const AUTH = `Bearer ${TOKEN}`

interface Gesture {
  kind: string
  x1: number
  y1: number
  x2: number
  y2: number
  ms: number
}

// The DebugBridge's stand-in: what was asked of it, and what it answers.
class FakeDebug implements DebugApp {
  logSince: number[] = []
  gestures: Gesture[] = []
  commands: Array<{ name: string; args: string }> = []
  stateJson = '{"thumbs":{"waiting":2},"memory":{"rssKb":1000,"swapKb":0},"screen":{"home":true}}'
  treeJson = '{"items":[{"objectName":"go"}],"truncated":false}'
  gestureJson = '{"endsInMs":120}'
  places = new Map<string, string>([['go', '{"x":30,"y":40}']])
  commandJson = '{"done":true}'
  missing = ''

  state(): string {
    return this.stateJson
  }
  log(since: number): string {
    this.logSince.push(since)
    return `{"lines":[{"seq":${since + 1},"time":"21:00:00.000","text":"x"}],"last":${since + 1}}`
  }
  tree(): string {
    return this.treeJson
  }
  gesture(kind: 'tap' | 'hold' | 'drag', x1: number, y1: number, x2: number, y2: number, ms: number): string {
    this.gestures.push({ kind, x1, y1, x2, y2, ms })
    return this.gestureJson
  }
  find(objectName: string): string {
    return this.places.get(objectName) ?? '{"missing":true}'
  }
  command(name: string, args: string): string {
    this.commands.push({ name, args })
    return this.commandJson
  }
  systemMissing(): string {
    return this.missing
  }
}

// The app with a debug part, as the debug app's ScriptBridge hands it; the
// /v1 calls aren't these tests'.
function appWith(debug: DebugApp | null): BridgeApp {
  return {
    version: () => '1.0',
    queueDownload: () => 0,
    downloadState: () => null,
    debug,
  }
}

function request(method: string, path: string, body = '', query = ''): BridgeRequest {
  return { method, path, query, authorization: AUTH, body }
}

function json(reply: Reply): Record<string, unknown> {
  return JSON.parse(reply.body) as Record<string, unknown>
}

describe('debug routes', () => {
  test('state is the bridge\'s, with ok', () => {
    const debug = new FakeDebug()
    const reply = route(request('GET', '/debug/state'), TOKEN, appWith(debug))
    assert.equal(reply.status, 200)
    const body = json(reply)
    assert.equal(body.ok, true)
    assert.deepEqual(body.thumbs, { waiting: 2 })
    assert.deepEqual(body.memory, { rssKb: 1000, swapKb: 0 })
  })

  test('the log since a sequence; none means all', () => {
    const debug = new FakeDebug()
    assert.equal(route(request('GET', '/debug/log', '', 'since=7'), TOKEN, appWith(debug)).status, 200)
    assert.equal(route(request('GET', '/debug/log'), TOKEN, appWith(debug)).status, 200)
    assert.deepEqual(debug.logSince, [7, 0])
  })

  // The whole way, as BridgeServer asks: the head alone, then the lines.
  function stream(query: string): Answer {
    const parser = newParser()
    feed(parser, `GET /debug/stream${query} HTTP/1.1\r\nAuthorization: ${AUTH}\r\n\r\n`)
    return respond(parser, TOKEN, appWith(new FakeDebug()), 'debug')
  }

  test('the stream is a head with no length, from a sequence on', () => {
    const answer = stream('?since=7')
    assert.equal(answer.status, 200)
    assert.equal(answer.stream, 7)
    assert.equal(answer.log, '')
    assert.match(answer.http, /^HTTP\/1\.1 200 OK\r\nContent-Type: text\/plain; charset=utf-8\r\n/)
    assert.doesNotMatch(answer.http, /Content-Length/)
    assert.ok(answer.http.endsWith('\r\n\r\n'))
    assert.equal(stream('').stream, 0)
  })

  test('the system reports are listed, with what keeps them away', () => {
    const debug = new FakeDebug()
    debug.missing = 'Shizuku is not running'
    const reply = route(request('GET', '/debug/system'), TOKEN, appWith(debug))
    assert.equal(reply.status, 200)
    assert.equal(json(reply).missing, 'Shizuku is not running')
    assert.ok((json(reply).reports as string[]).includes('memory'))
  })

  test('a system report is a head with no length, and its name', () => {
    const parser = newParser()
    feed(parser, `GET /debug/system/memory HTTP/1.1\r\nAuthorization: ${AUTH}\r\n\r\n`)
    const answer = respond(parser, TOKEN, appWith(new FakeDebug()), 'debug')
    assert.equal(answer.status, 200)
    assert.equal(answer.report, 'memory')
    assert.match(answer.http, /Content-Type: text\/plain/)
    assert.doesNotMatch(answer.http, /Content-Length/)
  })

  // The window's picture (the user, 2026-12-27: "faz uma ferramenta que
  // tira print no app e já entrega para você direto"), and a while of it in
  // one picture ("como se fosse um filme fotográfico mesmo").
  const SHOWN = '{"screen":{"home":true,"onScreen":true}}'

  function capture(path: string, debug: FakeDebug): Answer {
    const parser = newParser()
    feed(parser, `GET ${path} HTTP/1.1\r\nAuthorization: ${AUTH}\r\n\r\n`)
    return respond(parser, TOKEN, appWith(debug), 'debug')
  }

  test('a shot is a PNG head with no length, of one frame', () => {
    const debug = new FakeDebug()
    debug.stateJson = SHOWN
    const answer = capture('/debug/shot', debug)
    assert.equal(answer.status, 200)
    assert.deepEqual(answer.capture, { frames: 1, everyMs: 0 })
    assert.equal(answer.log, '')
    assert.match(answer.http, /^HTTP\/1\.1 200 OK\r\nContent-Type: image\/png\r\n/)
    assert.doesNotMatch(answer.http, /Content-Length/)
    assert.ok(answer.http.endsWith('\r\n\r\n'))
  })

  test('a film takes its frames and their pace, or its own', () => {
    const debug = new FakeDebug()
    debug.stateJson = SHOWN
    assert.deepEqual(capture('/debug/film', debug).capture, { frames: FILM_FRAMES, everyMs: FILM_EVERY_MS })
    assert.deepEqual(capture('/debug/film?frames=4&every=250', debug).capture, { frames: 4, everyMs: 250 })
    assert.deepEqual(capture('/debug/film?every=2000&frames=16', debug).capture, { frames: 16, everyMs: 2000 })
    assert.deepEqual(capture('/debug/film?every=1000', debug).capture, { frames: FILM_FRAMES, everyMs: 1000 })
    assert.match(capture('/debug/film?frames=2', debug).http, /Content-Type: image\/png/)
  })

  test('a film within its bounds, a shot without a query, both by GET', () => {
    const debug = new FakeDebug()
    debug.stateJson = SHOWN
    const app = appWith(debug)
    for (const query of ['frames=1', 'frames=17', 'every=199', 'every=2001', 'frames=4&frames=5', 'frames=x', 'frames=4&', 'size=2', 'frames=-3']) {
      const reply = route(request('GET', '/debug/film', '', query), TOKEN, app)
      assert.equal(reply.status, 400, query)
      assert.equal(reply.capture, undefined)
    }
    assert.equal(route(request('GET', '/debug/shot', '', 'frames=2'), TOKEN, app).status, 400)
    assert.equal(route(request('POST', '/debug/shot'), TOKEN, app).status, 405)
    assert.equal(route(request('POST', '/debug/film'), TOKEN, app).status, 405)
  })

  test('no picture of a window off screen', () => {
    const debug = new FakeDebug()
    const app = appWith(debug)
    for (const state of ['{"screen":{"home":true,"onScreen":false}}', '{"screen":{"home":true}}', '{}', 'nonsense']) {
      debug.stateJson = state
      for (const path of ['/debug/shot', '/debug/film']) {
        const reply = route(request('GET', path), TOKEN, app)
        assert.equal(reply.status, 409, `${path} ${state}`)
        assert.equal(reply.capture, undefined)
        assert.equal(json(reply).error, "the window isn't on screen")
      }
    }
  })

  test('only the reports there are, only by GET, only with the shell', () => {
    const debug = new FakeDebug()
    const app = appWith(debug)
    for (const name of ['rm', 'memory/x', '../memory', 'memory;id']) {
      const reply = route(request('GET', `/debug/system/${name}`), TOKEN, app)
      assert.equal(reply.status, 404)
      assert.equal(reply.report, undefined)
    }
    assert.equal(route(request('POST', '/debug/system/memory'), TOKEN, app).status, 405)
    debug.missing = 'Shizuku is not running'
    const reply = route(request('GET', '/debug/system/memory'), TOKEN, app)
    assert.equal(reply.status, 503)
    assert.equal(json(reply).error, 'Shizuku is not running')
  })

  test('a stream refused is a reply as any', () => {
    const answer = stream('?since=x')
    assert.equal(answer.status, 400)
    assert.equal(answer.stream, undefined)
    assert.match(answer.http, /Content-Length: [1-9]/)
    assert.equal(route(request('POST', '/debug/stream'), TOKEN, appWith(new FakeDebug())).status, 405)
    assert.equal(route(request('GET', '/debug/stream'), 'another', appWith(new FakeDebug())).status, 401)
  })

  test('a since that is no count is refused', () => {
    const debug = new FakeDebug()
    for (const query of ['since=abc', 'since=-1', 'since=1.5', 'since=']) {
      const reply = route(request('GET', '/debug/log', '', query), TOKEN, appWith(debug))
      assert.equal(reply.status, 400, query)
    }
    assert.deepEqual(debug.logSince, [])
  })

  test('the tree, and 409 while the window is hidden', () => {
    const debug = new FakeDebug()
    assert.equal(route(request('GET', '/debug/tree'), TOKEN, appWith(debug)).status, 200)
    debug.treeJson = '{"hidden":true}'
    const reply = route(request('GET', '/debug/tree'), TOKEN, appWith(debug))
    assert.equal(reply.status, 409)
    assert.equal(json(reply).error, "the window isn't on screen")
  })

  test('a tap at a point', () => {
    const debug = new FakeDebug()
    const reply = route(request('POST', '/debug/tap', '{"x":10,"y":20}'), TOKEN, appWith(debug))
    assert.equal(reply.status, 202)
    assert.equal(json(reply).endsInMs, 120)
    assert.deepEqual(debug.gestures, [{ kind: 'tap', x1: 10, y1: 20, x2: 10, y2: 20, ms: 0 }])
  })

  test('a tap on an item by its objectName, at its center', () => {
    const debug = new FakeDebug()
    assert.equal(route(request('POST', '/debug/tap', '{"objectName":"go"}'), TOKEN, appWith(debug)).status, 202)
    assert.deepEqual(debug.gestures, [{ kind: 'tap', x1: 30, y1: 40, x2: 30, y2: 40, ms: 0 }])
  })

  test('a tap on no visible item touches nothing', () => {
    const debug = new FakeDebug()
    const reply = route(request('POST', '/debug/tap', '{"objectName":"gone"}'), TOKEN, appWith(debug))
    assert.equal(reply.status, 404)
    assert.equal(json(reply).error, 'no visible item gone')
    assert.deepEqual(debug.gestures, [])
  })

  test('a hold is 800 ms by default, 50 to 5000', () => {
    const debug = new FakeDebug()
    assert.equal(route(request('POST', '/debug/hold', '{"x":1,"y":2}'), TOKEN, appWith(debug)).status, 202)
    assert.equal(debug.gestures[0]?.ms, 800)
    for (const ms of [6000, 10, -1]) {
      const body = `{"x":1,"y":2,"ms":${ms}}`
      assert.equal(route(request('POST', '/debug/hold', body), TOKEN, appWith(debug)).status, 400, body)
    }
    assert.equal(debug.gestures.length, 1)
  })

  test('a drag needs both ends', () => {
    const debug = new FakeDebug()
    const body = '{"x1":1,"y1":2,"x2":3,"y2":4,"ms":300}'
    assert.equal(route(request('POST', '/debug/drag', body), TOKEN, appWith(debug)).status, 202)
    assert.deepEqual(debug.gestures, [{ kind: 'drag', x1: 1, y1: 2, x2: 3, y2: 4, ms: 300 }])
    assert.equal(route(request('POST', '/debug/drag', '{"x1":1,"y1":2}'), TOKEN, appWith(debug)).status, 400)
  })

  test('points must be finite numbers', () => {
    const debug = new FakeDebug()
    for (const body of ['{"x":"1","y":2}', '{"y":2}', '{"x":1e999,"y":2}', 'nope', '[]']) {
      assert.equal(route(request('POST', '/debug/tap', body), TOKEN, appWith(debug)).status, 400, body)
    }
    assert.deepEqual(debug.gestures, [])
  })

  test('a gesture while one is under way: 409', () => {
    const debug = new FakeDebug()
    debug.gestureJson = '{"busy":true}'
    assert.equal(route(request('POST', '/debug/tap', '{"x":1,"y":2}'), TOKEN, appWith(debug)).status, 409)
  })

  test('a gesture while the window is hidden: 409', () => {
    const debug = new FakeDebug()
    debug.gestureJson = '{"hidden":true}'
    const reply = route(request('POST', '/debug/tap', '{"x":1,"y":2}'), TOKEN, appWith(debug))
    assert.equal(reply.status, 409)
    assert.equal(json(reply).error, "the window isn't on screen")
  })

  test('a command from the list, its args as JSON text', () => {
    const debug = new FakeDebug()
    const body = '{"name":"drawer","args":{"which":"playlist"}}'
    const reply = route(request('POST', '/debug/command', body), TOKEN, appWith(debug))
    assert.equal(reply.status, 200)
    assert.equal(json(reply).done, true)
    assert.deepEqual(debug.commands, [{ name: 'drawer', args: '{"which":"playlist"}' }])
  })

  // Two lists of the same names, the app's and the one that turns the others
  // away: a command only in the app's never reached it (thumbCache,
  // 2026-12-24). quit stays out: the bridge would go with the app.
  test("the app's own commands, but quit", () => {
    const table = readFileSync(new URL('../core/commands/appcommands.cpp', import.meta.url), 'utf8')
    const from = table.indexOf('constexpr auto kCommands')
    assert.ok(from >= 0)
    const names = [...table.slice(from, table.indexOf('\n});', from)).matchAll(/\n {4}\{QLatin1StringView\("(\w+)"\)/g)]
      .map((found) => found[1])
    assert.deepEqual([...COMMANDS].sort(), names.filter((name) => name !== 'quit').sort())
  })

  test('a command with no args gets {}', () => {
    const debug = new FakeDebug()
    assert.equal(route(request('POST', '/debug/command', '{"name":"redoThumbs"}'), TOKEN, appWith(debug)).status, 200)
    assert.deepEqual(debug.commands, [{ name: 'redoThumbs', args: '{}' }])
  })

  test("a command the bridge turns down: 400 with its reason", () => {
    const debug = new FakeDebug()
    debug.commandJson = '{"error":"no list named x"}'
    const reply = route(request('POST', '/debug/command', '{"name":"scrollTo","args":{}}'), TOKEN, appWith(debug))
    assert.equal(reply.status, 400)
    assert.equal(json(reply).error, 'no list named x')
  })

  test('a command off the list never reaches the bridge', () => {
    const debug = new FakeDebug()
    const reply = route(request('POST', '/debug/command', '{"name":"rm","args":{}}'), TOKEN, appWith(debug))
    assert.equal(reply.status, 400)
    assert.deepEqual(debug.commands, [])
  })

  test('methods: GET for reading, POST for acting', () => {
    const debug = new FakeDebug()
    assert.equal(route(request('POST', '/debug/state', '{}'), TOKEN, appWith(debug)).status, 405)
    assert.equal(route(request('GET', '/debug/tap'), TOKEN, appWith(debug)).status, 405)
    assert.equal(route(request('GET', '/debug/nope'), TOKEN, appWith(debug)).status, 404)
  })

  test('the release app has no debug part: 404, as an unknown route', () => {
    for (const debug of [null, undefined]) {
      const app: BridgeApp = { version: () => '1.0', queueDownload: () => 0, downloadState: () => null }
      if (debug === null) app.debug = null
      const reply = route(request('GET', '/debug/state'), TOKEN, app)
      assert.equal(reply.status, 404)
      assert.equal(json(reply).error, 'no such route')
    }
  })

  test('the token first', () => {
    const debug = new FakeDebug()
    const reply = route({ ...request('GET', '/debug/state'), authorization: 'Bearer nope' }, TOKEN, appWith(debug))
    assert.equal(reply.status, 401)
  })
})
