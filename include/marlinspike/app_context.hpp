#pragma once
#include <concepts>
#include <functional>
#include <utility>
#include <memory>
#include <stdexcept>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "marlinspike/watch.hpp"

namespace marlinspike {
// Single-threaded application ownership. Store references remain valid until
// context destruction; dependent stores are destroyed before dependencies.
class AppContext {
    std::unordered_map<std::type_index, void*> stores_;
    std::unordered_set<std::type_index> constructing_;
    using Plugin = std::function<void(void*, EffectScope&)>;
    struct OwnedStore {
        std::shared_ptr<void> store;
        std::unique_ptr<EffectScope> effects;
    };
    std::unordered_map<std::type_index, std::vector<Plugin>> plugins_;
    std::vector<OwnedStore> owners_;
public:
    AppContext() = default;
    AppContext(const AppContext&) = delete;
    AppContext& operator=(const AppContext&) = delete;
    ~AppContext() { while (!owners_.empty()) owners_.pop_back(); }
    // Register before first use of T. Plugins run in registration order,
    // once per successful store construction, and own cleanup via the scope.
    template<class T, class F> void use_store_plugin(F&& fn) {
        const std::type_index key(typeid(T));
        if (stores_.contains(key) || constructing_.contains(key))
            throw std::logic_error("store plugins must be registered before construction");
        plugins_[key].emplace_back(
            [callback = std::forward<F>(fn)](void* store, EffectScope& scope) mutable {
                std::invoke(callback, *static_cast<T*>(store), scope);
            });
    }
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
            std::unique_ptr<EffectScope> effects;
            if (auto it = plugins_.find(key); it != plugins_.end()) {
                effects = std::make_unique<EffectScope>();
                for (auto& plugin : it->second) plugin(store.get(), *effects);
            }
            owners_.push_back({store, std::move(effects)});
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
