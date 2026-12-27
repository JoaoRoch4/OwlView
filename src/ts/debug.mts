// The debug app's routes (/debug/*, docs/superpowers/specs/
// 2026-11-18-ponte-de-debug-design.md): read the app's state, its log and
// the items on screen, and act on it by its own commands or by taps, over
// the debug app's DebugBridge (app.d.ts's DebugApp). bridge.mts calls
// routeDebug() once the token and the method checks passed, with the body
// already decoded from UTF-8, and turns the answer into the reply; this
// imports nothing from it (V4 runs it as a module of its own).
// ES2016, as bridge.mts: no optional chaining, no spread, no classes.

/** A gesture's length in ms: a tap's is the bridge's own (0 here). */
export const MIN_GESTURE_MS = 50
export const MAX_GESTURE_MS = 5000
export const HOLD_MS = 800

/** The app's commands (AppCommands, src/core/commands); any other name is refused here. */
export const COMMANDS = ['home', 'drawer', 'showTab', 'scrollTo', 'play', 'redoThumbs', 'thumbCache', 'blur', 'setPreference', 'help', 'clear', 'level', 'log', 'threads', 'info', 'filter']

/**
 * A film's frames and the ms between them (GET /debug/film): its query, and
 * what it is without one. The user, 2026-12-27: "como se fosse um filme
 * fotográfico mesmo", the frames of a while in one picture.
 */
export const FILM_FRAMES_MIN = 2
export const FILM_FRAMES_MAX = 16
export const FILM_FRAMES = 9
export const FILM_EVERY_MIN_MS = 200
export const FILM_EVERY_MAX_MS = 2000
export const FILM_EVERY_MS = 400

/** What Android's shell tells of the app (ShellService.kt has their commands); any other name is refused here. */
export const REPORTS = ['logcat', 'crashes', 'exits', 'memory', 'frames', 'threads', 'process', 'heat']

/** What bridge.mts makes the reply of. */
export interface DebugAnswer {
  status: number
  /** The reply's fields (ok is added); empty for an error. */
  value: DebugReply
  /** The error's text, for a status of 400 or more. */
  error: string
  /** The methods the route takes, when the request's wasn't one: 405. */
  allow: string
  /** Not a reply but the log as it comes, from the line after this one on. */
  stream?: number
  /** Not a reply but this report of the shell's, once it has it. */
  report?: string
  /** Not a reply but the window's picture: frames of it, everyMs apart (0 for one), as a PNG. */
  capture?: Capture
}

/** What GET /debug/shot and /debug/film ask the transport to take. */
export interface Capture {
  frames: number
  everyMs: number
}

const HIDDEN = "the window isn't on screen"
const SYSTEM = 'system/'
const SINCE = /^since=([0-9]{1,15})$/
const SINCE_HELP = 'since is a count: since=<seq>'
const FILM_PART = /^(frames|every)=([0-9]{1,5})$/
const FILM_HELP = `frames=${FILM_FRAMES_MIN}..${FILM_FRAMES_MAX}&every=${FILM_EVERY_MIN_MS}..${FILM_EVERY_MAX_MS} (ms)`

/**
 * route: the path after "/debug/"; query: what follows the "?"; body: the
 * request's text.
 */
export function routeDebug(method: string, route: string, query: string, body: string, debug: DebugApp): DebugAnswer {
  const get = method === 'GET'
  if (route === 'stream') {
    if (!get) return refuse(0, '', 'GET')
    const after = sinceOf(query)
    if (after < 0) return refuse(400, SINCE_HELP, '')
    return { status: 200, value: {}, error: '', allow: '', stream: after }
  }
  // The window as it is, or a while of it (the user, 2026-12-27: "faz uma
  // ferramenta que tira print no app e já entrega para você direto"): the
  // app's own window only, never the phone's screen.
  if (route === 'shot' || route === 'film') {
    if (!get) return refuse(0, '', 'GET')
    const capture = route === 'shot' ? (query === '' ? { frames: 1, everyMs: 0 } : null) : filmOf(query)
    if (capture === null) return refuse(400, route === 'shot' ? 'a shot takes no query' : FILM_HELP, '')
    if (!onScreen(debug)) return refuse(409, HIDDEN, '')
    return { status: 200, value: {}, error: '', allow: '', capture }
  }
  if (route === 'state' || route === 'log' || route === 'tree') {
    if (!get) return refuse(0, '', 'GET')
    if (route === 'state') return answer(200, debug.state())
    if (route === 'tree') return answerVisible(200, debug.tree())
    return log(query, debug)
  }
  if (route === 'system' || route.indexOf(SYSTEM) === 0) {
    if (!get) return refuse(0, '', 'GET')
    return system(route.slice(SYSTEM.length), debug)
  }
  if (route === 'tap' || route === 'hold' || route === 'drag') {
    if (get) return refuse(0, '', 'POST')
    const fields = objectOf(body)
    if (fields === null) return refuse(400, 'the body is no JSON object', '')
    return gesture(route, fields, debug)
  }
  if (route === 'command') {
    if (get) return refuse(0, '', 'POST')
    const fields = objectOf(body)
    if (fields === null) return refuse(400, 'the body is no JSON object', '')
    return command(fields, debug)
  }
  return refuse(404, 'no such route', '')
}

// The reports there are, or the one named.
function system(name: string, debug: DebugApp): DebugAnswer {
  const missing = debug.systemMissing()
  if (name === '') return { status: 200, value: { reports: REPORTS, missing }, error: '', allow: '' }
  if (REPORTS.indexOf(name) < 0) return refuse(404, `a report is one of ${REPORTS.join(', ')}`, '')
  if (missing !== '') return refuse(503, missing, '')
  return { status: 200, value: {}, error: '', allow: '', report: name }
}

function log(query: string, debug: DebugApp): DebugAnswer {
  const after = sinceOf(query)
  if (after < 0) return refuse(400, SINCE_HELP, '')
  return answer(200, debug.log(after))
}

// A film's query, frames=N&every=MS in any order, each at most once and
// within its bounds; what is left out is FILM_FRAMES and FILM_EVERY_MS.
// Null for anything else.
function filmOf(query: string): Capture | null {
  const capture: Capture = { frames: FILM_FRAMES, everyMs: FILM_EVERY_MS }
  if (query === '') return capture
  const seen: string[] = []
  for (const part of query.split('&')) {
    const pair = FILM_PART.exec(part)
    if (pair === null || pair[1] === undefined || pair[2] === undefined || seen.indexOf(pair[1]) >= 0) return null
    seen.push(pair[1])
    const value = parseInt(pair[2], 10)
    if (pair[1] === 'frames') {
      if (value < FILM_FRAMES_MIN || value > FILM_FRAMES_MAX) return null
      capture.frames = value
    } else {
      if (value < FILM_EVERY_MIN_MS || value > FILM_EVERY_MAX_MS) return null
      capture.everyMs = value
    }
  }
  return capture
}

// Whether the window is on screen, as the state says (a picture of a hidden
// window would be the last one Android kept, or nothing).
function onScreen(debug: DebugApp): boolean {
  const state = parsed(debug.state())
  if (state === null) return false
  const screen = state.screen
  return screen !== null && typeof screen === 'object' && (screen as Record<string, unknown>).onScreen === true
}

// The query's since: 0 without a query, -1 for one that is no count.
function sinceOf(query: string): number {
  if (query === '') return 0
  const since = SINCE.exec(query)
  if (since === null || since[1] === undefined) return -1
  return parseInt(since[1], 10)
}

function gesture(kind: 'tap' | 'hold' | 'drag', fields: Record<string, unknown>, debug: DebugApp): DebugAnswer {
  let ms = 0
  if (kind !== 'tap') {
    const asked = field(fields, 'ms')
    ms = asked === undefined ? HOLD_MS : finite(asked)
    if (isNaN(ms) || ms < MIN_GESTURE_MS || ms > MAX_GESTURE_MS) {
      return refuse(400, `ms is ${MIN_GESTURE_MS} to ${MAX_GESTURE_MS}`, '')
    }
  }
  if (kind === 'drag') {
    const x1 = finite(field(fields, 'x1'))
    const y1 = finite(field(fields, 'y1'))
    const x2 = finite(field(fields, 'x2'))
    const y2 = finite(field(fields, 'y2'))
    if (isNaN(x1) || isNaN(y1) || isNaN(x2) || isNaN(y2)) return refuse(400, 'a drag needs x1, y1, x2 and y2', '')
    return answerGesture(debug.gesture(kind, x1, y1, x2, y2, ms))
  }
  const name = field(fields, 'objectName')
  if (typeof name === 'string') {
    const place = parsed(debug.find(name))
    if (place === null || place.missing === true) return refuse(404, `no visible item ${name}`, '')
    if (place.hidden === true) return refuse(409, HIDDEN, '')
    const x = finite(place.x)
    const y = finite(place.y)
    if (isNaN(x) || isNaN(y)) return refuse(500, 'the app gave no point', '')
    return answerGesture(debug.gesture(kind, x, y, x, y, ms))
  }
  const x = finite(field(fields, 'x'))
  const y = finite(field(fields, 'y'))
  if (isNaN(x) || isNaN(y)) return refuse(400, 'a point needs x and y, or an objectName', '')
  return answerGesture(debug.gesture(kind, x, y, x, y, ms))
}

function command(fields: Record<string, unknown>, debug: DebugApp): DebugAnswer {
  const name = field(fields, 'name')
  if (typeof name !== 'string' || COMMANDS.indexOf(name) < 0) {
    return refuse(400, `name is one of ${COMMANDS.join(', ')}`, '')
  }
  const args = field(fields, 'args')
  if (args !== undefined && (args === null || typeof args !== 'object' || Array.isArray(args))) {
    return refuse(400, 'args is a JSON object', '')
  }
  const done = parsed(debug.command(name, args === undefined ? '{}' : JSON.stringify(args)))
  if (done === null) return refuse(500, 'the app gave no answer', '')
  if (typeof done.error === 'string') return refuse(400, done.error, '')
  return { status: 200, value: done, error: '', allow: '' }
}

// A gesture's answer: 202 while it runs, 409 if one runs or the window hides.
function answerGesture(text: string): DebugAnswer {
  const value = parsed(text)
  if (value === null) return refuse(500, 'the app gave no answer', '')
  if (value.busy === true) return refuse(409, 'a gesture is under way', '')
  if (value.hidden === true) return refuse(409, HIDDEN, '')
  return { status: 202, value, error: '', allow: '' }
}

function answerVisible(status: number, text: string): DebugAnswer {
  const value = parsed(text)
  if (value === null) return refuse(500, 'the app gave no answer', '')
  if (value.hidden === true) return refuse(409, HIDDEN, '')
  return { status, value, error: '', allow: '' }
}

function answer(status: number, text: string): DebugAnswer {
  const value = parsed(text)
  if (value === null) return refuse(500, 'the app gave no answer', '')
  return { status, value, error: '', allow: '' }
}

function refuse(status: number, error: string, allow: string): DebugAnswer {
  return { status, value: {}, error, allow }
}

// The app's JSON text as an object; null for anything else.
function parsed(text: string): DebugReply | null {
  const value = objectOf(text)
  return value === null ? null : (value as DebugReply)
}

function objectOf(text: string): Record<string, unknown> | null {
  let read: unknown
  try {
    read = JSON.parse(text)
  } catch (error) {
    return null
  }
  if (read === null || typeof read !== 'object' || Array.isArray(read)) return null
  return read as Record<string, unknown>
}

// An own field only: "__proto__" and friends are not fields.
function field(object: Record<string, unknown>, name: string): unknown {
  return Object.prototype.hasOwnProperty.call(object, name) ? object[name] : undefined
}

// A finite number, or NaN for anything else.
function finite(value: unknown): number {
  return typeof value === 'number' && isFinite(value) ? value : NaN
}
