#!/usr/bin/env bash
# The interface's page (web/README.md) into build/web/site: the C++ by emcc,
# with Qt for WebAssembly, and the TypeScript. For a computer or the cloud
# (.github/workflows/web.yml), never the phone.
#   QT_WASM   Qt for WebAssembly (…/wasm_singlethread)
#   QT_HOST   the same version for this computer (…/gcc_64)
#   OWL_STL   owl-stl's source at the app's commit (default: fetched)
#   emcc on the PATH, of the version Qt asks for
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(dirname "$here")
out=$root/build/web
: "${QT_WASM:?Qt for WebAssembly}" "${QT_HOST:?Qt for this computer}"

commit=$(sed -n 's/^set(OWL_STL_COMMIT \([0-9a-f]*\))$/\1/p' "$root/cmake/owl.cmake")
stl=${OWL_STL:-$out/owl-stl-$commit}
if [ ! -e "$stl/include/owl" ]; then
  mkdir -p "$stl"
  curl -fsSL "https://github.com/JoaoRoch4/owl-stl/archive/$commit.tar.gz" |
    tar xz --strip-components=1 -C "$stl"
fi

"$QT_WASM/bin/qt-cmake" -S "$here" -B "$out/wasm" -G Ninja \
  -DCMAKE_BUILD_TYPE="${BUILD_TYPE:-MinSizeRel}" -DQT_HOST_PATH="$QT_HOST" \
  -DOWL_STL_DIR="$stl" ${LAUNCHER:+-DCMAKE_CXX_COMPILER_LAUNCHER=$LAUNCHER}
cmake --build "$out/wasm" --target owlview

cd "$here/ts"
[ -d node_modules ] || npm ci
npm run build
npm run site
