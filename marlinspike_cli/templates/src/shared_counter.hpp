#pragma once
#include "marlinspike/app_context.hpp"
#include "marlinspike/computed.hpp"

namespace app {
struct SharedCounterStore {
    marlinspike::Signal<int> count{0};
    marlinspike::Computed<int> doubled{[this] { return count.get() * 2; }, count};
    void increment() { count.set(count.get() + 1); }
    void reset() { count.set(0); }
};
struct SharedCounterModel {
    SharedCounterStore& store;
    marlinspike::Signal<int>& count;
    marlinspike::Computed<int>& doubled;
    explicit SharedCounterModel(marlinspike::AppContext& context)
        : store(context.use_store<SharedCounterStore>()),
          count(store.count), doubled(store.doubled) {}
    void increment() { store.increment(); }
    void reset() { store.reset(); }
};
}
