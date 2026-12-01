#pragma once
#include <functional>
#include <memory>
#include <utility>
#include <vector>
#include "marlinspike/signal.hpp"

namespace marlinspike {
// Explicit sources, consistent with Computed's immutable dependency graph.
// Multiple changed sources coalesce into one effect after derived values settle.
template<class F, class... Sources>
Subscription watch_effect(F&& fn, Sources&... sources) {
    struct State {
        std::function<void()> run;
        std::vector<Subscription> edges;
        std::size_t key = detail::Scheduler::current().key();
    };
    auto state = std::make_shared<State>();
    state->run = std::forward<F>(fn);
    auto connect = [&](auto& source) {
        auto weak = std::weak_ptr<State>(state);
        state->edges.push_back(source.subscribe_derived(source.rank(), [weak](const auto&) {
            if (auto s = weak.lock())
                detail::Scheduler::current().effect(s->key, [weak] {
                    if (auto current = weak.lock()) current->run();
                });
        }));
    };
    (connect(sources), ...);
    batch([&] { state->run(); });
    return Subscription([state = std::move(state)]() mutable { state.reset(); });
}
template<class Source, class F>
Subscription watch(Source& source, F&& fn, bool immediate = false) {
    return source.subscribe(std::forward<F>(fn), immediate);
}
class EffectScope {
    std::vector<Subscription> subscriptions_;
public:
    EffectScope() = default;
    EffectScope(const EffectScope&) = delete;
    EffectScope& operator=(const EffectScope&) = delete;
    void own(Subscription subscription) { subscriptions_.push_back(std::move(subscription)); }
    void clear() noexcept { subscriptions_.clear(); }
};
} // namespace marlinspike
