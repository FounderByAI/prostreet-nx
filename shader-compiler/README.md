# Shader compiler for the installer

The installer translates the game's Xbox 360 shaders in the player's browser. This folder has the source of `dist/shader-compiler.wasm` and `dist/shader-compiler.js`, which do that. They contain no game data.

- `translator/` turns an Xbox 360 shader into HLSL. It is [XenosRecomp](https://github.com/hedge-dev/XenosRecomp) (MIT) with the changes made for NFSMW-NX and ProStreet NX (GPL-3.0). See `LICENSE.md` and `LICENSE.fork`.
- [DirectXShaderCompiler](https://github.com/microsoft/DirectXShaderCompiler) v1.8.2505.1 turns the HLSL into SPIR-V. Its source is not copied here.
- `compiler.cpp` joins the two and is the interface used by `dist/shader-worker.js`.

`dist/shaders.js` finds the shaders in `NFS/00GLOBAL.BIN`, runs the compiler in several workers and writes `nfsps_shaders.nfsp`.

## Building

You need Emscripten 7.0.5, CMake, Ninja, Python 3 and a C++ compiler. Run `sc/scripts/fetch_dependencies.py` first for fmt and xxHash.

1. Get DirectXShaderCompiler v1.8.2505.1 with its submodules.
2. Build `llvm-tblgen` and `clang-tblgen` from it for your computer.
3. Run `DXC_SOURCE=<source> DXC_TOOLS=<folder with both programs> ./build.sh`.
