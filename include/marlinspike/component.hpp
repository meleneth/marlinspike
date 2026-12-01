#pragma once
#include <functional>
#include <memory>
#include <utility>
#include <vector>
#include <algorithm>
#include "marlinspike/signal.hpp"

namespace marlinspike {
template<class... Args>
class Emit {
    struct Slot { std::function<void(Args...)> fn; bool active = true; };
    using Slots = std::vector<std::shared_ptr<Slot>>;
    std::shared_ptr<Slots> slots_ = std::make_shared<Slots>();
public:
    Emit() = default;
    Emit(const Emit&) = delete;
    Emit& operator=(const Emit&) = delete;
    template<class F> Subscription subscribe(F&& fn) {
        auto slot = std::make_shared<Slot>(Slot{std::forward<F>(fn)});
        slots_->push_back(slot);
        return Subscription([owner = std::weak_ptr<Slots>(slots_), weak = std::weak_ptr<Slot>(slot)] {
            if (auto s = weak.lock()) {
                s->active = false;
                if (auto list = owner.lock()) std::erase(*list, s);
            }
        });
    }
    void emit(Args... args) {
        auto snapshot = *slots_;
        for (auto& slot : snapshot)
            if (slot->active) slot->fn(args...);
    }
};
template<class T, class Source>
Subscription bind_prop(Signal<T>& target, Source& source) {
    return source.subscribe([&target](const T& value) { target.set(value); });
}
template<class T>
Subscription bind_model(Signal<T>& parent, Emit<T>& update) {
    return update.subscribe([&parent](const T& value) { parent.set(value); });
}
} // namespace marlinspike
