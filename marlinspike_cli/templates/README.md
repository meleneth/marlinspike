# __APP_NAME__

A C++20/WebAssembly application built with [Marlinspike](https://github.com/meleneth/marlinspike). The UI lives in `src/components/Counter.spike`, which compiles into a C++ header, implementation, and scoped CSS. The C++ model is in `src/counter.hpp`.

## Run in Docker

```sh
docker compose up --build
```

Open **http://localhost:12333/**. The multi-stage Dockerfile uses Emscripten to build, then serves only compiled web artifacts with Debian-based Nginx. No compiler or source code in the final container.

## Native Catch2 tests

```sh
cmake -S . -B build/native -DBUILD_TESTING=ON
cmake --build build/native -j
ctest --test-dir build/native --output-on-failure
```

## Browser build without Docker

Activate the Emscripten SDK and run:

```sh
emcmake cmake -S . -B build/wasm -DBUILD_TESTING=OFF
cmake --build build/wasm -j
python3 -m http.server 12333 -d build/wasm/web
```

The source-to-source compiler is invoked automatically by `marlinspike_add_application` in `CMakeLists.txt`. It generates code in the build directory. HTML templates or a restricted Haml-shaped syntax are supported; named signals interpolate with `{{ value }}`, named click handlers with `@click="increment"`, and simple CSS rules with `<style scoped>`. General Ruby or full Haml execution is not implemented yet.

## Library versions

The project fetches Marlinspike from GitHub by default. Production builds should pin `-DMARLINSPIKE_GIT_TAG=<commit-sha>`. Use `-DMARLINSPIKE_SOURCE_DIR=/path/to/marlinspike` for local library development.

## Reactive bindings

The generated `Counter.spike` demonstrates dynamic text interpolation, `m-show="show_hint"` for visibility, and `:disabled="reset_disabled"` for reactive boolean properties, all backed by C++ `Signal<T>`. `m-show` hides rather than unmounts the element. Event handlers currently invoke named model methods without an event parameter.
