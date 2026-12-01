#pragma once
#include "marlinspike/signal.hpp"

namespace app {
struct Counter {
    marlinspike::Signal<int> value{0};
    marlinspike::Signal<bool> show_hint{true};
    marlinspike::Signal<bool> reset_disabled{true};
    void increment() {
        value.set(value.get() + 1);
        reset_disabled.set(false);
    }
    void reset() {
        value.set(0);
        reset_disabled.set(true);
    }
    void toggle_hint() { show_hint.set(!show_hint.get()); }
};
} // namespace app
