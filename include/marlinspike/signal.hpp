#pragma once
#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <utility>
#include <vector>
#include "marlinspike/subscription.hpp"

namespace marlinspike {
// Small, synchronous observable value. No browser dependency.
// Reentrant set() is allowed; observers see each update in call order.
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
        state_->value = std::move(value);
        auto snapshot = state_->slots;
        for (const auto& slot : snapshot) {
            if (slot->active) slot->callback(state_->value);
        }
        auto& slots = state_->slots;
        std::erase_if(slots, [](const auto& slot) { return !slot->active; });
    }

    Subscription subscribe(std::function<void(const T&)> callback, bool immediate = true) {
        auto slot = std::make_shared<Slot>();
        slot->callback = std::move(callback);
        state_->slots.push_back(slot);
        auto guard = Subscription([weak = std::weak_ptr<Slot>(slot)] {
            if (auto existing = weak.lock()) existing->active = false;
        });
        if (immediate && slot->active) slot->callback(state_->value);
        return guard;
    }
private:
    std::shared_ptr<State> state_;
};
} // namespace marlinspike
