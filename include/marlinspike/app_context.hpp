#pragma once
#include <concepts>
#include <memory>
#include <stdexcept>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "marlinspike/scheduler.hpp"

namespace marlinspike {
// Single-threaded application ownership. Store references remain valid until
// context destruction; dependent stores are destroyed before dependencies.
class AppContext {
    std::unordered_map<std::type_index, void*> stores_;
    std::unordered_set<std::type_index> constructing_;
    std::vector<std::shared_ptr<void>> owners_;
public:
    AppContext() = default;
    AppContext(const AppContext&) = delete;
    AppContext& operator=(const AppContext&) = delete;
    ~AppContext() { while (!owners_.empty()) owners_.pop_back(); }
    template<class T> T& use_store() {
        const std::type_index key(typeid(T));
        if (auto it = stores_.find(key); it != stores_.end())
            return *static_cast<T*>(it->second);
        if (!constructing_.insert(key).second)
            throw std::logic_error("cyclic store construction");
        try {
            std::shared_ptr<T> store;
            if constexpr (std::constructible_from<T, AppContext&>)
                store = std::make_shared<T>(*this);
            else
                store = std::make_shared<T>();
            owners_.push_back(store);
            try { stores_.emplace(key, store.get()); }
            catch (...) { owners_.pop_back(); throw; }
            constructing_.erase(key);
            return *store;
        } catch (...) { constructing_.erase(key); throw; }
    }
    template<class T, class F> void patch(F&& fn) {
        auto& store = use_store<T>();
        batch([&] { std::invoke(std::forward<F>(fn), store); });
    }
};
template<class T> T make_model(AppContext& context) {
    if constexpr (std::constructible_from<T, AppContext&>) return T(context);
    else return T{};
}
} // namespace marlinspike
