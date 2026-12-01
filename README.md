# Marlinspike

**A C++20 library for expressive, browser-hosted WebAssembly programs.** No JavaScript application framework or virtual DOM required. Native C++ owns the behavior; the browser handles rendering, CSS, layout, accessibility, and events.

## New application in one command

Install the project generator (Python 3.10+, used only at scaffolding time):

```sh
python3 -m pip install 'git+https://github.com/meleneth/marlinspike.git'
marlinspike new hello-browser
cd hello-browser
```

You get a standalone CMake app with a working Wasm counter, HTML page, testable browser-independent C++ logic, and generated Catch2 tests.

```sh
cmake -S . -B build/native
cmake --build build/native -j
ctest --test-dir build/native --output-on-failure
```

To compile for the browser (activate the Emscripten SDK first):

```sh
emcmake cmake -S . -B build/wasm -DBUILD_TESTING=OFF
cmake --build build/wasm -j
python3 -m http.server 8000 -d build/wasm/web
```

Open http://localhost:8000/ to try the counter. No global generator installation is necessary when developing Marlinspike itself: `python3 -m marlinspike_cli new hello-browser` works from the library repository checkout.

The generated CMake project consumes Marlinspike via CMake FetchContent. It supports a local checkout override (`-DMARLINSPIKE_SOURCE_DIR=/path/to/marlinspike`) and revision pinning (`-DMARLINSPIKE_GIT_TAG=<tag-or-sha>`). `main` is the default until versioned releases are available; **pin a revision for production builds**.

## Library consumers

Use the exported CMake targets `marlinspike::core` on native or Wasm builds and `marlinspike::dom` on Emscripten/browser builds. The CMake package supports `install()` and downstream `find_package(marlinspike CONFIG REQUIRED)`, or direct `FetchContent`/`add_subdirectory` inclusion. The core itself is dependency-free at runtime.

```cpp
marlinspike::Signal<int> count{0};
auto render = count.subscribe([&](int n) { label.text(std::to_string(n)); });
auto clicks = button.on("click", [&] { count.set(count.get() + 1); });
```

The resulting `Subscription` objects provide RAII cleanup. DOM handles hold opaque JavaScript objects, not raw pointers. Removal from the DOM means detachment, not destruction. `watch_connection()` observes attachment changes using a `MutationObserver`. The browser bridge is currently single-threaded.

## Repository development

```sh
cmake -S . -B build/native -DBUILD_TESTING=ON
cmake --build build/native -j
ctest --test-dir build/native --output-on-failure
python3 -m unittest discover -s tests -p 'test_generator.py' -v
```

GitLab CI tests the library and **also generates and builds a fresh consumer app** on native and Emscripten. Since the source repository is on GitHub, the GitLab project must mirror/import it for GitLab pipelines to execute.
