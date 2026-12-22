#!/data/data/com.termux/files/usr/bin/sh
# Makes an official Android NDK (built for linux-x86_64) usable in native
# Termux on aarch64, with the newest LLVM of ~/llvm-<major> (the builds of
# github.com/JoaoRoch4/termux-llvm, unpacked by its extract.sh), or with
# Termux's own clang when there is none (LLVM=$PREFIX picks it by hand):
# - clang becomes a wrapper around that clang, with the NDK's resource dir
#   (Google's compiler-rt and libunwind, for every ABI) and without the rpath
#   into the sysroot that Termux's clang adds when linking;
# - its other x86_64 tools (ld.lld, llvm-ar…) become links to that LLVM's,
#   or to Termux's own when that LLVM has none;
# - its CMake toolchain accepts Termux's cmake, which reports the host as Android;
# - its sysroot gets a libc++_shared.a, because Termux's clang always names
#   libc++ "c++_shared", even for -static-libstdc++ (AGP's default c++_static);
# - its clang resource dir's headers become that clang's own (a link):
#   builtin headers such as arm_neon.h are generated for one compiler build,
#   and the NDK's declared NEON intrinsics that another clang rejects with
#   "incompatible constant for this __builtin_neon function" (2026-10-18).
#   The NDK's stay in include.ndk; its libraries (compiler-rt, libunwind) are kept.
# - its libc++.modules.json is set aside (as .ndk): no `import std` (below).
# Run it again after installing another NDK and after the LLVM changes (a new
# ~/llvm-<major>); what already points at this LLVM is skipped. The OwlView's
# maestro starts a build folder over by itself when the clang changes
# (a PCH of the old clang is refused by the new one).
#
# The copy in tools/termux/ of the OwlView (2026-12-12, after the user's Termux
# was formatted: the one that pointed at ~/llvm-23 lived only in Termux);
# tools/termux/setup-termux.py runs it.
#
#   termux-patch-ndk.sh [ndk-dir...]   (default: every NDK in ~/android-sdk/ndk)
set -e
[ $# -gt 0 ] || set -- "$HOME"/android-sdk/ndk/*
PREFIX=${PREFIX:-/data/data/com.termux/files/usr}

if [ -z "$LLVM" ]; then
  LLVM=$PREFIX
  for dir in $(ls -d "$HOME"/llvm-[0-9]* 2>/dev/null | sort -t- -k2 -n); do
    [ -x "$dir/bin/clang" ] && LLVM=$dir
  done
fi
[ -x "$LLVM/bin/clang" ] || { echo "no clang in $LLVM/bin" >&2; exit 2; }
echo "LLVM: $LLVM ($("$LLVM/bin/clang" --version | head -n 1))"

write_clang_wrapper() {
  cat > "$1" <<EOF
#!/data/data/com.termux/files/usr/bin/sh
# Written by termux-patch-ndk.sh: the clang of $LLVM with this NDK's resource dir.
# llvm: $LLVM
P=$LLVM/bin
EOF
  cat >> "$1" <<'EOF'
case $1 in -cc1*) exec $P/clang "$@" ;; esac
case ${0##*/} in *++) c=clang++ ;; *) c=clang ;; esac
res=$(cd "$(dirname "$0")"/../lib/clang/* && pwd)
link=-fno-termux-rpath
for a; do case $a in -c|-S|-E|-M|-MM) link= ;; esac; done
exec $P/$c -resource-dir "$res" $link "$@"
EOF
  chmod 755 "$1"
}

for ndk; do
  echo "== $ndk"
  # shader-tools: glslc (Termux package shaderc) and spirv-* (spirv-tools), for AGP's shaders feature.
  for bin in "$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin" "$ndk/prebuilt/linux-x86_64/bin" \
             "$ndk/shader-tools/linux-x86_64"; do
    for f in "$bin"/*; do
      [ -e "$f" ] || [ -L "$f" ] || continue
      name=${f##*/}
      case $name in
        clang-[0-9]*)
          grep -qx "# llvm: $LLVM" "$f" 2>/dev/null || { rm -f "$f" && write_clang_wrapper "$f"; }
          continue ;;
        clang|clang++)
          # The NDK's own aliases of its clang-<major>, which they must keep
          # reaching: that wrapper gives clang the NDK's resource dir. Followed
          # as links below, they went straight to the LLVM's clang, which with
          # the NDK's -no-canonical-prefixes looked for the Android runtimes in
          # a lib/clang/<LLVM major> the NDK lacks, and no APK linked since the
          # Termux of 2026-12-13 (the user, 2026-12-20: "corrige o script").
          wrapper=$(cd "$bin" && ls -d clang-[0-9]* 2>/dev/null | head -n 1)
          if [ -n "$wrapper" ]; then
            [ "$(readlink "$f")" = "$wrapper" ] || { rm -f "$f" && ln -s "$wrapper" "$f"; }
            continue
          fi ;;
      esac
      target=$LLVM/bin/$name
      [ -x "$target" ] || target=$PREFIX/bin/$name
      if [ -L "$f" ]; then
        # Already a link: follow the LLVM when it changed.
        [ "$(readlink "$f")" = "$target" ] || { [ -x "$target" ] && rm -f "$f" && ln -s "$target" "$f"; }
        continue
      fi
      [ -f "$f" ] || continue
      [ "$(head -c 4 "$f" | tail -c 3)" = ELF ] || continue
      if [ -x "$target" ]; then
        rm -f "$f" && ln -s "$target" "$f"
      else
        echo "   no Termux build of $name; left as is (x86_64, won't run)"
      fi
    done
  done
  for tc in "$ndk/build/cmake/android.toolchain.cmake" "$ndk/build/cmake/android-legacy.toolchain.cmake"; do
    [ -f "$tc" ] || continue
    grep -q 'STREQUAL Android)' "$tc" ||
      sed -i 's/^if(CMAKE_HOST_SYSTEM_NAME STREQUAL Linux)$/if(CMAKE_HOST_SYSTEM_NAME STREQUAL Linux OR CMAKE_HOST_SYSTEM_NAME STREQUAL Android)/' "$tc"
  done
  headers=$("$LLVM/bin/clang" -print-resource-dir)/include
  for res in "$ndk"/toolchains/llvm/prebuilt/linux-x86_64/lib/clang/*; do
    [ "$(readlink "$res/include")" = "$headers" ] && continue
    [ -d "$res/include" ] && [ ! -L "$res/include" ] && mv "$res/include" "$res/include.ndk"
    rm -f "$res/include"
    ln -s "$headers" "$res/include"
    echo "   $res/include -> $headers"
  done
  # No `import std` with the NDK (the user, 2026-12-12: "tira o import std e
  # usa include normal"), as in the cloud (.github/ndk-llvm.sh). CMake 4.5 asks
  # clang for libc++.modules.json (clang finds lib/'s, beside its resource dir)
  # and, when it gets one, sets up the std module even in C++ try_compile
  # checks. The NDK's lib/libc++.modules.json is a link into
  # x86_64-unknown-linux-gnu/, whose relative paths CMake reads from lib/:
  # "Cannot find source file .../prebuilt/share/libc++/v1/std.compat.cppm"
  # stopped reflectcpp's configure (its find_package(bson) runs FindThreads)
  # on 2026-12-12 and again on 2026-12-21, after this copy of the script had
  # come back without the step (the user, 2026-12-22: "conserta o vcpkg").
  modules=$ndk/toolchains/llvm/prebuilt/linux-x86_64/lib/libc++.modules.json
  if [ -e "$modules" ] || [ -L "$modules" ]; then
    mv -f "$modules" "$modules.ndk"
    echo "   set aside: $modules (no import std)"
  fi
  for d in "$ndk"/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/*-linux-android*; do
    # An if, not `[ … ] && echo`: a false test as the script's last command
    # was its exit code, and a second run "failed" with nothing to do.
    if [ -e "$d/libc++_static.a" ] && [ ! -e "$d/libc++_shared.a" ]; then
      echo 'INPUT(-lc++_static -lc++abi)' > "$d/libc++_shared.a"
    fi
  done
done
