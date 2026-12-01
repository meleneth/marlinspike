#pragma once
#include <cstddef>
#include <functional>
#include <exception>
#include <map>
#include <memory>
#include <stdexcept>
#include <utility>

namespace marlinspike {
namespace detail {
// Lower ranks settle before higher ranks. Ordinary observers run last.
// Monotonic keys preserve registration order and avoid address reuse.
class Scheduler {
    using Job = std::function<void()>;
    using Key = std::size_t;
    using Queue = std::map<Key, Job>;
    std::map<std::size_t, Queue> derived_;
    Queue effects_;
    bool flushing_ = false;
    std::size_t depth_ = 0;
    std::size_t next_key_ = 0;
public:
    static Scheduler& current() {
        static thread_local Scheduler instance;
        return instance;
    }
    std::size_t key() noexcept { return ++next_key_; }
    void begin() noexcept { ++depth_; }
    void end() { --depth_; flush(); }
    void derived(std::size_t rank, Key key, Job job) {
        derived_[rank].insert_or_assign(std::move(key), std::move(job));
    }
    void effect(Key key, Job job) {
        effects_.insert_or_assign(std::move(key), std::move(job));
    }
    void flush() {
        if (depth_ || flushing_) return;
        flushing_ = true;
        try {
            std::size_t steps = 0;
            while (!derived_.empty() || !effects_.empty()) {
                if (++steps > 1000000) throw std::logic_error("reactive scheduler did not settle");
                if (!derived_.empty()) {
                    auto first = derived_.begin();
                    auto node = first->second.extract(first->second.begin());
                    if (first->second.empty()) derived_.erase(first);
                    node.mapped()();
                } else {
                    auto node = effects_.extract(effects_.begin());
                    node.mapped()();
                }
            }
            flushing_ = false;
        } catch (...) {
            flushing_ = false;
            // Preserve remaining work for a subsequent flush.
            throw;
        }
    }
};
} // namespace detail

// Batching delays notifications, not writes. It is not rollback/ACID.
template<class F>
void batch(F&& fn) {
    auto& scheduler = detail::Scheduler::current();
    scheduler.begin();
    try { std::invoke(std::forward<F>(fn)); }
    catch (...) {
        auto error = std::current_exception();
        try { scheduler.end(); } catch (...) {}
        std::rethrow_exception(error);
    }
    scheduler.end();
}
} // namespace marlinspike
