#pragma once
#include <string>
#include "marlinspike/composition.hpp"
namespace app {
struct Theme {
    marlinspike::Signal<std::string> name;
    explicit Theme(std::string initial) : name(std::move(initial)) {}
};
struct ToggleBehavior {
    marlinspike::Signal<bool> visible{true};
    void toggle() { visible.set(!visible.get()); }
};
struct CompositionDemo {
    Theme& theme;
    marlinspike::CompositionScope scope;
    ToggleBehavior& toggle = scope.use<ToggleBehavior>();
    marlinspike::Signal<bool>& visible = toggle.visible;
    marlinspike::Signal<std::string>& name;
    explicit CompositionDemo(marlinspike::ComponentContext& ctx)
        : theme(ctx.provide<Theme>("Ocean")), name(theme.name) {}
    void change_theme() { name.set(name.get() == "Ocean" ? "Forest" : "Ocean"); }
    void toggle_local() { toggle.toggle(); }
};
struct ThemeOverride {
    explicit ThemeOverride(marlinspike::ComponentContext& ctx) { ctx.provide<Theme>("Amber"); }
};
struct ThemedLabel {
    marlinspike::Signal<std::string>& name;
    explicit ThemedLabel(marlinspike::ComponentContext& ctx) : name(ctx.inject<Theme>().name) {}
};
struct DemoCard {};
}
