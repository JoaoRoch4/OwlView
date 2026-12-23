---
name: cloud-builds
description: "Use for anything about QtMediaPlayer's GitHub Actions: dispatching or watching Build APK (release, debug, relDbg), Tests, X11, tidy or Warm caches; installing a cloud APK with native maestro B -g or -Ag; a run that failed, timed out, ran out of disk or was cancelled; the Actions caches; pushing to main while a run is going; auditing the cloud's runs."
---

# Builds in the cloud

The workflows build in GitHub Actions what the phone would build slowly.
Minutes and the 10 GB cache budget are paid; a push to `main` can cancel
what someone is waiting for. Build speed itself (PCH, unity blocks, ccache,
linker): the `build-optimization` skill; the Tests workflow and failing
tests: the `cloud-tests` skill.

## The workflows

| Workflow | Starts on | What it gives |
|---|---|---|
| `build-apk.yml` | push to main; `gh workflow run build-apk.yml --ref main [-f variant=debug\|relDbg] [-f lint_only=true]` | artifact `MediaPlayerApp-unsigned` (release, `android-ci-max`), `-debug`, `-relDbg`; then qmllint, red on a finding |
| `tests.yml` | push touching `src/`, `tests/`, the QML or itself; `gh workflow run tests.yml --ref main` | Qt Test (host and screen tests), job `protocol` (TypeScript) |
| `x11.yml` | push touching QML or `src/`; `-f tour=<name>` runs `.github/x11/tours/<name>.sh`; `-f perf=true` records the app with perf through the tour (privileged container) | the whole app in Xvfb, artifact `x11-shots` (with perf: `perf-dsos.txt`, `perf-self.txt`, `perf-children.txt`, `perf-app.txt`, `perf-threads.txt`); red on a QML runtime error |
| `tidy.yml` | by hand only (`gh workflow run tidy.yml`, ~19 min) | clang-tidy; `-f tidy_fix=true` uploads `tidy-fixes.patch` |
| `warm-caches.yml` | by hand only | dispatches the three Build APKs, Tests and X11 to refill every cache |

Each has `concurrency` with `cancel-in-progress`: a new run of the same
group (workflow, branch, and for Build APK the variant) cancels the older.

## Before pushing to main

List what runs (`gh run list --limit 8`). If a Build APK someone waits for
(an APK to install) is running, **commit, don't push**: push once it ends,
by a background job that polls it (below). A push that touches the
workflows or `src/` restarts Build APK, Tests and X11.

## Dispatching and watching

- Dispatch, then find the run: `gh run list --workflow <file> --limit 1 --json databaseId,status`.
- **Watch by polling the status**, never by trusting `gh run watch`'s exit (it returned at once, mid-run, and a notification said a running build had ended):
  `while [ "$(gh run view <id> --json status --jq .status)" != completed ]; do sleep 60; done; gh run view <id> --json conclusion --jq .conclusion`
  in a background job (`run_in_background`), one job per thing awaited.
- Current step of each run: `gh run view <id> --json jobs --jq '.jobs[]|.name+": "+([.steps[]|select(.status=="in_progress")|.name]|join(","))'`.
- Tell the user through Termux when a long wait ends (they asked for it): `native sh -c "P=/data/data/com.termux/files/usr; PATH=\$P/bin:/system/bin; termux-notification --id claude-builds --title 'Claude: builds na nuvem' --content '<text>' --priority high"` — the same `--id` updates one notification instead of piling them up. Send a correction at once if one was wrong.

## Installing a cloud APK

`native maestro B -g` (release) or `-Ag` (all three; the maestro, since 2026-12-05 in place of `./buildApk.py`, now in `~/projects/archive/Legacy/`) downloads, signs with
the release or debug key and installs over adb. It refuses a red run even
when the APK artifact exists: a failure after the upload (qmllint, disk)
still needs a green rerun. Chain it after the poll above, and notify.

## When a run fails

| Symptom (log or annotation) | Cause | Fix |
|---|---|---|
| `No space left on device` | a cold build (vcpkg, RelWithDebInfo objects) filled the runner | the `Free disk space` step in `build-apk.yml`; extend it if needed |
| `The job has exceeded the maximum execution time` (the run shows `cancelled`) | something hung; the real failure is in an earlier step (Tests: the gestures step after a failed build) | read the earlier steps' logs; don't raise the timeout before finding what hung |
| `cancelled` with no error and no timeout annotation | a newer run of the same group | expected; check what replaced it |
| vcpkg rebuilds every port in a later step (`A suitable version of cmake was not found`, `Restored 0 package(s)`) | a configure without the preset lost `VCPKG_FORCE_SYSTEM_BINARIES`, vcpkg fetched its own cmake, every ABI hash changed | the job's `env:` sets it (Build APK); X11 and Tests should too if they ever reconfigure |
| A cold run cancelled by a push saves nothing (its vcpkg ports are lost) | the save steps run only when not cancelled | don't push while a cold run builds vcpkg; `warm-caches.yml` after clearing |
| Every vcpkg cache of the branch gone after a red configure | the prune step ran with an empty key to keep and deleted them all (until 2026-12-23) | fixed: the prune needs the key, and a failed configure saves its libraries as `…-failed-<run>` |
| `maestro B -g`: "no adb and no Shizuku to install with" | the wireless-debugging port changed | `native --adb` (or the port the user gives: `-P <port>`), then `-g` again |
| `[0/1] Re-running CMake...` in a later step | a CMake-watched file changed after the build | nothing a build writes may be in `CMAKE_CONFIGURE_DEPENDS` |
| qmllint red, APK uploaded | a QML finding (`gh run view <id> --log \| grep "to fix"`) | fix the QML; `-g` refuses the run until then |
| `startup_failure`, every run of a kind failing at once | the account (minutes, spending limit, billing) | ask the user to look at the run's page |

## Caches

ccache per preset, vcpkg archives, the Ubuntu packages (`apt-*`, `.github/apt-install.sh`), Qt (`qt-android-*`
and `qt-desktop-*`, which every workflow shares), and `builddir-*`
(`build/build-ci/unitybuild/`, `build/build-ci/thinlto-cache/`, `build/build-linux-ci/unitybuild/`: their path moved into build/ on 2026-12-03, so the first runs after it start those empty). `gh cache list` shows them;
`.github/prune-caches.sh` keeps the newest of each prefix. Clearing them
all (`gh cache delete --all`, only when the user asks) makes every next run
cold: then `gh workflow run warm-caches.yml`, and judge no run's speed
until the caches are back. Measured 2026-11-23, cold against warm: Build APK
release 0/103 ccache hits against 90/102 (88 %), a job of 4.6 min warm;
debug 3.8 min warm. A job that never succeeds never saves the caches the
`actions/cache` post step keeps (Tests' vcpkg and apt). A cache's version includes its `path:` list:
a new path gets a cache step of its own.

The jobs run on the runner's Ubuntu, not in a container. From 2026-12-20 to
2026-12-23 they ran in `fedora:rawhide`, for its Qt 6.12.1: every run
downloaded its packages again (about a minute), Build APK also Android Studio
(48 s, unused). The user had it undone; don't bring a container back.

## Auditing the runs for anomalies

Read-only: never push, dispatch, cancel, rerun or delete caches while
auditing. Per run, `gh run view <id> --json jobs` (step timings),
`gh run view <id> --log` and the job's annotations
(`gh api repos/JoaoRoch4/OwlView/check-runs/<job id>/annotations`). Check:

1. **Step durations**: which steps dominate; anything far slower than usual (qmllint, Gradle, androiddeployqt, apt, Qt, vcpkg).
2. **Caches**: each restore (exact hit, a restore-key, or "Cache not found"), each save's size, the `builddir-*` cache, ccache's stats after the build (hit rate, size against `CCACHE_MAXSIZE`), vcpkg ports rebuilt that should have been restored.
3. **Repeated work**: `Re-running CMake`, a second `vcpkg install`, the same object compiled twice, downloads every run.
4. **Disk**: the `Free disk space` step's df before and after; low-space warnings.
5. **Warnings and errors** that are new or suspicious, and the qmllint findings.
6. **Unity blocks**: the count, and whether the post-build step kept the times in `blocks.tsv`.
7. **Cost**: minutes per run, and which anomaly costs the most.

Compare a run only with one in the same state: a run after the caches
were cleared is cold, not a regression. Report each anomaly with the run,
the step, the log line quoted with its time, the likely cause and the file
to change, ordered by the minutes it costs; and what looked normal.

## Not ours to run

The `Dev Environment Prebuilds` workflow (github-codespaces[bot]) is the
Codespaces prebuild, switched off by the user on 2026-11-23 in Settings →
Codespaces; `gh workflow disable` refuses it (HTTP 422). If it comes back,
cancel its run and tell the user where to switch it off.
