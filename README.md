# Coinxel

A 3D voxel world for seeing how stock trading works: buy, sell, short, trade options and futures, reshape the price curve, and watch the coins move.

**[Try it out](https://cloudyday56.github.io/Coinxel/)**

<img width="2556" height="1318" alt="image" src="https://github.com/user-attachments/assets/77a537b2-e8a0-42c5-af8d-3118b4ab883c" />

Built with C++ and raylib, with a TypeScript interface.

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
