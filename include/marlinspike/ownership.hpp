#pragma once
#include <memory>
#include <utility>
#include <vector>

namespace marlinspike {
class OwnedChildren {
    using Child = std::unique_ptr<void, void(*)(void*)>;
    std::vector<Child> children_;
public:
    OwnedChildren() = default;
    OwnedChildren(const OwnedChildren&) = delete;
    OwnedChildren& operator=(const OwnedChildren&) = delete;
    ~OwnedChildren() { clear(); }
    template<class T, class... Args>
    T& emplace(Args&&... args) {
        auto child = std::make_unique<T>(std::forward<Args>(args)...);
        children_.emplace_back(child.get(), [](void* ptr) { delete static_cast<T*>(ptr); });
        return *child.release();
    }
    void clear() noexcept {
        while (!children_.empty()) children_.pop_back();
    }
};

template<class T>
class Conditional {
    std::unique_ptr<T> active_;
public:
    template<class Factory>
    void update(bool visible, Factory&& factory) {
        if (!visible) active_.reset();
        else if (!active_) active_ = std::forward<Factory>(factory)();
    }
    bool mounted() const noexcept { return static_cast<bool>(active_); }
};
} // namespace marlinspike
