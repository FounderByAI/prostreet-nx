#!/usr/bin/env bash
# Builds dist/shader-compiler.{js,wasm}: the Xbox 360 shader translator plus DXC, as WebAssembly.
#
#   DXC_SOURCE    DirectXShaderCompiler v1.8.2505.1 with its submodules
#   DXC_TOOLS     folder with llvm-tblgen and clang-tblgen built for this computer from the same source
#   BUILD         build folder (default: ./build)
#   DXC_BUILD     DXC build folder (default: $BUILD/dxc)
#   THIRD_PARTY   folder with fmt and xxHash (default: the one in sc)
#   JOBS          parallel jobs (default: all cores)
#   CMAKE_ARGS    extra CMake arguments for DXC (optional)
#
# emcmake, em++, cmake and ninja must be in PATH.
set -euo pipefail
here=$(cd "$(dirname "$0")" && (pwd -W 2>/dev/null || pwd))
: "${DXC_SOURCE:?}" "${DXC_TOOLS:?}"
BUILD=${BUILD:-$here/build}
DXC_BUILD=${DXC_BUILD:-$BUILD/dxc}
third_party=${THIRD_PARTY:-$here/../sc/third_party/rexglue-sdk/thirdparty}
exe=; [[ ${OS:-} == Windows_NT ]] && exe=.exe
flags="-fwasm-exceptions -sSUPPORT_LONGJMP=wasm -ffunction-sections -fdata-sections -w -Wno-invalid-specialization"

unicode="$DXC_SOURCE/lib/DxcSupport/Unicode.cpp"  # needs <new> with recent versions of libc++
sed -i "s/add_clang_library(dxcompiler SHARED/add_clang_library(dxcompiler STATIC/" \
  "$DXC_SOURCE/tools/clang/tools/dxcompiler/CMakeLists.txt"
grep -q "#include <new>" "$unicode" || sed -i "s/^#include <clocale>/&\n#include <new>/" "$unicode"

if [[ ! -f $DXC_BUILD/build.ninja ]]; then
  mkdir -p "$DXC_BUILD/NATIVE"  # DXC would configure itself a second time without this folder
  emcmake cmake -G Ninja -S "$DXC_SOURCE" -B "$DXC_BUILD" -C "$DXC_SOURCE/cmake/caches/PredefinedParams.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags" \
    -DCMAKE_C_FLAGS_RELEASE="-O2 -DNDEBUG" -DCMAKE_CXX_FLAGS_RELEASE="-O2 -DNDEBUG" \
    -DLLVM_TABLEGEN="$DXC_TOOLS/llvm-tblgen$exe" -DCLANG_TABLEGEN="$DXC_TOOLS/clang-tblgen$exe" \
    -DLLVM_USE_HOST_TOOLS=OFF -DCMAKE_CROSSCOMPILING=ON -DLLVM_ENABLE_THREADS=OFF -DLLVM_ENABLE_ZLIB=OFF \
    -DLLVM_ENABLE_PIC=OFF -DHLSL_AUTOCRLF=OFF -DHLSL_INCLUDE_TESTS=OFF -DSPIRV_BUILD_TESTS=OFF \
    -DLLVM_INCLUDE_TESTS=OFF -DCLANG_INCLUDE_TESTS=OFF -DSPIRV_SKIP_EXECUTABLES=ON -DSPIRV_WERROR=OFF ${CMAKE_ARGS:-}
fi
ninja -C "$DXC_BUILD" -j "${JOBS:-$(nproc)}" dxcompiler

common=(-O2 -DNDEBUG -fwasm-exceptions -std=c++23 -DNFSPS_RECOMP -DNFSPS_FRAME -DXXH_INLINE_ALL
  -I"$here/translator" -I"$third_party/fmt/include" -I"$third_party/xxHash" -I"$DXC_SOURCE/include"
  -include "$here/translator/pch_min.h")
mkdir -p "$BUILD/objects"
em++ "${common[@]}" -c "$here/compiler.cpp" -o "$BUILD/objects/compiler.o" &
em++ "${common[@]}" -c "$here/translator/shader_recompiler.cpp" -o "$BUILD/objects/translator.o" &
em++ "${common[@]}" -c "$third_party/fmt/src/format.cc" -o "$BUILD/objects/fmt.o" &
wait %1 && wait %2 && wait %3

mapfile -t libraries < <(find "$DXC_BUILD" -name '*.a')
em++ -O2 -fwasm-exceptions -sSUPPORT_LONGJMP=wasm -Wl,--gc-sections "$BUILD"/objects/*.o \
  -Wl,--start-group "${libraries[@]}" -Wl,--end-group \
  -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=worker,node -sALLOW_MEMORY_GROWTH -sMAXIMUM_MEMORY=2GB -sSTACK_SIZE=8MB \
  -sEXPORTED_FUNCTIONS=_CompileShader,_OutputData,_ErrorText,_HashBytes,_malloc,_free \
  -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAPU8 -o "$BUILD/shader-compiler.js"
cp "$BUILD/shader-compiler.js" "$BUILD/shader-compiler.wasm" "$here/../dist/"
ls -l "$here/../dist/shader-compiler."*
