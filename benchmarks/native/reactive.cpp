#include <benchmark/benchmark.h>
#include "marlinspike/computed.hpp"
#include <vector>
using namespace marlinspike;

static void Fanout(benchmark::State& state) {
    Signal<int> source{0};
    std::vector<Subscription> subscriptions;
    int sink = 0;
    for (int i = 0; i < state.range(0); ++i)
        subscriptions.push_back(source.subscribe([&](int n) { sink = n; }, false));
    int value = 0;
    for (auto _ : state) {
        source.set(value = (value + 1) % 1000000);
        benchmark::DoNotOptimize(sink);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(Fanout)->Arg(1)->Arg(100)->Arg(1000);

static void BatchedDiamond(benchmark::State& state) {
    Signal<int> source{0};
    Computed left([&] { return source.get() * 2; }, source);
    Computed right([&] { return source.get() + 1; }, source);
    Computed total([&] { return left.get() + right.get(); }, left, right);
    int value = 0;
    for (auto _ : state) {
        batch([&] {
            for (int i = 0; i < state.range(0); ++i) source.set(value = (value + 1) % 1000000);
        });
        auto result = total.get();
        benchmark::DoNotOptimize(result);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(BatchedDiamond)->Arg(1)->Arg(10)->Arg(100);
BENCHMARK_MAIN();
