#pragma once
#include <functional>
#include <utility>

namespace marlinspike {
// Move-only, deterministic subscription cleanup. Safe to hold in aggregates.
class Subscription {
public:
    Subscription() = default;
    explicit Subscription(std::function<void()> cleanup) : cleanup_(std::move(cleanup)) {}
    Subscription(const Subscription&) = delete;
    Subscription& operator=(const Subscription&) = delete;
    Subscription(Subscription&& other) noexcept : cleanup_(std::exchange(other.cleanup_, {})) {}
    Subscription& operator=(Subscription&& other) noexcept {
        if (this != &other) {
            reset();
            cleanup_ = std::exchange(other.cleanup_, {});
        }
        return *this;
    }
    ~Subscription() { reset(); }
    void reset() noexcept {
        if (auto cleanup = std::exchange(cleanup_, {})) cleanup();
    }
    explicit operator bool() const noexcept { return static_cast<bool>(cleanup_); }
private:
    std::function<void()> cleanup_;
};
} // namespace marlinspike
