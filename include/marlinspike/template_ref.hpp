#pragma once
#include <memory>
#include <stdexcept>
#include "marlinspike/dom.hpp"
namespace marlinspike::dom {
// A non-owning model-facing reference, backed by a mount-owned retained handle.
class TemplateRef {
    struct State { Element element; bool bound = false; };
    std::shared_ptr<State> state_ = std::make_shared<State>();
public:
    TemplateRef() = default;
    TemplateRef(const TemplateRef&) = delete;
    TemplateRef& operator=(const TemplateRef&) = delete;
    explicit operator bool() const noexcept { return state_->bound; }
    const Element& get() const {
        if (!state_->bound) throw std::logic_error("template ref is not mounted");
        return state_->element;
    }
    Subscription bind(const Element& element) {
        if (state_->bound) throw std::logic_error("duplicate mounted template ref");
        auto guard = Subscription([weak = std::weak_ptr<State>(state_)] {
            if (auto state = weak.lock()) {
                state->bound = false;
                state->element = Element{};
            }
        });
        state_->element = element.retain();
        state_->bound = true;
        return guard;
    }
};
}
