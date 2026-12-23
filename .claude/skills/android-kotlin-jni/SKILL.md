---
name: android-kotlin-jni
description: "Use when touching OwlView's Android side: Kotlin in android/src/**/*.kt, android/AndroidManifest.xml, android/build.gradle.kts, the C++ in src/android/ or any QJniObject, callStaticMethod, registerNativeMethods, external fun or @JvmStatic; when adding or asking for an Android permission (qt_add_android_permission, READ_MEDIA_*, POST_NOTIFICATIONS, MANAGE_EXTERNAL_STORAGE, special access, pm grant), a foreground service, an activity, provider, intent filter or <queries> entry; when logcat shows NoSuchMethodError, NoSuchFieldError, UnsatisfiedLinkError, ClassNotFoundException, SecurityException, MissingForegroundServiceTypeException or INSTALL_FAILED_CONFLICTING_PROVIDER; when a Kotlin call from C++ silently does nothing; when bumping AGP, Kotlin, the SDK or re-syncing Qt's manifest template."
---

# OwlView's Android side: Kotlin, JNI, permissions, manifest

The app is C++ and QML on Qt; everything Android-only is Kotlin in
`android/src/com/rocha/owlview/` (no `.java` anywhere, the user's choice),
reached from C++ by JNI. **The JNI boundary fails only at run time:** a wrong
class name, signature or a missing `@JvmStatic` compiles, builds an APK, and
then logs `NoSuchMethodError` (which `QJniObject` clears, so the feature just
does nothing). A green build proves nothing about the boundary: verify on the
compiled class and on the phone (section Verify).

## Where things are

| What | Where |
|---|---|
| Kotlin classes | `android/src/com/rocha/owlview/*.kt`, package `OWL_JAVA_PACKAGE`; `cmake/addresses.cmake` stops the configure if they move |
| The one class in Qt's package | `android/src/org/qtproject/qt/android/QtCameraRoom.kt`: reaches package-private members of `Qt6Android.jar`, so a Qt upgrade breaks the build, not the app. Only for that |
| C++ that calls Java | `git grep -l QJniObject -- src` (`src/android/{app,screen,notify}/`, `storage/`, `jobs/`, `media/`, `connection/`) |
| Java calls whose exception matters | `src/android/jnicall.h`: `jni::call`, `jni::callInt`, `jni::takeException` |
| Class names | `OWL_JNI_CLASS("X")` (slashes, for JNI) and `OWL_JAVA_CLASS("X")` (dots, for `setClassName`) in `src/core/addresses.h`; never the literal |
| Manifest | `android/AndroidManifest.xml`, a copy of Qt's template; `androiddeployqt` fills the `%%INSERT_…%%` markers |
| Permissions | `qt_add_android_permission` in the `if(ANDROID)` block of `CMakeLists.txt`, never `<uses-permission>` in the manifest |
| Runtime and special-access flow | `AppAccess.kt` (`granted`, `request`, `askAtStart`, `answered`, `hasMediaAccess`, `askMediaAccess`) |
| Gradle | `android/build.gradle.kts`; how it is built, versions, memory, logs: the `gradle` skill (`.claude/skills/gradle/`) |
| Values the manifest and Kotlin need | a one-line `#define OWL_X "…"` in `addresses.h`, `serveraddresses.h`, `pathaddresses.h` or `webaddresses.h` becomes `${OWL_X}` in the manifest and `BuildConfig.OWL_X` in Kotlin (via `qtmediaplayer.properties`) |
| `android/res/xml/shortcuts.xml` | takes no placeholder; the configure checks it against `addresses.h` |

## Calling Kotlin from C++

1. **The target is static on the class C++ names.** In an `object` or a
   `companion object`, mark the function `@JvmStatic` and a constant
   `const val`. Without it the method lives on `X$Companion` (or on
   `X.INSTANCE` for an `object`), and `callStaticMethod` on `X` finds nothing.
2. **The signature string follows the Kotlin types:**

   | Kotlin | JNI | Kotlin | JNI |
   |---|---|---|---|
   | `Int` | `I` | `String` / `String?` | `Ljava/lang/String;` |
   | `Long` | `J` | `ByteArray` | `[B` |
   | `Boolean` | `Z` | `IntArray` | `[I` |
   | `Float` / `Double` | `F` / `D` | `Context` | `Landroid/content/Context;` |
   | `Unit` | `V` | `Activity` | `Landroid/app/Activity;` |
   | **`Int?`** | **`Ljava/lang/Integer;`** (boxed, not `I`) | `List<T>` | `Ljava/util/List;` |

3. **Pick the call by what a failure means.** `QJniObject::callStaticMethod<T>`
   when logging the failure is enough; `jni::call`/`jni::callInt` when the
   caller needs the Java exception's text (it is shown to the user or decides
   what happens next).
4. **Threads.** C++ runs on Qt's thread, not Android's main thread: Kotlin that
   touches views or the window hops with `activity.runOnUiThread { … }` (as
   `FullScreen.kt` and `RefreshRate.kt` do).
5. **Context.** `QNativeInterface::QAndroidApplication::context()`; keep it with
   `env->NewGlobalRef` if it is used after the current call (`appexit.cpp`).

## Calling C++ from Kotlin (natives)

1. Kotlin: `@JvmStatic private external fun name(…)` in the `object` or
   companion.
2. C++: `void onName(JNIEnv*, jclass, …)`, registered **once, by the C++ that
   first needs it**, before Kotlin can call it:
   `static const bool registered = [] { QJniEnvironment env; auto* const f = std::bit_cast<void*>(&onName); return env.registerNativeMethods(kClass, {{"name", "(…)V", f}}); }();`
   and log when it is `false`. `std::bit_cast`, never `reinterpret_cast`
   (repo rule).
3. The native runs on Android's thread: copy `jstring`s to `QString` first
   (local references die when it returns), then hop to Qt's thread with
   `QMetaObject::invokeMethod(qApp, [=] { … }, Qt::QueuedConnection)`.
4. A process Android started for a service alone has no Qt: calling the
   `external fun` throws `UnsatisfiedLinkError`, which the Kotlin catches.
5. **The complete example:** `android/src/com/rocha/owlview/AppExit.kt` with
   `src/android/app/appexit.cpp` (both directions, the global context, the
   catch, the queued hop).

## Permissions

- **Declare** in `CMakeLists.txt`, in the group that fits, with a comment naming
  who uses it: `qt_add_android_permission(MediaPlayerApp NAME android.permission.X)`.
  `androiddeployqt` writes it at `%%INSERT_PERMISSIONS`.
- **Know its kind; each is granted differently:**

  | Kind | Examples here | Granted by | Check on the phone |
  |---|---|---|---|
  | normal | `WAKE_LOCK`, `FOREGROUND_SERVICE_*`, `ACCESS_WIFI_STATE` | install | `dumpsys package` |
  | runtime | `READ_MEDIA_*`, `POST_NOTIFICATIONS` | a dialog (`AppAccess.askAtStart`/`request`); the maestro's `adb install -r -g` grants them all, so a test install never shows it | `dumpsys package <pkg> \| grep granted=` |
  | special access | `MANAGE_EXTERNAL_STORAGE`, `MANAGE_MEDIA`, `WRITE_SETTINGS`, `PACKAGE_USAGE_STATS`, `SYSTEM_ALERT_WINDOW`, `REQUEST_IGNORE_BATTERY_OPTIMIZATIONS` | the user, on its own Settings screen (`AppAccess` opens it); `-g` doesn't | `appops get <pkg>` |
  | signature/development | `DUMP` | only `pm grant <pkg> android.permission.DUMP` | `dumpsys package` |

- A permission the settings panel lists also needs its key in `AppAccess`'s
  `granted()` and `request()`.
- To see the runtime dialog again: `pm revoke <pkg> android.permission.X`, then
  start the app (ask the user first; section Rules).
- Release, `.debug` and `.reldebug` are three apps: grants are per package.

## Foreground services

All four parts, or Android throws at `startForeground()`, at run time only:
1. `<service android:name="${OWL_JAVA_PACKAGE}.X" android:foregroundServiceType="…" android:exported="false">` in the manifest;
2. the matching `FOREGROUND_SERVICE_<TYPE>` (and `FOREGROUND_SERVICE`) in `CMakeLists.txt`;
3. `startForeground(id, notification, ServiceInfo.FOREGROUND_SERVICE_TYPE_…)` with a type the manifest lists;
4. `specialUse` also needs the `android.app.PROPERTY_SPECIAL_USE_FGS_SUBTYPE` property (`BridgeService`).

The notification needs `POST_NOTIFICATIONS`.

## The manifest

- **Qt's template:** keep every `-- %%INSERT_…%% --` marker. On a Qt upgrade,
  diff against `<Qt>/src/android/templates/AndroidManifest.xml` and carry over
  Qt's changes.
- **Names and authorities:** components are `${OWL_JAVA_PACKAGE}.X`;
  authorities are `${applicationId}.x`. A fixed authority makes the second of
  the three packages fail to install (`INSTALL_FAILED_CONFLICTING_PROVIDER`).
- **Other apps** (Android 11+ hides them): a `<queries>` entry, its value a
  placeholder from `addresses.h`.
- **`exported`:** `false` unless another app must reach the component.
  `PlayerActivity` is exported for its intents, so its extras (`devArgs`) are
  untrusted input.
- **Image Board Helper's intent** (`EXTRA_MODE`, `EXTRA_POST_*` from
  `BuildConfig.OWL_EXTRA_*`): a change goes into both repositories together
  (root `CLAUDE.md`, Image Board Helper).

## Verify

1. **Build:** `native maestro B -B` (see the maestro's options). This proves
   syntax only.
2. **Signatures from the compiled class**, never from memory:
   `find build/build-no-op/android-build -name 'AppExit*.class'`, then
   `javap -s -p <that .class>`; the `descriptor:` lines are the exact strings
   the C++ must use. Both the container's and Termux's `javap` work.
3. **What the APK declares:** natively, `aapt2 dump permissions <apk>` and
   `aapt2 dump xmltree --file AndroidManifest.xml <apk>` (the merged manifest);
   the maestro copies every signed APK to `ready-apk/`.
4. **On the phone, after the install:**
   `adb -s "$(native --adb)" logcat -d | grep -E 'NoSuchMethodError|NoSuchFieldError|UnsatisfiedLinkError|ClassNotFoundException|MissingForegroundServiceType|ForegroundServiceStartNotAllowed|SecurityException'`
   (from the container, `fadb`), plus the app's own warnings (category
   `kAndroid`, e.g. "not registered"). Granted permissions:
   `dumpsys package <pkg>`.

## Rules

- Kotlin only; a new Android class goes in `android/src/com/rocha/owlview/`.
- Every address or package name lives in its header in `src/core/` first:
  `addresses.h` (Android), `serveraddresses.h`, `pathaddresses.h`,
  `webaddresses.h`. CMake doesn't read `resourceaddresses.h` nor
  `creditlinks.h`.
- A change to the app (Kotlin, manifest, a permission in CMake) bumps the patch
  in `VERSION` in the same commit (root `CLAUDE.md`, "Versão").
- Install only through the maestro (`adb install -r -g`), never Android's
  installer (Play Protect), except a release the user asks to watch. Never
  uninstall on `INSTALL_FAILED_UPDATE_INCOMPATIBLE`, never sign the release
  with the debug key, never switch on wireless debugging.
- The phone is the user's: ask before starting the app, revoking a permission or
  sending input; never capture its screen.

## Common mistakes

| Symptom | Cause |
|---|---|
| Feature silently does nothing; `NoSuchMethodError` in logcat | no `@JvmStatic`, or a signature written from memory (`Int?` as `I`) |
| `UnsatisfiedLinkError` from Kotlin | native not registered yet (the C++ that registers it hasn't run), or a service-only process with no Qt |
| Crash or `SecurityException` at `startForeground` | one of the four foreground-service parts missing |
| Permission dialog never appears in a test | the maestro installs with `-g`; revoke it first |
| `INSTALL_FAILED_CONFLICTING_PROVIDER` on `.debug` | a provider authority without `${applicationId}` |
| Build breaks after a Qt upgrade in `QtCameraRoom.kt` | Qt renamed the package-private member it reaches; adapt it, don't move it |
| Placeholder `${OWL_X}` not replaced | the `#define` isn't one line of `"text"` or a number, or is in a header CMake doesn't read |
