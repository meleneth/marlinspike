#pragma once
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <utility>
#include <vector>
#include "marlinspike/diagnostics.hpp"
#include "marlinspike/scheduler.hpp"
#include "marlinspike/subscription.hpp"

namespace marlinspike {
// Single-threaded reactive value. Writes are immediate; notifications settle
// synchronously outside batches and at the outermost batch boundary otherwise.
template<class T>
class Signal {
    struct Slot {
        std::function<void(const T&)> callback;
        std::size_t rank{};
        std::size_t key = detail::Scheduler::current().key();
        bool derived = false;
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
    std::size_t rank() const noexcept { return 0; }

    void set(T value) {
        auto state = state_;
        diagnostics::record(&diagnostics::Counters::signal_sets);
        if constexpr (std::equality_comparable<T>) {
            if (state->value == value) return;
        }
        state->value = std::move(value);
        auto& scheduler = detail::Scheduler::current();
        for (const auto& slot : state->slots) {
            auto job = [owner = std::weak_ptr<State>(state),
                        weak = std::weak_ptr<Slot>(slot)] {
                auto current = owner.lock();
                auto observer = weak.lock();
                if (current && observer && observer->active) {
                    diagnostics::record(&diagnostics::Counters::signal_notifications);
                    auto invoke = observer->callback;
                    invoke(current->value);
                }
            };
            if (slot->derived) scheduler.derived(slot->rank, slot->key, std::move(job));
            else scheduler.effect(slot->key, std::move(job));
        }
        scheduler.flush();
    }

    Subscription subscribe(std::function<void(const T&)> callback, bool immediate = true) {
        return connect(std::move(callback), immediate, false, 0);
    }

    // Internal graph edge. Rank is the graph edge scheduling priority.
    Subscription subscribe_derived(std::size_t rank, std::function<void(const T&)> callback) {
        return connect(std::move(callback), false, true, rank);
    }
private:
    Subscription connect(std::function<void(const T&)> callback, bool immediate,
                         bool derived, std::size_t rank) {
        auto state = state_;
        auto slot = std::make_shared<Slot>();
        slot->callback = std::move(callback);
        slot->rank = rank;
        slot->derived = derived;
        state->slots.push_back(slot);
        diagnostics::record(&diagnostics::Counters::subscriptions_created);
        auto guard = Subscription([weak = std::weak_ptr<Slot>(slot),
                                   owner = std::weak_ptr<State>(state)] {
            if (auto existing = weak.lock()) {
                existing->active = false;
                existing->callback = {};
                diagnostics::record(&diagnostics::Counters::subscriptions_removed);
                if (auto current = owner.lock()) std::erase(current->slots, existing);
            }
        });
        if (immediate && slot->active) {
            diagnostics::record(&diagnostics::Counters::signal_notifications);
            auto invoke = slot->callback;
            invoke(state->value);
        }
        return guard;
    }
    std::shared_ptr<State> state_;
};
} // namespace marlinspike
