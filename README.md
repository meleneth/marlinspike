# Marlinspike

**A C++20 library for expressive browser-hosted WebAssembly programs.** Components are authored as `.spike` single-file components and compiled to C++ plus scoped CSS. No virtual DOM, JS application framework, or runtime Ruby required.

## Create an application

```sh
python3 -m pip install 'git+https://github.com/meleneth/marlinspike.git'
marlinspike new hello-browser
cd hello-browser
docker compose up --build
```

Open **http://localhost:12333/**. Docker builds the Wasm application with Emscripten in the build stage; the serving image contains Nginx, HTML, CSS, JS, and Wasm, but no C++ source or compiler.

## A single-file component

Generated projects now start with `src/components/Counter.spike`:

```html
<template lang="haml">
%section.counter
  %h2 Marlinspike counter
  %p.count Count: {{ value }}
  %button(@click="increment") Increment
  %button(@click="reset") Reset
</template>

<script lang="cpp" model="app::Counter">
#include "counter.hpp"
</script>

<style scoped>
.count { font-size: 2rem; }
</style>
```

The `<script>` section contains normal C++ **header-level code or includes**. Its `model` attribute names a default-constructible model type; the model in this example is in `src/counter.hpp`. Changes to `Signal<T>` fields update bound text, and named click handlers call model methods.

This is a **first vertical slice**, not full Vue/Haml compatibility: HTML templates or a limited Haml-shaped syntax are supported; expressions inside `{{ }}` must be simple names of `Signal<T>` members, and events currently support `@click="methodName"`. The Haml mode does **not** execute arbitrary Ruby or understand general Haml constructs yet. Plain scoped CSS rules work; nested at-rules are not yet supported. Unsupported constructs fail generation rather than being silently ignored.

## CMake integration

```cmake
marlinspike_add_application(my_app
  src/main.cpp
  COMPONENTS src/components/Counter.spike)
```

The helper compiles each `.spike` to `Counter.gen.hpp`, `Counter.gen.cpp`, and `Counter.css` inside the build tree, compiles generated C++ into the WebAssembly target, and bundles styles to `web/components.css`. The entry page links to this stylesheet. Incremental builds track source and compiler changes. Component filenames must be unique per application target.

The installed CMake package exports `marlinspike::core`, `marlinspike::dom` (Emscripten only), and the component helper. A generated project consumes the library using CMake FetchContent or `-DMARLINSPIKE_SOURCE_DIR=/path/to/checkout`. For stable builds, pin `MARLINSPIKE_GIT_TAG` to a commit or release.

## Native tests

```sh
cmake -S . -B build/native -DBUILD_TESTING=ON
cmake --build build/native -j
ctest --test-dir build/native --output-on-failure
python3 -m unittest discover -s tests -p 'test_*.py' -v
```

Generated projects include Catch2 tests for the C++ model, independent of the browser. GitLab CI also builds a fresh scaffold natively and with Emscripten. Set up GitLab mirroring/import for the GitHub-hosted repository to run those pipelines.

## Reactive SFC bindings

The first SFC compiler supports `{{ signal }}` text interpolation, reactive `:title="signal"` / `:value="signal"` attributes, boolean DOM properties such as `:disabled="signal"`, and `m-show="signal"` for visibility (without destroying the DOM element). Events support named C++ methods for `@click`, `@input`, `@change`, and `@submit` (no event argument or automatic preventDefault yet). HTML text and nested elements retain their source order. Generated component destructors unsubscribe before removing their mounted DOM root. These are deliberately limited bindings to C++ Signal<T> fields rather than arbitrary C++ expressions.

`m-show` controls the DOM `hidden` property; unlike conditional mounting it preserves element identity, subscriptions, and state. CSS rules that explicitly override the browser's hidden display behavior may still make a hidden element visible. Keyed list reconciliation is available through m-component with m-for and key.

## Component composition: render slots

Templates can declare empty non-root `<slot/>` or `<slot name="title"/>` nodes (Haml: `%slot` or `%slot(name="title")`). Each name may appear once. Before mounting, call `view.set_slot("title", renderer)` with a callable taking `const marlinspike::dom::Element&`. It can mount a child view or append DOM nodes at that position. Capture a shared child view by value to tie its lifetime to the parent; the callback is retained until parent destruction. Unprovided slots render nothing. Slots do not yet support fallback markup, reactive replacement, or declarative child tags.

## Conditional mounting and owned children

```haml
%section
  %button(@click="toggle") Toggle
  %article(m-if="visible")
    %m-component(is="Child")
  %footer Always present
```

The child must be listed among the CMake COMPONENTS and have a default-constructible model.
The compiler generates an owned child view; no wrapper DOM element is inserted.
A non-root `m-if="visible"` watches a boolean signal and destroys the entire
branch when false. A comment anchor preserves sibling order. Remounting creates
fresh child models. Nested conditional elements are supported. Root conditionals,
conditional render slots, child properties, and recursive component graphs are
not supported; avoid cycles in component references.
Views expose `mounted()` and `unmount()`. Explicit unmount preserves the view's
own model but clears its slots, children, subscriptions and DOM handles.
Externally owned render-slot children still require external lifecycle management.
The generated starter demonstrates both m-show and m-if using Toggle hint.

## Keyed iteration

```haml
%ul
  %m-component(is="Row" m-for="rows" key="id")
```

The parent exposes a Signal<std::vector<RowData>> named rows, and each row
has a stable, unique, orderable id. The child model implements
`void update(const RowData&)` to refresh reactive properties without resetting
local state. All component files must be registered in CMake.
The keyed collection preserves component and DOM identity, destroys deleted
children, rejects duplicate keys before mutation, and minimizes moves using
a longest increasing subsequence of the previous order. New views mount in
detached containers before insertion. Child update must be idempotent and must
not recursively reconcile the same list. New children receive update before
mount and once again during reconciliation. This first version supports
component iteration, not arbitrary inline loop variables or nested loop expressions.
The generated starter includes a keyed demo with independent click counts.

## Deferred DOM updates

Generated reactive bindings enqueue invalidations in a mount-scoped `UpdateQueue` instead of writing synchronously for every signal notification. Multiple changes to the same binding coalesce into one browser microtask; updates read the latest signal values. Initial rendering remains synchronous. Destruction unsubscribes and cancels pending writes before releasing DOM handles. Native Catch2 queue tests cover coalescing, scheduling, reentrant writes, and cancellation. This scheduler is main-thread only.

## Browser DOM benchmark

The Emscripten build generates a separate browser benchmark at `build/wasm/browser-bench/index.html` when `MARLINSPIKE_BROWSER_BENCHMARKS=ON` (default for top-level browser builds). Serve the build directory:

```sh
emcmake cmake -S . -B build/wasm -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/wasm -j
python3 -m http.server 12333 -d build/wasm/browser-bench
```

Visit **http://localhost:12333/** and click **Run benchmarks**. It compares direct Wasm-to-DOM text writes against a mount-independent `UpdateQueue` using the same C++ `Signal<int>` workload at 100, 1,000 and 10,000 updates. The browser reports total elapsed time across one microtask checkpoint, actual DOM text writes, queued flushes, flush scheduling, and eliminated invalidations. Expected behavior is **N direct writes vs one batched write per burst**; no speedup is assumed. This is a coarse smoke/performance comparison, not a stable microbenchmark or an end-to-end frame rate measurement.

The GitLab `browser-bench` job launches Chromium via Playwright against the compiled Wasm artifact and checks counts and final DOM values. Results appear in job logs; browser binaries and Wasm are only present in the build/test stage, not in the generated application's Nginx serving image. GitLab mirroring/import remains necessary for pipelines to execute.

## Application stores and reactive effects

Generated root views own a shared `AppContext` by default. Pass the same
`std::shared_ptr<AppContext>` to multiple root or manually slotted views to
share stores; generated conditional, ordinary and keyed children inherit it.
Models may accept `AppContext&` in their constructor instead of being
default-constructible. The context outlives generated models and their children.

```cpp
struct CartStore {
    marlinspike::Signal<int> count{0};
    marlinspike::Signal<int> price{5};
    marlinspike::Computed<int> total{
        [this] { return count.get() * price.get(); }, count, price};
};

struct CartModel {
    CartStore& cart;
    marlinspike::Signal<int>& count;
    explicit CartModel(marlinspike::AppContext& context)
        : cart(context.use_store<CartStore>()), count(cart.count) {}
    void increment() { count.set(count.get() + 1); }
};
```

Bind `{{ count }}` and `@click="increment"` in the existing SFC syntax.
Store construction is lazy and typed, supports constructor injection, rejects
construction cycles, and preserves store identity across component remounts.
Use `context.patch<CartStore>([](auto& store) { /* writes */ });` to batch
notifications, not to roll back writes.

Include `marlinspike/watch.hpp` for `watch(source, callback)` (non-immediate
by default), `watch_effect(callback, source1, source2)` (immediate, then
coalesced after computed values settle), and `EffectScope::own(subscription)`.
Destroy or clear the scope to cancel subscriptions. Dependencies remain
explicit, including for computed values; automatic read tracking is not
implemented. Store actions are ordinary C++ methods, with optional named dispatch and observation.

### Typed store plugins

Register plugins on the application before the first use of a store type:

```cpp
context.use_store_plugin<CartStore>([](CartStore& cart, marlinspike::EffectScope& scope) {
    scope.own(marlinspike::watch(cart.count, [](int count) {
        // Persist or instrument the new count using an application adapter.
    }));
});
```

Plugins run in registration order during lazy store construction, once per
successful instance. Their subscriptions disconnect before the store is
destroyed. Registration after construction has started is rejected; failed
initialization can be retried, but external side effects are not rolled back.
Plugins are application-local and explicitly typed; no reflection or global
registry is required. Storage adapters remain application code.

### Named store actions

```cpp
auto trace = context.on_action([](const marlinspike::ActionEvent& event) {
    // Observe event.store_type, event.name, event.phase and event.error.
});
context.action<CartStore>("add", [](CartStore& cart, int amount) {
    cart.count.set(cart.count.get() + amount);
}, 3);
```

Dispatch accepts callables and member function pointers, forwards arguments,
and preserves void, value (including move-only), and reference results.
Observers receive synchronous before/after/failed events, including nested
actions. The original action exception is rethrown. Instrumentation is
best effort: observer exceptions are ignored and observers cannot veto
actions. Hold the returned subscription or own it in an effect scope.
Event names are borrowed for the synchronous call; copy them for storage.
Store initialization occurs before the first event. Direct method calls
are not intercepted. Actions do not implicitly batch writes; use patch
or batch explicitly. This is observation, not around-action middleware.

## Component contracts

Non-keyed owned components support reactive props and typed emitted events:

```haml
%m-component(is="Field" :disabled="busy" m-model="name" @submit="save")
```

The child model exposes `Signal<T>` fields for props and
`marlinspike::Emit<Args...>` fields for events. The parent handler receives
the emitted arguments. Custom `m-model` binds the child's `value` signal
to the parent's signal and listens to the child's `Emit<T> update`.
The child emits user changes explicitly; parent prop changes do not emit.
Connections are owned by the parent mount scope and removed before children.
Props are initialized before mounting. Keyed child contracts are not yet supported.

Native `m-model` supports text-like inputs and textarea with string signals,
single select with string signals, and checkbox with bool signals. Updates
are deferred for state-to-DOM writes and immediate for DOM-to-state events.
Existing same-element event handlers observe the updated model.
The compiler rejects unsupported input types and conflicting value bindings.
Numeric conversion, IME composition handling and multiple select remain future work.

## Composition and hierarchical injection

Models can accept `ComponentContext&` instead of `AppContext&`. Every
generated view has its own provider scope, inherited by normal, conditional
and keyed children. Application stores remain shared independently of providers.

```cpp
struct Theme { marlinspike::Signal<std::string> accent{"blue"}; };
struct Panel {
    explicit Panel(marlinspike::ComponentContext& ctx) { ctx.provide<Theme>(); }
};
struct Button {
    Theme& theme;
    explicit Button(marlinspike::ComponentContext& ctx) : theme(ctx.inject<Theme>()) {}
};
```

Nearest providers shadow ancestors. `find<T>()` returns null for missing
providers, `inject<T>()` throws, and duplicate local providers are rejected.
Use distinct wrapper types for distinct values of the same underlying type.
Providers survive explicit unmount with their owning model. Manually created
views can receive the parent's provider scope as the second constructor argument.

Use ordinary C++ composables (functions or RAII types).
`ComponentContext::use(factory, args...)` passes the context to a factory.
`CompositionScope::use<T>(args...)` owns a behavior object;
`own(subscription)` owns effects and disconnects them before behavior destruction.
Model-owned composition is not reset on unmount; use a new model or clear
the scope explicitly if that is the desired lifetime.

## Typed scoped slots and fallback content

A slot may contain fallback markup (including reactive bindings), rendered
only if no external renderer is supplied. Multiple fallback roots retain
their own mount scope, leaving sibling indices stable.

```haml
%article
  %slot(name="title")
    %h2 {{ title }}
  %slot
    %p No content supplied
```

The existing `set_slot` callback remains available. For typed content,
`set_scoped_slot(name, callback)` receives the target DOM element, the
child's concrete C++ model, and its mount scope. Own any subscriptions or
generated child views in that scope so they disconnect before DOM teardown.
The callback runs once during mounting; reactive content must subscribe
to the model signals explicitly. Slots remain root-scope-only (not inside
conditional branches), and declarative parent-authored slot templates are
not supported yet. Direct DOM nodes created manually by renderers are
removed with the containing component.

## Declarative slots and lifecycle hooks

Parent templates can supply default content directly, and named content
through an `m-slot` wrapper (no DOM wrapper is emitted):

```haml
%m-component(is="Card")
  %m-slot(name="title")
    %h2 {{ heading }}
  %p {{ description }}
```

Content binds to the author's model and provider chain, but the receiving
child owns the mount scope. Named slots must be unique; keyed iteration
still does not accept declarative content. Slots are static mount-time
renderers, not dynamically replaceable templates. Scoped slot properties
remain available through the C++ callback API.

Models may implement `on_mounted()` or `on_mounted(MountScope&)`, called
after initial rendering, and `on_unmounting() noexcept`, called once before
successful mount teardown. Mount failures clean up the scope; an incomplete
mount does not invoke the unmount hook. Register cleanup in the scope during
mount. Hooks must not recursively mount or unmount their view. Mounted means
the tree has been constructed, not necessarily connected to the document
(for example, keyed rows mount in detached containers).

## Browser interaction primitives

Use a model member of type `marlinspike::dom::TemplateRef` with
`ref="member"` on a native element. The reference is valid while that element
is mounted, including conditional branches, and clears during teardown.
Call `ref.get().focus()` or `blur()` when mounted. References are unique per
template; keyed children have their own models. Do not retain the returned
Element reference past unmount.

Native events accept `.prevent`, `.stop`, `.once`, and `.capture` modifiers.
Keyboard, focus and pointer events are also accepted; callbacks still take
no event payload. Native once listeners remain tracked until scope teardown.

```haml
%div
  %m-teleport(to="body")
    %section(m-if="visible" ref="dialog")
      %button(@click.prevent.stop="close") Close
```

Teleport mounts content into an existing static selector target while
keeping its original C++ model and mount ownership. Missing targets fail
mount. Multiple roots are removed on teardown. Scoped CSS selectors
depending on the original DOM ancestor do not follow teleported elements.
Dynamic targets, focus trapping, event payloads and transitions remain future work.
