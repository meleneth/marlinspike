#pragma once
namespace marlinspike {
// The mount scope is deliberately generic so lifecycle contracts can be
// tested without Emscripten. Hooks must not recursively mount/unmount a view.
template<class Model, class Scope>
void notify_mounted(Model& model, Scope& scope) {
    if constexpr (requires { model.on_mounted(scope); }) model.on_mounted(scope);
    else if constexpr (requires { model.on_mounted(); }) model.on_mounted();
}
template<class Model>
void notify_unmounting(Model& model) noexcept {
    if constexpr (requires { model.on_unmounting(); }) {
        static_assert(noexcept(model.on_unmounting()), "on_unmounting must be noexcept");
        model.on_unmounting();
    }
}
}
