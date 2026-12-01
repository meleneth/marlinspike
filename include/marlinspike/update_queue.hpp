#pragma once
#include <cstddef>
#include <functional>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>
#include "marlinspike/diagnostics.hpp"

namespace marlinspike {

// Coalesces invalidations by identity until the next scheduler turn.
// The scheduler must defer the supplied callback (e.g. queueMicrotask).
// Tests can inject a manual scheduler with no browser dependency.
// Main-thread only, like the browser DOM.
class UpdateQueue {
public:
    using Task = std::function<void()>;
    using Scheduler = std::function<void(Task)>;

    explicit UpdateQueue(Scheduler schedule)
        : state_(std::make_shared<State>(std::move(schedule))) {}
    UpdateQueue(const UpdateQueue&) = delete;
    UpdateQueue& operator=(const UpdateQueue&) = delete;
    ~UpdateQueue() { cancel(); }

    void enqueue(std::size_t key, Task task) {
        auto state = state_;
        if (!state || state->cancelled) return;
        if (auto it = state->indices.find(key); it != state->indices.end()) {
            diagnostics::record(&diagnostics::Counters::dom_invalidations_coalesced);
            // Last invalidation wins; only one evaluation of this binding.
            state->pending[it->second].second = std::move(task);
        } else {
            state->indices.emplace(key, state->pending.size());
            state->pending.emplace_back(key, std::move(task));
        }
        if (!state->scheduled) {
            state->scheduled = true;
            diagnostics::record(&diagnostics::Counters::dom_flush_scheduled);
            state->schedule([weak = std::weak_ptr<State>(state)] {
                if (auto current = weak.lock()) flush(*current);
            });
        }
    }

    void cancel() noexcept {
        auto state = std::move(state_);
        if (!state) return;
        state->cancelled = true;
        state->pending.clear();
        state->indices.clear();
    }

    [[nodiscard]] std::size_t pending() const noexcept {
        return state_ ? state_->pending.size() : 0;
    }

private:
    struct State {
        explicit State(Scheduler scheduler) : schedule(std::move(scheduler)) {}
        Scheduler schedule;
        std::vector<std::pair<std::size_t, Task>> pending;
        std::unordered_map<std::size_t, std::size_t> indices;
        bool scheduled = false;
        bool cancelled = false;
    };

    static void flush(State& state) {
        if (state.cancelled) return;
        state.scheduled = false;
        diagnostics::record(&diagnostics::Counters::dom_flushes);
        auto work = std::move(state.pending);
        state.pending.clear();
        state.indices.clear();
        for (auto& [key, task] : work) {
            if (state.cancelled) break;
            if (task) task();
        }
    }

    std::shared_ptr<State> state_;
};
} // namespace marlinspike
