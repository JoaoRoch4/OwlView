// What the C++ transport (src/scriptbridge.cpp) hands the protocol
// (bridge.mts) as `app`: the managers behind the server, on the GUI thread.
// Its methods are ScriptBridge's Q_INVOKABLEs; the tests stand in a fake.

/** A download asked by the userscript, as checked by the protocol. */
interface BridgeDownloadState {
  status: AppJobStatus
  /** 0 to 1; -1 while unknown. */
  progress: number
  /** The saved file's path once done; empty before. */
  file: string
  /** Why it failed; empty otherwise. */
  error: string
  /** For a download with reduce: its conversion, once there is one. */
  reduce: { status: AppJobStatus | 'waiting' | 'fits', progress: number } | null
}

interface BridgeApp {
  /** The app's version name. */
  version(): string
  /**
   * Queues a download: links already checked as http(s), referer and title
   * empty for none. postUrl is the image board's post the file is, and
   * postJson what gallery-dl would write of it (category, id, source, and
   * with the tags the rating and the tags_* lists); both empty for none.
   * The download's id (> 0, valid while the app runs), or 0 if it couldn't
   * be queued.
   */
  queueDownload(url: string, referer: string, title: string, reduce: boolean, postUrl: string, postJson: string): number
  /** null for an id the app doesn't know (or no longer lists). */
  downloadState(id: number): BridgeDownloadState | null
  /**
   * Keeps a board's login for the app's own requests (BoardLogins): site is
   * its host, apiKey and cookie '' to keep what the app has. What it kept:
   * 1 the key, 2 the cookie, 3 both, 0 neither. Absent: /v1/login is 404.
   */
  saveLogin?(site: string, apiKey: string, cookie: string): number
  /**
   * Writes one line of the script's log to the app's log (owl.bridge.ibh.script):
   * time in ms since 1970, level debug, info, warn or error. Absent:
   * /v1/log is 404.
   */
  scriptLog?(time: number, level: string, text: string): void
  /**
   * What the app has of the post id on site (a host and a post id, already
   * checked): 'saved' (its file is in the app's database, or downloaded in
   * this run), 'queued' (waiting, downloading or paused), 'failed' (its
   * last download in this run failed) or 'none'. Absent: /v1/known is 404.
   * md5 is the file's (lowercase), '' when the script didn't send one:
   * a file the app has under any post is 'saved' too.
   */
  knownPost?(site: string, id: string, md5: string): AppPostKnown
  /**
   * Stops the download id (from /v1/download or /v1/posts), waiting,
   * running or paused: whether it stopped (one done, failed, cancelled or
   * unknown didn't). Absent: /v1/cancel is 404.
   */
  cancelDownload?(id: number): boolean
  /**
   * The debug app's DebugBridge (src/debugbridge.h); absent or null in the
   * release app, where /debug/* is 404.
   */
  debug?: DebugApp | null
}

/**
 * What the debug routes (debug.mts) ask of the app. Each answer is JSON
 * text: DebugBridge lives in the QML engine, the protocol in an engine of
 * its own, and a JavaScript value doesn't cross between them.
 */
interface DebugApp {
  /** {thumbs, memory, screen}. */
  state(): string
  /** {lines: [{seq, time, text}], last}: the lines after since. */
  log(since: number): string
  /** {items: [...], truncated}, or {hidden: true}. */
  tree(): string
  /** {endsInMs}, {busy: true} or {hidden: true}. */
  gesture(kind: 'tap' | 'hold' | 'drag', x1: number, y1: number, x2: number, y2: number, ms: number): string
  /** {x, y}: the center of the first visible item named so; or {missing: true}. */
  find(objectName: string): string
  /** {done: true}, or {error}. args: the command's arguments as JSON text. */
  command(name: string, args: string): string
  /** Why Android's shell can't be asked for a report now; '' when it can. */
  systemMissing(): string
}

/** A debug answer's fields, as the app's JSON had them (ok is added). */
interface DebugReply {
  [field: string]: unknown
}
