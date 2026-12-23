# Code rules

[Português](Regras-de-codigo.md) · **English**

## C++

- **Google style** (`.clang-format`); every build formats first. A reformat goes in a commit of its own.
- **Clean clangd:** `clangd --check=<arquivo> --check-locations=false` prints no diagnostics. clangd reads `<build>/clangd/`, which has each member of the unity blocks with its block's command.
- **No `reinterpret_cast`:** the casts a C API forces (JNI, FFmpeg) are `std::bit_cast`; where the API takes bytes, `std::span<const std::byte>`.
- Every `<nome>.cpp` in `src/` whose header has `Q_OBJECT` ends with `#include "moc_<nome>.cpp"  // IWYU pragma: keep`.
- The PCH never contains a project header.
- A new file goes into a unity block of its own on the next configure; members are edited in place.
- **Never write to disk on the GUI thread**: use `StateFile`.
- **No addresses written in the code:** hosts, ports, URLs, absolute paths, resources, the package of the app and of the Kotlin classes, the extras and other apps' packages are `OWL_*` macros from `src/core/addresses.h` and the headers beside it, one per subject; a new address goes in there first.
- **Namespaces follow the folders:** all C++ in `src/` lives in `owl::<categoria>[::<subcategoria>]` (the one for `src/library/playlist/` is `owl::library::playlist`), and a reference to another category starts with `owl::`. Includes stay flat (`#include "x.h"`), so no header repeats another one's name.
- **The log is `owl::core::applog`** (`src/core/applog/`): `owl::core::applog::info(owl::core::applog::kMedia, "…{}", x)`, with `trace`, `debug`, `warning` and `error`. No `qDebug`/`qInfo`/`qWarning`/`qCritical`/`qFatal` and no `Q_LOGGING_CATEGORY` in `src/`: configure stops.
- **Mutex:** `owl::core::Mutex` and `owl::core::MutexLocker` (`src/core/threadsafety.h`), each guarded piece of data marked with `OWL_GUARDED_BY`; clang rejects an access without the lock at build time (`-Werror=thread-safety`).
- **Documentation comments in Javadoc style** (`/** */`, the first sentence is the summary); Doxygen must not warn.
- **The Android side is all Kotlin** (`android/src/com/rocha/owlview/`); what C++ calls through JNI is `@JvmStatic` or `const val` in the `companion object`.
- New logic comes with a Qt Test test, and a UI feature with a UI test ([Tests](Testes-en.md)).

## Strongly typed QML

- C++ hands QML typed values: `Q_GADGET` + `QML_VALUE_TYPE` value types (`FINAL` members, defaulted `operator==`) or `QList`s of them, never `QVariantMap`/`QVariantList`.
- Every `Q_PROPERTY` is `FINAL`; enum parameters of invokables are qualified with the class name.
- In QML: no `var` properties, every function with annotated parameters and return type, no default parameters, no `for…of`, no local arrow function called later, `pragma ComponentBehavior: Bound` where needed.
- The `qmllint` compiler category stays clean (`.qmllint.ini`: `MaxWarnings=0`). The only accepted note is "Member X of Y can be shadowed", and the only line with `// qmllint disable compiler` is the seek bubble's `mapToItem` (`qml/controls/PlaybackSeekControl.qml`).

## Interface

- Dark Material style (`#121212`), gray accent `#9E9E9E`, **no pure black**.
- Icons in `X.svg` / `X_Dark.svg` pairs.
- Strings are written in English (`qsTr`/`tr`) and translated in `i18n/qtmediaplayer_pt_BR.ts`. New text: regenerate with `lupdate`, translate the `unfinished` entries and check with `lrelease` ("0 unfinished").

## What never to do

- Swap OpenGL ES for Vulkan.
- Put OpenSSL in the APK (TLS is FFmpeg's mbedTLS).
- Sign the release with the debug key, or uninstall the app on a signature conflict.
- Install through the Android installer (Play Protect): only adb or Shizuku.
