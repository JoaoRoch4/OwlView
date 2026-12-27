// What ScriptBridge's server speaks (src/scriptbridge.cpp, root CLAUDE.md):
// a minimal HTTP/1.1 (one request per connection), the bearer token and the
// routes of Image Board Helper's contract (contract.d.ts, a copy of the
// userscript's types/qtmediaplayer.d.ts). The C++ side keeps only the socket
// and the managers behind `app` (app.d.ts); it runs this module in a
// QJSEngine (Qt's V4), from the dist/bridge.mjs that tsc makes of it.
//
// Bytes cross between the two as Latin-1 strings, one character per byte,
// so the sizes here are the wire's. The request's body is decoded from UTF-8
// below, and every reply is ASCII (JSON escapes past it), since V4 has no
// TextDecoder nor TextEncoder. Only syntax that tsc erases and nothing past
// ES2016 (tsconfig.build.json): no optional chaining, no spread, no classes.
// The debug app's routes (/debug/*) are debug.mts's.

import { type Capture, routeDebug } from './debug.mts'

/** The contract's version (AppStatus.api). */
export const API = 1
/** The request line and headers. */
export const MAX_HEAD = 8 * 1024
/** A download's body is a link and a few words: anything bigger is refused. */
export const MAX_BODY = 64 * 1024
/** A title past this many characters is cut. */
export const MAX_TITLE = 200

export interface BridgeRequest {
  /** "GET", as sent (methods are case-sensitive). */
  method: string
  /** "/v1/status", without the query. */
  path: string
  /** What follows the "?", without a fragment; absent or empty: none. */
  query?: string
  /** The header's value, trimmed; empty if none. */
  authorization: string
  /** Its bytes, as Latin-1. */
  body: string
}

/** What the server did, for the notification's text. */
export type BridgeEvent = 'connect' | 'status' | 'queued' | 'progress' | 'login' | 'log' | 'known' | 'cancelled' | 'unauthorized' | 'badRequest' | 'notFound' | 'error'

export interface Reply {
  status: number
  /** JSON, ASCII only; or a page (html), ASCII too. */
  body: string
  /** The body is a page for the browser (CONNECT_PAGE). */
  html?: boolean
  /** Besides the ones every reply has (Allow, WWW-Authenticate). */
  headers: Array<[string, string]>
  event: BridgeEvent
  /**
   * The log as text, line by line, instead of a body: the transport writes
   * it after the head, from the line after this one on, until either side
   * closes (GET /debug/stream).
   */
  stream?: number
  /** A report's name, instead of a body: the transport writes its text after the head (GET /debug/system/<name>). */
  report?: string
  /** The window's picture, instead of a body: the transport writes the PNG after the head (GET /debug/shot, /debug/film). */
  capture?: Capture
}

export type ParseState = 'incomplete' | 'complete' | 'bad' | 'tooLarge'

/**
 * One request read as its bytes arrive, in pieces of any size: the head up
 * to its blank line (CRLF, or a bare LF), then Content-Length bytes of body.
 * No chunked bodies; bytes past the body are ignored (one request per
 * connection). A plain object, so the C++ side holds it as a QJSValue.
 */
export interface Parser {
  state: ParseState
  /** Whole once complete. */
  request: BridgeRequest
  /** Why bad or tooLarge, in English. */
  error: string
  buffer: string
  /** Where the body starts, once the head is in; -1 before. */
  bodyStart: number
  bodySize: number
}

/** What the transport does with a request: write http, log log, show event. */
export interface Answer {
  http: string
  status: number
  event: BridgeEvent
  log: string
  /** Reply's stream: http is the head alone, and the connection stays open. */
  stream?: number
  /** Reply's report: http is the head alone too. */
  report?: string
  /** Reply's capture: http is the head alone too. */
  capture?: Capture
}

// The page the app opens in the browser (CONNECT_PAGE), the only route
// without the bearer: it is how the script learns it.
const CONNECT_PATH = '/connect'
const STATUS_PATH = '/v1/status'
const DOWNLOAD_PATH = '/v1/download'
const LOGIN_PATH = '/v1/login'
const LOG_PATH = '/v1/log'
// A page's posts at once (AppPostsRequest), at most POSTS_MAX of them.
const POSTS_PATH = '/v1/posts'
const POSTS_MAX = 200
// What the app has of a page's posts (AppKnownRequest), at most KNOWN_MAX.
const KNOWN_PATH = '/v1/known'
// A file's md5 as the boards name it: 32 hex digits.
const MD5 = /^[0-9a-fA-F]{32}$/
const KNOWN_MAX = 500
// Downloads to stop (AppCancelRequest), at most CANCEL_MAX ids.
const CANCEL_PATH = '/v1/cancel'
const CANCEL_MAX = 500
const DOWNLOAD_PREFIX = '/v1/download/'
const DEBUG_PREFIX = '/debug/'
// The most lines one POST /v1/log keeps (the contract's AppLogRequest).
const LOG_MAX_LINES = 50
const LOG_LEVELS: ReadonlyArray<string> = ['debug', 'info', 'warn', 'error']

/**
 * What GET /connect answers (the user, 2026-12-23: "o host pode ser o proprio
 * app"): a page at the server's own address, where the userscript runs too,
 * reads the address off its URL and says in #ibh how it went. As served, it
 * says what to do when no script answers. It gives nothing away: whoever
 * asks for it has the address already. No Content-Security-Policy, which
 * would keep the userscript out, and an icon of its own, or the browser asks
 * for one and is refused.
 */
export const CONNECT_PAGE =
  '<!doctype html><html><head><meta charset="utf-8">' +
  '<meta name="viewport" content="width=device-width,initial-scale=1">' +
  '<title>OwlView</title><link rel="icon" href="data:,">' +
  '<style>body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;background:#121212;color:#e6e6e6;font:17px/1.5 sans-serif}' +
  'main{max-width:22em;padding:24px}h1{font-size:22px}p{white-space:pre-line}</style></head>' +
  '<body><main><h1>OwlView</h1><p id="ibh">' +
  'O Image Board Helper n&atilde;o respondeu aqui. Atualize o script no Violentmonkey, ou copie o endere&ccedil;o do app e cole no painel dele.\n\n' +
  'Image Board Helper did not answer here. Update the script in Violentmonkey, or copy the address from the app into its panel.' +
  '</p></main></body></html>\n'

// Up here, before the functions that read them: the QJSEngine warned of
// NO_POST and HOST used before their declaration (qt.qml.usedbeforedeclared).
interface QueuedPost {
  url: string
  json: string
}

const NO_POST: QueuedPost = { url: '', json: '' }

// AppPostTags' kinds, each with gallery-dl's field for it.
const TAG_KINDS: ReadonlyArray<readonly [keyof AppPostTags, string]> = [
  ['artist', 'tags_artist'],
  ['character', 'tags_character'],
  ['copyright', 'tags_copyright'],
  ['metadata', 'tags_metadata'],
  ['general', 'tags_general'],
]

// A site's host, as the script sends it (rule34.xxx).
const HOST = /^[A-Za-z0-9.-]+$/
// A post's id: no blanks nor control characters.
const POST_ID = /^[^\s\u0000-\u001f\u007f-\u009f]+$/

// A method or a header name (RFC 9110 §5.6.2).
const TOKEN = /^[!#$%&'*+\-.^_`|~0-9A-Za-z]+$/
const DIGITS = /^[0-9]+$/
// HTTP's blanks around a value, as QByteArray::trimmed() took them: ASCII
// only (String.prototype.trim() would also drop 0xA0, a byte like any other).
const BLANKS = /^[ \t\n\v\f\r]+|[ \t\n\v\f\r]+$/g
// An http(s) link with a host: user info, a host name or [IPv6], a port, then
// a path, query or fragment. Whitespace and control characters are checked
// apart (CONTROLS).
const WEB_LINK = /^https?:\/\/(?:[^\/?#@]*@)?(?:[^\/?#@:\[\]]+|\[[0-9A-Fa-f:.]+\])(?::([0-9]{1,5}))?(?:[\/?#].*)?$/i
const CONTROLS = /[\u0000- \u007f-\u009f]/
const CONTROL_CHARACTERS = /[\u0000-\u001f\u007f-\u009f]/g
// What a log line shows as is.
const PRINTABLE = /[^\x21-\x7e]/g
const NON_ASCII = /[\u0080-\uffff]/g

const REASONS: { [status: number]: string } = {
  200: 'OK',
  202: 'Accepted',
  400: 'Bad Request',
  401: 'Unauthorized',
  404: 'Not Found',
  405: 'Method Not Allowed',
  413: 'Content Too Large',
  500: 'Internal Server Error',
  503: 'Service Unavailable',
}

export function newParser(): Parser {
  return {
    state: 'incomplete',
    request: { method: '', path: '', query: '', authorization: '', body: '' },
    error: '',
    buffer: '',
    bodyStart: -1,
    bodySize: 0,
  }
}

/** Takes the next bytes (Latin-1); once past incomplete, the state stays. */
export function feed(parser: Parser, bytes: string): ParseState {
  if (parser.state !== 'incomplete') return parser.state
  parser.buffer += bytes
  if (parser.bodyStart < 0) {
    const end = headEnd(parser.buffer)
    if (end < 0 ? parser.buffer.length > MAX_HEAD : end > MAX_HEAD) {
      return refuse(parser, 'tooLarge', `the request's head is over ${MAX_HEAD} bytes`)
    }
    if (end < 0) return parser.state
    if (parseHead(parser, end) !== 'incomplete') return parser.state
  }
  return takeBody(parser)
}

// The blank line that ends the head: the end of "\n\n" or "\n\r\n",
// whichever comes first; -1 until it has come.
function headEnd(buffer: string): number {
  const lf = buffer.indexOf('\n\n')
  const crlf = buffer.indexOf('\n\r\n')
  if (lf < 0) return crlf < 0 ? -1 : crlf + 3
  if (crlf < 0 || lf < crlf) return lf + 2
  return crlf + 3
}

function refuse(parser: Parser, state: ParseState, error: string): ParseState {
  parser.state = state
  parser.error = error
  parser.buffer = ''
  return state
}

// Reads the head in the buffer's first headSize bytes.
function parseHead(parser: Parser, headSize: number): ParseState {
  const lines = parser.buffer
    .slice(0, headSize)
    .split('\n')
    .map((line) => (line.charAt(line.length - 1) === '\r' ? line.slice(0, -1) : line))
  // The blank line that ended it.
  while (lines.length > 0 && lines[lines.length - 1] === '') lines.pop()
  const first = lines.shift()
  if (first === undefined) return refuse(parser, 'bad', 'no request line')

  // "GET /v1/status HTTP/1.1": one space between the three.
  const parts = first.split(' ')
  const method = parts[0]
  const target = parts[1]
  const version = parts[2]
  if (
    parts.length !== 3 ||
    method === undefined ||
    target === undefined ||
    !TOKEN.test(method) ||
    target.charAt(0) !== '/' ||
    (version !== 'HTTP/1.1' && version !== 'HTTP/1.0')
  ) {
    return refuse(parser, 'bad', 'bad request line')
  }
  let pathEnd = target.indexOf('?')
  if (pathEnd < 0) pathEnd = target.indexOf('#')
  parser.request.method = method
  parser.request.path = pathEnd < 0 ? target : target.slice(0, pathEnd)
  if (pathEnd >= 0 && target.charAt(pathEnd) === '?') {
    const fragment = target.indexOf('#', pathEnd)
    parser.request.query = target.slice(pathEnd + 1, fragment < 0 ? target.length : fragment)
  }

  let length = -1
  let hasAuthorization = false
  for (const line of lines) {
    const colon = line.indexOf(':')
    // No name, a space before the colon, or a line folded into the last one.
    if (colon <= 0 || !TOKEN.test(line.slice(0, colon))) return refuse(parser, 'bad', 'bad header line')
    const name = line.slice(0, colon).toLowerCase()
    const value = line.slice(colon + 1).replace(BLANKS, '')
    if (name === 'content-length') {
      if (!DIGITS.test(value)) return refuse(parser, 'bad', 'bad Content-Length')
      // Past twelve digits it is over the cap, whatever its value.
      const size = value.length > 12 ? MAX_BODY + 1 : parseInt(value, 10)
      if (length >= 0 && length !== size) return refuse(parser, 'bad', 'two Content-Lengths')
      length = size
    } else if (name === 'transfer-encoding') {
      return refuse(parser, 'bad', 'only bodies with a Content-Length')
    } else if (name === 'authorization') {
      if (hasAuthorization) return refuse(parser, 'bad', 'two Authorizations')
      hasAuthorization = true
      parser.request.authorization = value
    }
  }
  parser.bodySize = length < 0 ? 0 : length
  if (parser.bodySize > MAX_BODY) return refuse(parser, 'tooLarge', `the body is over ${MAX_BODY} bytes`)
  parser.bodyStart = headSize
  return parser.state
}

// Complete once the body is all in the buffer.
function takeBody(parser: Parser): ParseState {
  if (parser.buffer.length - parser.bodyStart < parser.bodySize) return parser.state
  parser.request.body = parser.buffer.slice(parser.bodyStart, parser.bodyStart + parser.bodySize)
  parser.buffer = ''
  parser.state = 'complete'
  return parser.state
}

/**
 * Whether a and b hold the same bytes, in a time that depends on their
 * lengths only (not on where they differ). Two empty values are the same:
 * route() refuses an empty token itself.
 */
export function sameSecret(a: string, b: string): boolean {
  // Every character of the longer one is compared, whatever came before: the
  // time says nothing about how much of the token was right.
  const size = Math.max(a.length, b.length)
  let difference = a.length === b.length ? 0 : 1
  for (let i = 0; i < size; ++i) {
    const x = i < a.length ? a.charCodeAt(i) : 0
    const y = i < b.length ? b.charCodeAt(i) : 0
    difference |= x ^ y
  }
  return difference === 0
}

// The Authorization header holds "Bearer <token>" (the scheme in any case).
function authorized(authorization: string, token: string): boolean {
  if (token === '') return false
  const value = authorization.replace(BLANKS, '')
  const space = value.indexOf(' ')
  if (space < 0 || value.slice(0, space).toLowerCase() !== 'bearer') return false
  return sameSecret(value.slice(space + 1).replace(BLANKS, ''), token)
}

/**
 * The reply to a parsed request. token is the one the settings show; an
 * empty one lets nothing in. Methods other than GET and POST are refused
 * first (a browser's preflight carries no token), then the token, then the
 * route. app null: 500.
 */
export function route(request: BridgeRequest, token: string, app: BridgeApp | null): Reply {
  const refused = guard(request, token)
  if (refused !== null) return refused
  if (app === null) return failure(500, "the app isn't ready")
  // A call into the C++ side that throws is the app's failure, still a reply.
  try {
    return routeTo(request, request.method === 'GET', app)
  } catch (error) {
    return failure(500, `the app failed: ${String(error)}`)
  }
}

// What every route checks first: a method other than GET and POST is
// refused (a browser's preflight carries no token), then a missing or wrong
// token. Null when the request got past both.
function guard(request: BridgeRequest, token: string): Reply | null {
  if (request.method !== 'GET' && request.method !== 'POST') return wrongMethod('GET, POST')
  if (!authorized(request.authorization, token)) {
    const reply = failure(401, 'missing or wrong token')
    reply.headers.push(['WWW-Authenticate', 'Bearer'])
    return reply
  }
  return null
}

/**
 * Which of the app's two listeners a request came to: the script's
 * (Image Board Helper's routes, /v1/*, with the token the settings show) or
 * the debug bridge's (/debug/*, the debug app's, with the token of its own
 * file).
 */
export type Surface = 'script' | 'debug'

/**
 * route(), on one of the listeners: each answers its own routes alone, and
 * the other's are 404 there, after the method and the token (but for the
 * script's GET /connect, a page that needs none). The script's
 * token is in the notification, so it must never reach /debug/*.
 */
export function routeOn(request: BridgeRequest, token: string, app: BridgeApp | null, surface: Surface): Reply {
  if (surface === 'script' && request.path === CONNECT_PATH && request.method === 'GET') {
    // In no other page's frame, where a tap could be led onto it.
    return { status: 200, body: CONNECT_PAGE, headers: [['X-Frame-Options', 'DENY']], event: 'connect', html: true }
  }
  const debugPath = request.path.indexOf(DEBUG_PREFIX) === 0
  if (debugPath === (surface === 'debug')) return route(request, token, app)
  const refused = guard(request, token)
  return refused !== null ? refused : failure(404, 'no such route')
}

function routeTo(request: BridgeRequest, get: boolean, app: BridgeApp): Reply {
  const path = request.path
  if (path === STATUS_PATH) {
    if (!get) return wrongMethod('GET')
    const status: AppStatus = { ok: true, app: 'QtMediaPlayer', version: app.version(), api: API }
    return jsonReply(200, status, 'status')
  }
  if (path === DOWNLOAD_PATH) {
    if (get) return wrongMethod('POST')
    return queue(request.body, app)
  }
  if (path === POSTS_PATH) {
    if (get) return wrongMethod('POST')
    return queuePosts(request.body, app)
  }
  if (path === KNOWN_PATH && app.knownPost !== undefined) {
    if (get) return wrongMethod('POST')
    return knownPosts(request.body, app)
  }
  if (path === CANCEL_PATH && app.cancelDownload !== undefined) {
    if (get) return wrongMethod('POST')
    return cancelDownloads(request.body, app)
  }
  if (path === LOGIN_PATH && app.saveLogin !== undefined) {
    if (get) return wrongMethod('POST')
    return saveLogin(request.body, app)
  }
  if (path === LOG_PATH && app.scriptLog !== undefined) {
    if (get) return wrongMethod('POST')
    return keepLog(request.body, app)
  }
  if (path.indexOf(DOWNLOAD_PREFIX) === 0) {
    const id = downloadId(path.slice(DOWNLOAD_PREFIX.length))
    if (id <= 0) return failure(404, 'no such download')
    if (!get) return wrongMethod('GET')
    return stateOf(id, app)
  }
  // The debug app's alone (the release app has no debug part: 404 as any).
  if (path.indexOf(DEBUG_PREFIX) === 0 && app.debug !== undefined && app.debug !== null) {
    const text = fromUtf8(request.body)
    if (text === null) return failure(400, "the body isn't UTF-8")
    const answer = routeDebug(request.method, path.slice(DEBUG_PREFIX.length), request.query === undefined ? '' : request.query, text, app.debug)
    if (answer.allow !== '') return wrongMethod(answer.allow)
    if (answer.status >= 400) return failure(answer.status, answer.error)
    if (answer.stream !== undefined) return { status: 200, body: '', headers: [], event: 'status', stream: answer.stream }
    if (answer.report !== undefined) return { status: 200, body: '', headers: [], event: 'status', report: answer.report }
    if (answer.capture !== undefined) return { status: 200, body: '', headers: [], event: 'status', capture: answer.capture }
    return jsonReply(answer.status, Object.assign({}, answer.value, { ok: true }), 'status')
  }
  return failure(404, 'no such route')
}

// "/v1/download/<id>"'s id: digits only, 1 or more; 0 otherwise.
function downloadId(digits: string): number {
  // Past nine digits it may not fit the app's int: no such download either way.
  if (!DIGITS.test(digits) || digits.length > 9) return 0
  return parseInt(digits, 10)
}

function queue(body: string, app: BridgeApp): Reply {
  const text = fromUtf8(body)
  if (text === null) return failure(400, "the body isn't UTF-8")
  let read: unknown
  try {
    read = JSON.parse(text)
  } catch (error) {
    return failure(400, `the body isn't JSON: ${String(error)}`)
  }
  if (typeof read !== 'object' || read === null || Array.isArray(read)) {
    return failure(400, "the body isn't a download's JSON object")
  }
  const order = read as { [field: string]: unknown }
  const url = webLink(field(order, 'url'))
  if (url === null) return failure(400, "url isn't an http(s) link")
  const refererField = field(order, 'referer')
  const referer = refererField === undefined || refererField === null || refererField === '' ? '' : webLink(refererField)
  if (referer === null) return failure(400, "referer isn't an http(s) link")
  const titleField = field(order, 'title')
  if (titleField !== undefined && titleField !== null && typeof titleField !== 'string') {
    return failure(400, "title isn't text")
  }
  const reduce = field(order, 'reduce')
  if (reduce !== undefined && typeof reduce !== 'boolean') return failure(400, "reduce isn't true or false")

  const postField = field(order, 'post')
  const post = postField === undefined || postField === null ? NO_POST : readPost(postField)
  if (typeof post === 'string') return failure(400, post)

  const title = typeof titleField === 'string' ? cleanTitle(titleField) : ''
  const id = app.queueDownload(url, referer, title, reduce === true, post.url, post.json)
  if (!(id > 0)) return failure(500, "the download wasn't queued")
  const queued: AppDownloadQueued = { ok: true, id }
  return jsonReply(202, queued, 'queued')
}

// A page's posts (the contract's AppPostsRequest; the user, 2026-12-16:
// "Faz o app já baixar 4 posts de uma vez"): each queued as /v1/download
// queues one, and the app's queue then downloads as many at once as it does
// (DownloadManager::kMaxRunning). A post without the file's link goes by its
// page, which gallery-dl reads. Its id in the same order, 0 for one refused,
// so one bad post doesn't cost the page.
function queuePosts(body: string, app: BridgeApp): Reply {
  const text = fromUtf8(body)
  if (text === null) return failure(400, "the body isn't UTF-8")
  let read: unknown
  try {
    read = JSON.parse(text)
  } catch (error) {
    return failure(400, `the body isn't JSON: ${String(error)}`)
  }
  if (typeof read !== 'object' || read === null || Array.isArray(read)) {
    return failure(400, "the body isn't a page's JSON object")
  }
  const posts = field(read as { [field: string]: unknown }, 'posts')
  if (!Array.isArray(posts)) return failure(400, "posts isn't a list")
  if (posts.length > POSTS_MAX) return failure(400, `more than ${POSTS_MAX} posts`)
  const ids = posts.map((entry: unknown) => queuePost(entry, app))
  const queued: AppPostsQueued = { ok: true, ids }
  return jsonReply(202, queued, 'queued')
}

// One of a page's posts (AppQueuedPost) queued: its download's id, 0 if it
// was refused.
function queuePost(value: unknown, app: BridgeApp): number {
  if (typeof value !== 'object' || value === null || Array.isArray(value)) return 0
  const entry = value as { [field: string]: unknown }
  const post = readPost(field(entry, 'post'))
  if (typeof post === 'string') return 0
  const urlField = field(entry, 'url')
  const url = urlField === undefined || urlField === null || urlField === '' ? post.url : webLink(urlField)
  if (url === null) return 0
  const refererField = field(entry, 'referer')
  const referer = refererField === undefined || refererField === null || refererField === '' ? '' : webLink(refererField)
  if (referer === null) return 0
  // The name downloadPost gives it, which the app reads back (boardTitle).
  const shown = JSON.parse(post.json) as { category: string; id: string }
  const id = app.queueDownload(url, referer, `${shown.category} ${shown.id}`, false, post.url, post.json)
  return id > 0 ? id : 0
}

// The body of a POST as a JSON object, or the 400 that refuses it (what
// names the object in the error: "a page's", "a cancel's").
function jsonObject(body: string, what: string): { [field: string]: unknown } | Reply {
  const text = fromUtf8(body)
  if (text === null) return failure(400, "the body isn't UTF-8")
  let read: unknown
  try {
    read = JSON.parse(text)
  } catch (error) {
    return failure(400, `the body isn't JSON: ${String(error)}`)
  }
  if (typeof read !== 'object' || read === null || Array.isArray(read)) {
    return failure(400, `the body isn't ${what} JSON object`)
  }
  return read as { [field: string]: unknown }
}

function isReply(value: { [field: string]: unknown } | Reply): value is Reply {
  return typeof (value as Reply).status === 'number' && Array.isArray((value as Reply).headers)
}

// What the app has of a page's posts (the contract's AppKnownRequest; the
// script's ✓ on the thumbnails the app already has): one answer per post,
// in the same order. A post that isn't one (no host, no id) is 'none',
// never asked of the app, so one bad post doesn't cost the page.
function knownPosts(body: string, app: BridgeApp): Reply {
  const read = jsonObject(body, "a page's")
  if (isReply(read)) return read
  const posts = field(read, 'posts')
  if (!Array.isArray(posts)) return failure(400, "posts isn't a list")
  if (posts.length > KNOWN_MAX) return failure(400, `more than ${KNOWN_MAX} posts`)
  const known = posts.map((entry: unknown) => knownPost(entry, app))
  const reply: AppKnownPosts = { ok: true, known }
  return jsonReply(200, reply, 'known')
}

// One post (AppPostKey) as the app has it.
function knownPost(value: unknown, app: BridgeApp): AppPostKnown {
  if (typeof value !== 'object' || value === null || Array.isArray(value) || app.knownPost === undefined) return 'none'
  const key = value as { [field: string]: unknown }
  const site = field(key, 'site')
  const id = field(key, 'id')
  if (typeof site !== 'string' || !HOST.test(site)) return 'none'
  if (typeof id !== 'string' || !POST_ID.test(id)) return 'none'
  // The file's md5, when sent and one: 32 hex digits.
  const sent = field(key, 'md5')
  const md5 = typeof sent === 'string' && MD5.test(sent) ? sent.toLowerCase() : ''
  const known = app.knownPost(site, id, md5)
  return known === 'saved' || known === 'queued' || known === 'failed' ? known : 'none'
}

// Downloads stopped (the contract's AppCancelRequest): each id once, a
// positive whole number; the reply counts the ones that stopped, so one
// already over (or not a download's id) costs nothing.
function cancelDownloads(body: string, app: BridgeApp): Reply {
  const read = jsonObject(body, "a cancel's")
  if (isReply(read)) return read
  const ids = field(read, 'ids')
  if (!Array.isArray(ids)) return failure(400, "ids isn't a list")
  if (ids.length > CANCEL_MAX) return failure(400, `more than ${CANCEL_MAX} ids`)
  const seen = new Set<number>()
  let cancelled = 0
  for (const id of ids) {
    if (typeof id !== 'number' || !Number.isInteger(id) || id <= 0 || seen.has(id)) continue
    seen.add(id)
    if (app.cancelDownload !== undefined && app.cancelDownload(id)) cancelled++
  }
  const reply: AppCancelled = { ok: true, cancelled }
  return jsonReply(200, reply, 'cancelled')
}

// The board login the script sends (the contract's AppLoginRequest), kept by
// the app; its reply says which fields it kept.
function saveLogin(body: string, app: BridgeApp): Reply {
  const text = fromUtf8(body)
  if (text === null) return failure(400, "the body isn't UTF-8")
  let read: unknown
  try {
    read = JSON.parse(text)
  } catch (error) {
    return failure(400, `the body isn't JSON: ${String(error)}`)
  }
  if (typeof read !== 'object' || read === null || Array.isArray(read)) {
    return failure(400, "the body isn't a login's JSON object")
  }
  const login = read as { [field: string]: unknown }
  const site = field(login, 'site')
  if (typeof site !== 'string' || !HOST.test(site)) return failure(400, "site isn't a host")
  const apiKey = field(login, 'apiKey')
  if (apiKey !== undefined && apiKey !== null && typeof apiKey !== 'string') return failure(400, "apiKey isn't text")
  const cookie = field(login, 'cookie')
  if (cookie !== undefined && cookie !== null && typeof cookie !== 'string') return failure(400, "cookie isn't text")
  const saveLoginOf = app.saveLogin
  if (saveLoginOf === undefined) return failure(404, 'no such route')
  const kept = saveLoginOf.call(app, site, typeof apiKey === 'string' ? apiKey.trim() : '',
    typeof cookie === 'string' ? cookie.trim() : '')
  const saved: AppLoginSaved = { ok: true, apiKey: (kept & 1) !== 0, cookie: (kept & 2) !== 0 }
  return jsonReply(200, saved, 'login')
}

// The script's log lines (the contract's AppLogRequest), each written to the
// app's log; past LOG_MAX_LINES, or malformed, a line is dropped.
function keepLog(body: string, app: BridgeApp): Reply {
  const text = fromUtf8(body)
  if (text === null) return failure(400, "the body isn't UTF-8")
  let read: unknown
  try {
    read = JSON.parse(text)
  } catch (error) {
    return failure(400, `the body isn't JSON: ${String(error)}`)
  }
  if (typeof read !== 'object' || read === null || Array.isArray(read)) {
    return failure(400, "the body isn't a log's JSON object")
  }
  const lines = field(read as { [field: string]: unknown }, 'lines')
  if (!Array.isArray(lines)) return failure(400, "lines isn't a list")
  const scriptLogOf = app.scriptLog
  if (scriptLogOf === undefined) return failure(404, 'no such route')
  let kept = 0
  for (const line of lines.slice(0, LOG_MAX_LINES)) {
    if (typeof line !== 'object' || line === null || Array.isArray(line)) continue
    const entry = line as { [field: string]: unknown }
    const time = field(entry, 'time')
    const level = field(entry, 'level')
    const words = field(entry, 'text')
    if (typeof time !== 'number' || !Number.isFinite(time)) continue
    if (typeof level !== 'string' || LOG_LEVELS.indexOf(level) < 0) continue
    if (typeof words !== 'string') continue
    scriptLogOf.call(app, time, level, words)
    ++kept
  }
  const done: AppLogKept = { ok: true, kept }
  return jsonReply(200, done, 'log')
}

// A post for the app: its page, and the JSON gallery-dl would write of it
// (what the app reads with postInfoFromJson); '' and '' for none.

// The body's post (the contract's AppPost), or why it was refused.
function readPost(value: unknown): QueuedPost | string {
  if (typeof value !== 'object' || value === null || Array.isArray(value)) return "post isn't an object"
  const post = value as { [field: string]: unknown }
  const url = webLink(field(post, 'url'))
  if (url === null) return "post.url isn't an http(s) link"
  const site = field(post, 'site')
  if (typeof site !== 'string' || !HOST.test(site)) return "post.site isn't a host"
  const id = field(post, 'id')
  if (typeof id !== 'string' || !POST_ID.test(id)) return "post.id isn't an id"
  const rating = field(post, 'rating')
  if (rating !== undefined && rating !== null && typeof rating !== 'string') return "post.rating isn't text"
  const source = field(post, 'source')
  if (source !== undefined && source !== null && typeof source !== 'string') return "post.source isn't text"

  // gallery-dl's category is the site's name: rule34.xxx is rule34.
  const json: { [field: string]: string } = { category: site.toLowerCase().replace(/^www\./, '').split('.')[0] ?? '', id }
  const link = webLink(source)
  if (link !== null) json.source = link
  const tags = field(post, 'tags')
  if (tags !== undefined && tags !== null) {
    if (typeof tags !== 'object' || Array.isArray(tags)) return "post.tags isn't an object"
    if (typeof rating === 'string' && rating !== '') json.rating = rating
    for (const [kind, name] of TAG_KINDS) {
      const names = field(tags as { [field: string]: unknown }, kind)
      const list = names === undefined || names === null ? [] : names
      if (!Array.isArray(list) || !list.every((tag) => typeof tag === 'string')) {
        return `post.tags.${kind} isn't a list of names`
      }
      // gallery-dl's lists are split on spaces: a name keeps none.
      json[name] = (list as string[])
        .map((tag) => tag.trim().replace(/\s+/g, '_').replace(CONTROL_CHARACTERS, ''))
        .filter((tag) => tag !== '')
        .join(' ')
    }
  }
  return { url, json: JSON.stringify(json) }
}

// A field the body itself has, never one of Object.prototype's.
function field(object: { [field: string]: unknown }, name: string): unknown {
  return Object.prototype.hasOwnProperty.call(object, name) ? object[name] : undefined
}

// An http(s) link with a host, trimmed, as the managers take it; null if not.
function webLink(value: unknown): string | null {
  if (typeof value !== 'string') return null
  const link = value.replace(BLANKS, '')
  if (CONTROLS.test(link)) return null
  const match = WEB_LINK.exec(link)
  if (match === null) return null
  if (match[1] !== undefined && parseInt(match[1], 10) > 65535) return null
  return link
}

// Whitespace runs as one space, as QString::simplified() did, then without
// control characters, at most MAX_TITLE characters and never half of one.
function cleanTitle(title: string): string {
  let clean = title.replace(/\s+/g, ' ').trim().replace(CONTROL_CHARACTERS, '').slice(0, MAX_TITLE)
  const last = clean.charCodeAt(clean.length - 1)
  if (last >= 0xd800 && last <= 0xdbff) clean = clean.slice(0, -1)
  return clean
}

function stateOf(id: number, app: BridgeApp): Reply {
  const state = app.downloadState(id)
  if (state === null || state === undefined) return failure(404, 'no such download')
  const reply: AppDownloadState = { ok: true, id, status: state.status, progress: fraction(state.progress) }
  if (state.file !== '') reply.file = state.file
  if (state.error !== '') reply.error = state.error
  if (state.reduce !== null && state.reduce !== undefined) {
    reply.reduce = { status: state.reduce.status, progress: fraction(state.reduce.progress) }
  }
  return jsonReply(200, reply, 'progress')
}

// A progress JSON can carry: -1 (unknown) for NaN or infinity.
function fraction(progress: number): number {
  return isFinite(progress) ? progress : -1
}

/** The reply to a request the parser refused (400 or 413). */
export function refusal(parser: Parser): Reply {
  return failure(parser.state === 'tooLarge' ? 413 : 400, parser.error === '' ? 'bad request' : parser.error)
}

function eventOf(status: number): BridgeEvent {
  if (status === 401) return 'unauthorized'
  if (status === 404) return 'notFound'
  if (status >= 500) return 'error'
  return 'badRequest'
}

function failure(status: number, error: string): Reply {
  const reply: AppError = { ok: false, error }
  return jsonReply(status, reply, eventOf(status))
}

// The 405 of a method the route doesn't take; allow names those it does.
function wrongMethod(allow: string): Reply {
  const reply = failure(405, 'method not allowed')
  reply.headers.push(['Allow', allow])
  return reply
}

// The JSON as ASCII: past it, each UTF-16 unit as its escape (a pair stays a
// pair), so the C++ side's Latin-1 loses nothing and the length is the size.
function jsonReply(status: number, value: AppError | AppStatus | AppDownloadQueued | AppDownloadState | AppLoginSaved | AppLogKept | AppPostsQueued | AppKnownPosts | AppCancelled | DebugReply, event: BridgeEvent): Reply {
  const body = JSON.stringify(value).replace(NON_ASCII, (c) => `\\u${`000${c.charCodeAt(0).toString(16)}`.slice(-4)}`)
  return { status, body, headers: [], event }
}

/**
 * reply as HTTP/1.1: its status line, Content-Type: application/json (or
 * text/html for the page),
 * Content-Length, Cache-Control: no-store, X-Content-Type-Options: nosniff,
 * Connection: close, its own headers, then the body. A stream's or a report's
 * is text and has no length: the transport writes what follows the head; a
 * capture's too, a PNG.
 */
export function toHttp(reply: Reply): string {
  const reason = REASONS[reply.status] === undefined ? 'Error' : REASONS[reply.status]
  // No length for a stream, a report or a capture: it ends when the
  // connection closes.
  const kind =
    reply.capture !== undefined
      ? 'image/png'
      : reply.stream === undefined && reply.report === undefined
        ? `${reply.html === true ? 'text/html; charset=utf-8' : 'application/json'}\r\nContent-Length: ${reply.body.length}`
        : 'text/plain; charset=utf-8'
  let http =
    `HTTP/1.1 ${reply.status} ${reason}\r\n` +
    `Content-Type: ${kind}\r\n` +
    'Cache-Control: no-store\r\n' +
    'X-Content-Type-Options: nosniff\r\n' +
    'Connection: close\r\n'
  for (const [name, value] of reply.headers) http += `${name}: ${value}\r\n`
  return `${http}\r\n${reply.body}`
}

/**
 * What the transport calls once feed() is past incomplete: the reply's bytes,
 * a line for the log (the method and the path, never the token nor the body)
 * and the event for the notification. surface is the listener the request
 * came to (routeOn()).
 */
export function respond(parser: Parser, token: string, app: BridgeApp | null, surface: Surface): Answer {
  if (parser.state === 'complete') {
    const reply = routeOn(parser.request, token, app, surface)
    // None for the debug routes, read in a loop (GET /debug/log?since=N), nor
    // for the script's log, sent every few seconds: a line each would fill
    // the very log they read or write.
    if (parser.request.path.indexOf(DEBUG_PREFIX) === 0 || parser.request.path === LOG_PATH) {
      const answer: Answer = { http: toHttp(reply), status: reply.status, event: reply.event, log: '' }
      if (reply.stream !== undefined) answer.stream = reply.stream
      if (reply.report !== undefined) answer.report = reply.report
      if (reply.capture !== undefined) answer.capture = reply.capture
      return answer
    }
    const line = `${parser.request.method} ${parser.request.path.slice(0, 64)}`.replace(PRINTABLE, (c) => (c === ' ' ? c : '?'))
    return { http: toHttp(reply), status: reply.status, event: reply.event, log: `${line}: ${reply.status}` }
  }
  const reply = refusal(parser)
  return { http: toHttp(reply), status: reply.status, event: reply.event, log: `refused (${reply.status}): ${parser.error}` }
}

// UTF-8 bytes (Latin-1, one per character) as text; null if they aren't
// UTF-8: a stray or missing continuation byte, an overlong form, a surrogate,
// or past U+10FFFF.
function fromUtf8(bytes: string): string | null {
  const units: string[] = []
  let i = 0
  while (i < bytes.length) {
    const first = bytes.charCodeAt(i)
    let size = 1
    let least = 0
    let code = first
    if (first >= 0x80) {
      if (first >= 0xc2 && first <= 0xdf) {
        size = 2
        least = 0x80
        code = first & 0x1f
      } else if (first >= 0xe0 && first <= 0xef) {
        size = 3
        least = 0x800
        code = first & 0x0f
      } else if (first >= 0xf0 && first <= 0xf4) {
        size = 4
        least = 0x10000
        code = first & 0x07
      } else {
        return null
      }
      if (i + size > bytes.length) return null
      for (let k = 1; k < size; ++k) {
        const next = bytes.charCodeAt(i + k)
        if ((next & 0xc0) !== 0x80) return null
        code = (code << 6) | (next & 0x3f)
      }
      if (code < least || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff)) return null
    }
    if (code < 0x10000) {
      units.push(String.fromCharCode(code))
    } else {
      code -= 0x10000
      units.push(String.fromCharCode(0xd800 + (code >> 10), 0xdc00 + (code & 0x3ff)))
    }
    i += size
  }
  return units.join('')
}
