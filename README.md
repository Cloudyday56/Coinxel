# Coinxel

A 3D voxel world for seeing how stock trading works: buy, sell, short, trade options and futures, reshape the price curve, and watch the coins move.

**[Try it out](https://cloudyday56.github.io/Coinxel/)**

<img width="1552" height="1012" alt="image" src="https://github.com/user-attachments/assets/1370c475-2a6d-4ecb-a247-d6a3202beb5d" />

Built with C++ and raylib, compiled to WebAssembly, with a TypeScript interface.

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
