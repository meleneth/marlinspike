# Browser shootout

From the repository root, with an activated Emscripten SDK and Node 22:

```sh
emcmake cmake -S . -B build-shootout -DCMAKE_BUILD_TYPE=Release -DMARLINSPIKE_BROWSER_BENCHMARKS=OFF
cmake --build build-shootout --target marlinspike_shootout -j
cd benchmarks/shootout
npm install
npx playwright install chromium
npm run build
cp ../../build-shootout/shootout/shootout.{js,wasm} dist/
npm run shootout
```

Use HEADED=1 npm run shootout to measure a visible Chromium window. The
preview server uses port 12333. Results are printed and saved to results.json.

All modes maintain 10,000 rows with computed integer scores and run identical
deterministic 1,000-row update bursts, visibility filtering, reverse ordering
and selection. Every sample is checked against an independent DOM oracle.
Three fresh contexts per mode, rotated mode order, two warmup iterations,
30 measured samples per operation. Vue uses production Vite output,
Pinia state and keyed row components. Both C++ modes use the same Signal,
Computed and reactive batch. Binary mode batches **only score text writes**,
using fixed-width (id,value) pairs in WASM memory; structural operations use
the existing DOM API in both modes. This is deliberately an experimental
bridge, not a public production API. The reversal implementation is a
straightforward existing-bridge loop rather than an optimized keyed diff.

Commit time includes reactive settling and DOM writes. Two animation frames
provide a rendering-opportunity proxy, not a precise paint timestamp or INP.
The page is visible (scrollable), not display:none. Verification is outside
the timed interval. Crossings count DOM write calls, not every WASM call;
valueBytes counts only burst payload bytes (UTF-8 plus terminator vs binary),
not total traffic. Resource bytes and startup samples are recorded separately.
Memory and exact browser paint instrumentation are not measured in this slice.
No benchmark winner is asserted without actual measurements.
