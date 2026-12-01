# Performance roadmap

Each slice must have correctness tests before timing comparisons.
1. Operation counters and signal invariants (initial implementation).
2. Native benchmark runner, computed signals and explicit batching; test diamond graphs and nested batches.
3. Owned child components and conditional mounts; verify cleanup and DOM identity.
4. Keyed iteration; verify reuse, moves and removal.
5. Input binding and event payloads; test focus and selection preservation.
6. Generated SFC keyed-table browser benchmark; use upstream js-framework-benchmark workloads.
7. Browser timing and memory baselines, then telemetry/form/kanban workloads.

Enable counters with `-DMARLINSPIKE_DIAGNOSTICS=ON`.
Use diagnostics::reset() and diagnostics::snapshot() to measure operation deltas.
Counters are per thread, cumulative until reset, not live-object gauges.
DOM counters describe bridge operations, not layout, paint or browser mutation counts.
Use optimized builds without diagnostics for timing; do not compare instrumented and uninstrumented timings.
Shared CI gates correctness and operation counts, not noisy wall-clock thresholds.

## Reactive scheduling (slice 2)

`Computed(fn, sources...)` declares dependencies explicitly. Sources must outlive
their computed values; evaluators must be pure. Computed graphs settle in
topological rank order before ordinary subscribers. `batch(fn)` defers
notifications until the outermost batch returns; it does not roll back writes.
Raw signals are immediately readable, while computed reads during a batch may
still reflect the previous settled value. Reentrant observer writes enqueue
additional work rather than recursively dispatching. Subscriptions scheduled
before disconnection do not execute. The scheduler is single-threaded.

Current limitation: multiple generated bindings on different signals are
separate subscriptions, not a shared effect. Net-zero batch changes may still
notify. Automatic dependency tracking is not implemented.

Native timing (diagnostics off):

```sh
cmake -S . -B build/perf -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DMARLINSPIKE_BUILD_BENCHMARKS=ON
cmake --build build/perf --parallel
./build/perf/marlinspike_reactive_bench --benchmark_repetitions=5 --benchmark_out=reactive.json --benchmark_out_format=json
```

## Slice 3: ownership and conditional mounting

Use broad workload timings (mount, update, unmount) and end-to-end memory trends,
not nanosecond-level scheduler tuning or fragile timing gates. Keep deterministic
lifecycle correctness tests. The generated starter exercises conditional mounting
and a stateful nested component. Native ownership tests exercise 1,000 owned
subscriptions and retry after failed construction. Browser runtime verification
and keyed reconciliation remain next steps.

## Slice 4: keyed collections

Native tests cover identity, insertion, deletion, duplicate keys, and a
1,000-row swap. The generated starter exercises actual list operations.
Coarse browser workloads are the next meaningful performance target;
no timing thresholds are introduced here.
