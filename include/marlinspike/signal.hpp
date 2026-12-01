#pragma once
#include <algorithm>
#include <cstddef>
#include <concepts>
#include "marlinspike/diagnostics.hpp"
#include <functional>
#include <memory>
#include <utility>
#include <vector>
#include "marlinspike/subscription.hpp"

namespace marlinspike {
// Small, synchronous observable value. No browser dependency.
// Reentrant set() is allowed; notifications are synchronous and depth-first.
// Equality-comparable values suppress redundant writes.
// Disconnection during notification prevents subsequent invocation.
template<class T>
class Signal {
    struct Slot {
        std::function<void(const T&)> callback;
        bool active = true;
    };
    struct State {
        T value;
        std::vector<std::shared_ptr<Slot>> slots;
        explicit State(T initial) : value(std::move(initial)) {}
    };
public:
    explicit Signal(T value) : state_(std::make_shared<State>(std::move(value))) {}
    Signal(const Signal&) = delete;
    Signal& operator=(const Signal&) = delete;
    const T& get() const noexcept { return state_->value; }

    void set(T value) {
        auto state = state_;
        diagnostics::record(&diagnostics::Counters::signal_sets);
        if constexpr (std::equality_comparable<T>) {
            if (state->value == value) return;
        }
        state->value = std::move(value);
        auto snapshot = state->slots;
        for (const auto& slot : snapshot) {
            if (slot->active) {
                diagnostics::record(&diagnostics::Counters::signal_notifications);
                slot->callback(state->value);
            }
        }
    }

    Subscription subscribe(std::function<void(const T&)> callback, bool immediate = true) {
        auto slot = std::make_shared<Slot>();
        slot->callback = std::move(callback);
        state_->slots.push_back(slot);
        diagnostics::record(&diagnostics::Counters::subscriptions_created);
        auto guard = Subscription([weak = std::weak_ptr<Slot>(slot),
                                   owner = std::weak_ptr<State>(state_)] {
            if (auto existing = weak.lock()) {
                existing->active = false;
                diagnostics::record(&diagnostics::Counters::subscriptions_removed);
                if (auto state = owner.lock()) std::erase(state->slots, existing);
            }
        });
        if (immediate && slot->active) {
            diagnostics::record(&diagnostics::Counters::signal_notifications);
            slot->callback(state_->value);
        }
        return guard;
    }
private:
    std::shared_ptr<State> state_;
};
} // namespace marlinspike
