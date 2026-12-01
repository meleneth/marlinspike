# Marlinspike

C++20 tools for doing more with less code in browser-hosted WebAssembly programs. The browser is the renderer; C++ owns application behavior.

## First vertical slice

- **Signal<T>**: synchronous observable state with immediately delivered values and move-only RAII subscriptions.
- **dom::Element**: typed, move-only browser DOM handles with creation, selection, text/attribute updates, append/remove, event subscriptions, and connectivity observation.
- **Lifecycle semantics**: removal from the DOM is *detachment*, not object destruction. `watch_connection` observes both detachment and reattachment via `MutationObserver`. Callback subscriptions unsubscribe in their destructor.
- **Counter**: a browser demo where the DOM button increments a C++ signal and the signal updates DOM text. No UI framework or virtual DOM.
- **Native Catch2 tests** for signal lifetime and cancellation.

## Native tests

Requires CMake 3.24+, C++20 compiler, network access to fetch Catch2 3.8.1 (or an existing Catch2 v3 installation).

```sh
cmake -S . -B build/native -DBUILD_TESTING=ON
cmake --build build/native -j
ctest --test-dir build/native --output-on-failure
```

## Browser demo

Requires an installed, activated Emscripten SDK.

```sh
emcmake cmake -S . -B build/wasm -DBUILD_TESTING=OFF
cmake --build build/wasm -j
python3 -m http.server -d build/wasm/web 8000
```

Open http://localhost:8000/ . Serve over HTTP rather than opening the HTML file directly because browsers restrict loading Wasm from file URLs.

## Design boundaries

The browser's DOM has JavaScript garbage-collection semantics. A DOM handle retained in Wasm keeps an element reachable even when it is detached. Element handles are not native C++ pointers. Detach notifications occur asynchronously at mutation-observer delivery; they do **not** prove destruction. Application-owned objects should use explicit ownership/RAII.

The initial interop layer is deliberately small. There is no claim of thread safety, automatic component ownership, DOM GC notification, virtual DOM, or production-grade lifecycle scheduling. The event callback registry is main-thread only. Subscriptions should not outlive their owning runtime.

GitLab CI builds native tests and a Wasm browser artifact. **GitLab must be configured to mirror/import the GitHub repository** for that pipeline to execute; a GitHub push alone will not automatically run GitLab CI.
