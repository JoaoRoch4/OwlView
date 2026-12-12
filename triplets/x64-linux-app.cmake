# The linux presets' target triplet (2026-12-11, the user: a standard x64
# Linux build, "o linux vão ser x64 não arm", in a configuration of its own):
# vcpkg's x64-linux, plus the symbols by hand ("debug preserva, release
# estripa"). x64-linux itself stays the host triplet and the cloud's
# linux-ci target, so its ABI hashes and caches don't move.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Linux)

# The Debug libraries at -O1 with full debug info, which linux-debug's link
# takes in and keeps. vcpkg's own linux toolchain (no chainload here) appends
# these after CMake's -g, and the last -O wins. The Release ones as x64-linux
# builds them; a Release link of the app strips everything (CMakeLists.txt).
set(VCPKG_C_FLAGS_DEBUG "-O1 -g")
set(VCPKG_CXX_FLAGS_DEBUG "-O1 -g")
