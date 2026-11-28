// The CMake presets a run builds and the APK it makes: buildapk/targets.py and
// buildapk/variant.py.
#pragma once

#include <string>

#include "options.hpp"

namespace build_interactive {

// The installed app (OwlView since 0.0.1; com.example.qtmediaplayer before)
// and its classes' package, the Gradle namespace the JNI names follow: the
// debuggable APK adds a suffix to the first, never to the second
// (buildapk/variant.py).
inline constexpr std::string_view kAppPackage = "com.rocha.owlview";
inline constexpr std::string_view kClassPackage = "com.example.qtmediaplayer";

// The release APK (the user's app) or the debuggable one beside it (-D, -X),
// each with its package, its key and its file.
struct Variant {
  bool debuggable = false;

  std::string package() const;
  // For am start -n: the package, then the class's full name (the class
  // keeps kClassPackage in every APK).
  std::string activity() const;
  std::string signed_name() const;
  // home: the one holding ~/.android (Termux's on the phone).
  std::string keystore(std::string_view home) const;
  std::string key_alias() const;
  // apksigner's --ks-pass: the debug key's well-known password, the release
  // key's from its file (never on a command line).
  std::string keystore_pass(std::string_view home) const;
};

// A configure preset of CMakePresets.json and its build directory.
struct Target {
  std::string preset;
  std::string build_dir;
  std::string parts;  // What its build step builds, for the step's name.
  bool debuggable = false;

  Variant variant() const { return Variant{debuggable}; }
  std::string cache() const { return build_dir + "/CMakeCache.txt"; }
  std::string vcpkg_installed() const { return build_dir + "/vcpkg_installed"; }
  std::string vcpkg_stamp() const {
    return vcpkg_installed() + "/.buildApk-installed";
  }
  // What Gradle made: assembleRelease's unsigned APK, or assembleDebug's.
  std::string unsigned_apk() const;
  std::string signed_apk() const;
  // The APK's builds (androiddeployqt and Gradle), not Termux's.
  bool uses_gradle() const;

  bool operator==(const Target&) const = default;
};

// cli.py's CommandLine.target(): the preset the options name (on the PC, an
// APK's pc-* one). Run after check().
Target target_for(const Options& options, bool on_pc);

}  // namespace build_interactive
