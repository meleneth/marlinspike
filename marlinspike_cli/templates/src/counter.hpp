#pragma once
#include "marlinspike/signal.hpp"

namespace app {
struct Counter {
    marlinspike::Signal<int> value{0};
    void increment() { value.set(value.get() + 1); }
    void reset() { value.set(0); }
};
} // namespace app
