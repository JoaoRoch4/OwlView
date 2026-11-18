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
   * empty for none. The download's id (> 0, valid while the app runs), or 0
   * if it couldn't be queued.
   */
  queueDownload(url: string, referer: string, title: string, reduce: boolean): number
  /** null for an id the app doesn't know (or no longer lists). */
  downloadState(id: number): BridgeDownloadState | null
}
