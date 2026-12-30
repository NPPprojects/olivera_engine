#!/bin/sh
# Builds the engine for the browser, into web/
#   tools/build_web.sh
# Needs tools/emsdk and tools/assimp, which it downloads the first time.
set -e
cd "$(dirname "$0")/.."
export EMSDK_PYTHON="${EMSDK_PYTHON:-$(command -v python3.14 || command -v python3.13 || command -v python3.12 || command -v python3)}"
if [ ! -d tools/emsdk ]; then git clone --depth 1 https://github.com/emscripten-core/emsdk.git tools/emsdk; fi
if [ ! -d tools/emsdk/upstream ]; then (cd tools/emsdk && ./emsdk install 7.0.5 && ./emsdk activate 7.0.5); fi
EMSDK_QUIET=1 . tools/emsdk/emsdk_env.sh
if [ ! -f tools/assimp-web/lib/libassimp.a ]; then
  [ -d tools/assimp ] || git clone --depth 1 -b v6.0.2 https://github.com/assimp/assimp.git tools/assimp
  emcmake cmake -S tools/assimp -B tools/assimp/build-web -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS="-fexceptions -include ostream" \
    -DBUILD_SHARED_LIBS=OFF -DASSIMP_BUILD_TESTS=OFF -DASSIMP_BUILD_ASSIMP_TOOLS=OFF -DASSIMP_NO_EXPORT=ON -DASSIMP_WARNINGS_AS_ERRORS=OFF \
    -DASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT=OFF -DASSIMP_BUILD_OBJ_IMPORTER=ON -DASSIMP_BUILD_ZLIB=ON -DCMAKE_INSTALL_PREFIX="$PWD/tools/assimp-web"
  cmake --build tools/assimp/build-web
  cmake --install tools/assimp/build-web
fi
emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-web
