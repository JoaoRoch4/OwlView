#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "options.hpp"
#include "target.hpp"

using namespace build_interactive;

namespace {

Options parsed(std::vector<std::string> args) {
  auto result = parse_args(args);
  REQUIRE_MESSAGE(result.has_value(), result.error());
  return *result;
}

std::string parse_error(std::vector<std::string> args) {
  auto result = parse_args(args);
  REQUIRE_FALSE(result.has_value());
  return result.error();
}

std::string check_error(std::vector<std::string> args, bool on_pc = false) {
  Options options = parsed(std::move(args));
  auto error = check(options, on_pc);
  REQUIRE(error.has_value());
  return *error;
}

}  // namespace

TEST_CASE("letters combine, and one with a value goes last") {
  Options options = parsed({"-xj2"});
  CHECK(options.has("max-optimization"));
  CHECK(options.value("jobs") == "2");

  options = parsed({"-xka", "-o", "ytdlp"});
  CHECK(options.has("max-optimization"));
  CHECK(options.has("check-only"));
  CHECK(options.has("ast"));
  CHECK(options.values("only") == std::vector<std::string>{"ytdlp"});
}

TEST_CASE("words: a long name without dashes, whole or by a unique prefix") {
  Options options = parsed({"-b", "max", "log"});
  CHECK(options.has("no-boost"));
  CHECK(options.has("max-optimization"));
  CHECK(options.has("log"));
  CHECK_FALSE(options.has("log-file"));

  options = parsed({"debug", "jobs", "3", "only", "log"});
  CHECK(options.has("debuggable"));
  CHECK(options.value("jobs") == "3");
  // A value option takes the next word as it is, even an option's name.
  CHECK(options.values("only") == std::vector<std::string>{"log"});
  CHECK_FALSE(options.has("log"));

  CHECK(parsed({"port=5555"}).value("port") == "5555");
  CHECK(parse_error({"maxx"}).find("maxx") != std::string::npos);
  CHECK(parse_error({"no"}).find("ambiguous") != std::string::npos);
}

TEST_CASE("long options: whole, by a unique prefix, with = or a value after") {
  CHECK(parsed({"--max"}).has("max-optimization"));
  CHECK(parsed({"--no-tail"}).has("background"));
  CHECK(parsed({"--port=5555"}).value("port") == "5555");
  CHECK(parsed({"--log-file", "x.log"}).value("log-file") == "x.log");
  CHECK(parsed({"-o", "a", "--only", "b"}).values("only") ==
        std::vector<std::string>{"a", "b"});
  CHECK(parsed({"-j", "2", "-j", "4"}).value("jobs") == "4");

  CHECK(parse_error({"--no"}).find("ambiguous option: --no could match") !=
        std::string::npos);
  CHECK(parse_error({"-q"}) == "unrecognized arguments: -q");
  CHECK(parse_error({"-j"}) == "argument -j/--jobs: expected one argument");
  CHECK(parse_error({"-o", "-x"}) ==
        "argument -o/--only: expected one argument");
  CHECK(parse_error({"-jx"}) == "argument -j/--jobs: invalid int value: 'x'");
  CHECK(parse_error({"--log=1"}) ==
        "argument -l/--log: ignored explicit argument '1'");
}

TEST_CASE("the rules between options, in cli.py's words") {
  CHECK(check_error({"-gt"}).starts_with(
      "--cloud builds the APK on GitHub: not with --termux"));
  CHECK(check_error({"-tn"}).starts_with("--no-install, --port and --verbose"));
  CHECK(check_error({"-gC"}).starts_with("--check, --ast, --ir, --asm and"));
  CHECK(check_error({"-o", "x"}).starts_with("--only narrows the outputs"));
  CHECK(check_error({"-kc"}).starts_with("--check-only checks the build dir"));
  CHECK(check_error({"-kN"}).starts_with("--check-only --no-check without"));
  CHECK(check_error({"-j0"}) == "--jobs takes 1 or more");
  CHECK(check_error({"-Dx"}).starts_with("--debuggable is the APK's Debug"));
  CHECK(check_error({"-XD"}).starts_with("--rel-with-deb-info is the"));
  CHECK(check_error({"-wb"}).starts_with("--browsers-on keeps the browsers"));
  CHECK(check_error({"-Mg"}).starts_with("--free-memory makes room"));
  CHECK(check_error({"-t"}, true).starts_with("on the PC (no Termux here)"));
  CHECK(check_error({"-Bl"}).starts_with("--background gives the terminal"));

  Options options = parsed({"-p"});
  CHECK_FALSE(check(options, false).has_value());
  CHECK(options.has("termux"));  // --preview is a --termux build.
}

TEST_CASE("the preset the options name") {
  auto target = [](std::vector<std::string> args, bool on_pc = false) {
    Options options = parsed(std::move(args));
    REQUIRE_FALSE(check(options, on_pc).has_value());
    return target_for(options, on_pc);
  };
  // build-standard/, not build/: ./build is this program's launcher.
  CHECK(target({}) == Target{"android", "build-standard", "C++, QML, Gradle"});
  CHECK(target({"-x"}).preset == "android-max");
  CHECK(target({"-x"}).build_dir == "build-max");
  CHECK(target({"-t"}).preset == "termux");
  CHECK(target({"-tx"}).build_dir == "build-termux-max");
  CHECK(target({"-p"}).preset == "termux-preview");
  CHECK(target({"-D"}) == Target{"android-debug", "build-debug",
                                 "C++ (Debug), QML, Gradle", true});
  CHECK(target({"-X"}).preset == "android-relwithdebinfo");
  CHECK(target({"-X"}).debuggable);
  CHECK(target({"-g"}) ==
        Target{"android-ci-max", "build-cloud", "GitHub Actions"});
  CHECK(target({"-x"}, true).preset == "pc-android-max");
  CHECK(target({}, true).build_dir == "build-standard");
  CHECK(target({"-t"}).uses_gradle() == false);
  CHECK(target({}).unsigned_apk() ==
        "build-standard/android-build/build/outputs/apk/release/"
        "android-build-release-unsigned.apk");
  CHECK(target({"-D"}).unsigned_apk() ==
        "build-debug/android-build/build/outputs/apk/debug/"
        "android-build-debug.apk");
  CHECK(target({}).signed_apk() ==
        "build-standard/android-build/MediaPlayerApp-signed.apk");
}

TEST_CASE("the variant: the app, or the debuggable APK beside it") {
  Variant app{false};
  CHECK(app.package() == "com.example.qtmediaplayer");
  CHECK(app.activity() ==
        "com.example.qtmediaplayer/com.example.qtmediaplayer.PlayerActivity");
  CHECK(app.keystore("/h") == "/h/.android/release.keystore");
  CHECK(app.key_alias() == "release");
  CHECK(app.keystore_pass("/h") == "file:/h/.android/release.pass");

  Variant debug{true};
  CHECK(debug.package() == "com.example.qtmediaplayer.debug");
  CHECK(debug.activity() ==
        "com.example.qtmediaplayer.debug/"
        "com.example.qtmediaplayer.PlayerActivity");
  CHECK(debug.signed_name() == "MediaPlayerApp-debug-signed.apk");
  CHECK(debug.key_alias() == "androiddebugkey");
  CHECK(debug.keystore_pass("/h") == "pass:android");
}

TEST_CASE("the composed arguments give the same options back") {
  Options options = parsed({"-xlb", "-j", "2", "-o", "a", "-o", "b"});
  std::vector<std::string> args = compose_args(options);
  CHECK(args == std::vector<std::string>{"max-optimization", "log", "no-boost",
                                         "jobs", "2", "only", "a", "only",
                                         "b"});
  CHECK(parsed(args) == options);

  options = parsed({"--native-rerun", "--run-log", "x.log", "-t"});
  CHECK(compose_args(options) == std::vector<std::string>{"termux"});

  // For ./buildApk.py, which takes no words: the same, with the dashes.
  options = parsed({"max", "jobs", "2", "only", "-x"});
  args = compose_args(options, Spelling::kDashes);
  CHECK(args == std::vector<std::string>{"--max-optimization", "--jobs", "2",
                                         "--only=-x"});
  CHECK(parsed(args) == options);
}

TEST_CASE("what isn't ported yet is named, never ignored") {
  CHECK(unported(parsed({"-xlb"})).empty());
  auto found = unported(parsed({"-xC", "-w"}));
  REQUIRE(found.size() == 2);
  CHECK(found[0]->name == "browsers-on");
  CHECK(found[1]->name == "check");
  CHECK(unported_message(*found[1]).find("./buildApk.py") != std::string::npos);
  CHECK(unported(parsed({"-E"})).size() == 1);
}

TEST_CASE("a shell line, quoted only where needed") {
  std::vector<std::string> args = {"./build", "max", "only", "a b", "it's"};
  CHECK(shell_join(args) == "./build max only 'a b' 'it'\\''s'");
}

TEST_CASE("every option of the table is found by its names") {
  for (const OptionSpec& spec : option_table()) {
    CHECK(find_option(spec.name) == &spec);
    if (!spec.alias.empty()) CHECK(find_option(spec.alias) == &spec);
  }
  CHECK(find_option("nothing") == nullptr);
}
