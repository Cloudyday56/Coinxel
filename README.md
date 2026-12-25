# Coinxel

### Web app
Needs [Emscripten](https://emscripten.org/), Ninja and Node.

Build the C++ into WebAssembly (rebuild after any C++ change), from PowerShell:
```
[Emscripten path]\emsdk\emsdk_env.ps1
emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-web
```
Then run the page:
```
cd web
npm install        # first time only
npm run dev        # development, reloads on TypeScript changes
npm run build      # static site in web/dist
```
