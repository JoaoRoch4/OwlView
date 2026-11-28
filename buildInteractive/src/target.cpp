#include "target.hpp"

#include <format>

namespace build_interactive {

namespace {

// targets.py's presets. The APK's own is in build-standard/, not build/
// (2026-11-17, the user's request): ./build is this program's launcher.
const Target kApk{"android", "build-standard", "C++, QML, Gradle"};
const Target kApkMax{"android-max", "build-max", "C++, QML, Gradle"};
// The debuggable APK (-D): the C++ in Debug.
const Target kApkDebug{"android-debug", "build-debug",
                       "C++ (Debug), QML, Gradle", true};
// The same debuggable APK, its C++ optimized with full debug info (-X).
const Target kApkRelDebug{"android-relwithdebinfo", "build-relwithdebinfo",
                          "C++ (RelWithDebInfo), QML, Gradle", true};
const Target kTermux{"termux", "build-termux", "C++, QML"};
const Target kTermuxMax{"termux-max", "build-termux-max", "C++, QML"};
const Target kTermuxPreview{"termux-preview", "build-termux-preview",
                            "C++, QML"};
// --cloud: the APK GitHub Actions built, its artifact downloaded where
// unsigned_apk() looks.
const Target kCloud{"android-ci-max", "build-cloud", "GitHub Actions"};

// for_here(): on the PC, an APK's preset is its pc-* twin, in the same dir.
Target for_here(Target target, bool on_pc) {
  if (on_pc && target.uses_gradle()) target.preset = "pc-" + target.preset;
  return target;
}

}  // namespace

std::string Variant::package() const {
  return debuggable ? std::format("{}.debug", kAppPackage)
                    : std::string(kAppPackage);
}

std::string Variant::activity() const {
  return std::format("{}/{}.PlayerActivity", package(), kClassPackage);
}

std::string Variant::signed_name() const {
  return debuggable ? "MediaPlayerApp-debug-signed.apk"
                    : "MediaPlayerApp-signed.apk";
}

std::string Variant::keystore(std::string_view home) const {
  return std::format("{}/.android/{}.keystore", home,
                     debuggable ? "debug" : "release");
}

std::string Variant::key_alias() const {
  return debuggable ? "androiddebugkey" : "release";
}

std::string Variant::keystore_pass(std::string_view home) const {
  if (debuggable) return "pass:android";
  return std::format("file:{}/.android/release.pass", home);
}

std::string Target::unsigned_apk() const {
  const std::string outputs = build_dir + "/android-build/build/outputs/apk";
  return debuggable ? outputs + "/debug/android-build-debug.apk"
                    : outputs + "/release/android-build-release-unsigned.apk";
}

std::string Target::signed_apk() const {
  return build_dir + "/android-build/" + variant().signed_name();
}

bool Target::uses_gradle() const { return parts.contains("Gradle"); }

Target target_for(const Options& options, bool on_pc) {
  if (options.has("cloud")) return kCloud;
  if (options.has("preview")) return kTermuxPreview;
  if (options.has("termux")) {
    return options.has("max-optimization") ? kTermuxMax : kTermux;
  }
  if (options.has("debuggable")) return for_here(kApkDebug, on_pc);
  if (options.has("rel-with-deb-info")) return for_here(kApkRelDebug, on_pc);
  return for_here(options.has("max-optimization") ? kApkMax : kApk, on_pc);
}

}  // namespace build_interactive
