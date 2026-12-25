# Coinxel

A 3D voxel world for seeing how stock trading works: buy, sell, short and trade options, reshape the price curve, and watch the coins move.

**[Try it out](https://cloudyday56.github.io/Coinxel/)**

<!-- screenshot -->

Built with C++20 and raylib, compiled to WebAssembly, with a TypeScript interface.

## Run the web app

Needs [Emscripten](https://emscripten.org/), CMake, Ninja and Node.

Build the C++ into WebAssembly (again after any C++ change), from PowerShell:
```
[Emscripten path]\emsdk\emsdk_env.ps1
emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-web
```
Then run the page:
```
cd web
npm install        # first time only
npm run dev
```
