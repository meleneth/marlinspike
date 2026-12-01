#pragma once
#include <concepts>
#include <functional>
#include <memory>
#include <stdexcept>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include "marlinspike/app_context.hpp"
#include "marlinspike/watch.hpp"
#include "marlinspike/ownership.hpp"

namespace marlinspike {
// A typed provider chain. Bindings cannot be replaced: references remain
// valid for the lifetime of the scope and all descendants retaining it.
class ProviderScope {
    std::shared_ptr<ProviderScope> parent_;
    std::unordered_map<std::type_index, std::shared_ptr<void>> values_;
public:
    explicit ProviderScope(std::shared_ptr<ProviderScope> parent = {})
        : parent_(std::move(parent)) {}
    ProviderScope(const ProviderScope&) = delete;
    ProviderScope& operator=(const ProviderScope&) = delete;
    template<class T, class... Args> T& provide(Args&&... args) {
        const std::type_index key(typeid(T));
        if (values_.contains(key)) throw std::logic_error("duplicate provider");
        auto value = std::make_shared<T>(std::forward<Args>(args)...);
        auto [it, inserted] = values_.emplace(key, value);
        if (!inserted) throw std::logic_error("duplicate provider");
        return *value;
    }
    template<class T> T* find() const {
        const auto it = values_.find(std::type_index(typeid(T)));
        if (it != values_.end()) return static_cast<T*>(it->second.get());
        return parent_ ? parent_->find<T>() : nullptr;
    }
    template<class T> T& inject() const {
        if (auto* value = find<T>()) return *value;
        throw std::logic_error("missing provider");
    }
};

// Model-scoped composition; destroyed after the model, before the application.
// Composables may own signals, computed values and subscriptions via RAII.
class ComponentContext {
    std::shared_ptr<AppContext> app_;
    std::shared_ptr<ProviderScope> providers_;
public:
    explicit ComponentContext(std::shared_ptr<AppContext> app,
                              std::shared_ptr<ProviderScope> parent = {})
        : app_(std::move(app)), providers_(std::make_shared<ProviderScope>(std::move(parent))) {
        if (!app_) throw std::invalid_argument("null application context");
    }
    AppContext& app() const { return *app_; }
    std::shared_ptr<ProviderScope> providers() const { return providers_; }
    template<class T> T& use_store() { return app().use_store<T>(); }
    template<class T, class... Args> T& provide(Args&&... args) {
        return providers_->provide<T>(std::forward<Args>(args)...);
    }
    template<class T> T& inject() const { return providers_->inject<T>(); }
    template<class T> T* find() const { return providers_->find<T>(); }
    template<class F, class... Args>
    decltype(auto) use(F&& factory, Args&&... args) {
        return std::invoke(std::forward<F>(factory), *this, std::forward<Args>(args)...);
    }
};
template<class T> T make_model(ComponentContext& context) {
    if constexpr (std::constructible_from<T, ComponentContext&>) return T(context);
    else return make_model<T>(context.app());
}

// Own effects and reusable behavior in a model. Clearing disconnects effects
// before destroying the objects those effects may reference.
class CompositionScope {
    OwnedChildren objects_;
    EffectScope effects_;
public:
    CompositionScope() = default;
    CompositionScope(const CompositionScope&) = delete;
    CompositionScope& operator=(const CompositionScope&) = delete;
    template<class T, class... Args> T& use(Args&&... args) {
        return objects_.emplace<T>(std::forward<Args>(args)...);
    }
    void own(Subscription subscription) { effects_.own(std::move(subscription)); }
    void clear() noexcept { effects_.clear(); objects_.clear(); }
};
} // namespace marlinspike
