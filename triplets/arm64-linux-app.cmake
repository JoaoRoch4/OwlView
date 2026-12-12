# The proot presets' target triplet (2026-12-11, the user: "faz os dois",
# an arm64 Linux build for the phone's proot Fedora): vcpkg's arm64-linux
# (glibc), plus the symbols by hand, as x64-linux-app ("debug preserva,
# release estripa"). arm64-linux itself stays the host triplet.
set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Linux)

# The Debug libraries at -O1 with full debug info (vcpkg's own linux
# toolchain appends these after CMake's -g; the last -O wins). The Release
# ones as arm64-linux builds them; a Release link of the app strips
# everything (CMakeLists.txt).
set(VCPKG_C_FLAGS_DEBUG "-O1 -g")
set(VCPKG_CXX_FLAGS_DEBUG "-O1 -g")
