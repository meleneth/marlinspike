#include <benchmark/benchmark.h>
#include "marlinspike/computed.hpp"
#include "marlinspike/app_context.hpp"
#include "marlinspike/watch.hpp"
#include "marlinspike/component.hpp"
#include "marlinspike/composition.hpp"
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
namespace {
struct SharedStore {
    Signal<int> count{0};
    Signal<int> price{1};
    Computed<int> total{[this] { return count.get() * price.get(); }, count, price};
};
}
static void SharedStorePatch(benchmark::State& state) {
    AppContext context;
    auto& store = context.use_store<SharedStore>();
    EffectScope scope;
    int sink = 0;
    for (int i = 0; i < state.range(0); ++i)
        scope.own(watch_effect([&] { sink = store.total.get(); }, store.count, store.total));
    int value = 0;
    for (auto _ : state) {
        value = (value + 1) % 10000;
        context.patch<SharedStore>([&](auto& s) {
            s.count.set(value);
            s.price.set(1 + value % 100);
        });
        benchmark::DoNotOptimize(sink);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(SharedStorePatch)->Arg(1)->Arg(100)->Arg(1000);
static void ComponentModelRoundTrip(benchmark::State& state) {
    Signal<int> parent{0};
    std::vector<std::unique_ptr<Signal<int>>> children;
    std::vector<Subscription> props;
    Emit<int> update;
    auto connection = bind_model(parent, update);
    for (int i = 0; i < state.range(0); ++i) {
        children.push_back(std::make_unique<Signal<int>>(0));
        props.push_back(bind_prop(*children.back(), parent));
    }
    int value = 0;
    for (auto _ : state) {
        update.emit(value = (value + 1) % 1000000);
        auto value = children.back()->get();
        benchmark::DoNotOptimize(value);
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(ComponentModelRoundTrip)->Arg(1)->Arg(100)->Arg(1000);
static void ProviderSubtree(benchmark::State& state) {
    auto app = std::make_shared<AppContext>();
    ComponentContext root(app);
    root.provide<int>(42);
    for (auto _ : state) {
        std::vector<std::unique_ptr<ComponentContext>> children;
        for (int i = 0; i < state.range(0); ++i) {
            auto child = std::make_unique<ComponentContext>(app, root.providers());
            benchmark::DoNotOptimize(child->inject<int>());
            children.push_back(std::move(child));
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
}
BENCHMARK(ProviderSubtree)->Arg(1)->Arg(100)->Arg(1000);
BENCHMARK_MAIN();
