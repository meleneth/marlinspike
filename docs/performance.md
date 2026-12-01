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
