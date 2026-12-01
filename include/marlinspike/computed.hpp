#pragma once
#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>
#include "marlinspike/signal.hpp"

namespace marlinspike {
// Explicit, immutable dependency graph. Sources must outlive the computed.
// Evaluators should be pure and must not mutate reactive state.
template<class T>
class Computed {
    struct State {
        std::function<T()> evaluate;
        Signal<T> value;
        std::size_t rank;
        std::size_t key = detail::Scheduler::current().key();
        std::vector<Subscription> edges;
        State(std::function<T()> fn, std::size_t level)
            : evaluate(std::move(fn)), value(evaluate()), rank(level) {
            diagnostics::record(&diagnostics::Counters::computed_evaluations);
        }
    };
public:
    template<class F, class... Sources>
    explicit Computed(F&& fn, Sources&... sources)
        : state_(std::make_shared<State>(std::forward<F>(fn),
              1 + std::max({std::size_t{0}, sources.rank()...}))) {
        (connect(sources), ...);
    }
    Computed(const Computed&) = delete;
    Computed& operator=(const Computed&) = delete;
    const T& get() const noexcept { return state_->value.get(); }
    std::size_t rank() const noexcept { return state_->rank; }
    Subscription subscribe(std::function<void(const T&)> fn, bool immediate = true) {
        return state_->value.subscribe(std::move(fn), immediate);
    }
    Subscription subscribe_derived(std::size_t rank, std::function<void(const T&)> fn) {
        return state_->value.subscribe_derived(rank, std::move(fn));
    }
private:
    template<class Source>
    void connect(Source& source) {
        auto weak = std::weak_ptr<State>(state_);
        // Edge jobs run at the source rank; all edges enqueue the same
        // destination evaluation at its higher rank.
        state_->edges.push_back(source.subscribe_derived(source.rank(),
            [weak](const auto&) {
                if (auto state = weak.lock()) {
                    detail::Scheduler::current().derived(state->rank, state->key, [weak] {
                        if (auto target = weak.lock()) {
                            diagnostics::record(&diagnostics::Counters::computed_evaluations);
                            target->value.set(target->evaluate());
                        }
                    });
                }
            }));
    }
    std::shared_ptr<State> state_;
};

template<class F, class... Sources>
Computed(F&&, Sources&...) -> Computed<std::remove_cvref_t<std::invoke_result_t<F&>>>;
} // namespace marlinspike
