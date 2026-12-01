#pragma once
#include <string>
#include "marlinspike/component.hpp"

namespace app {
struct FormDemo {
    marlinspike::Signal<std::string> name{"Spike"};
    marlinspike::Signal<bool> busy{false};
    marlinspike::Signal<std::string> saved{""};
    void save(const std::string& value) { saved.set(value); }
    void reset() { name.set(""); saved.set(""); }
};
struct TextField {
    marlinspike::Signal<std::string> value{""};
    marlinspike::Signal<bool> disabled{false};
    marlinspike::Signal<std::string> draft{""};
    marlinspike::Emit<std::string> update;
    marlinspike::Emit<std::string> submit;
    void changed() { update.emit(draft.get()); }
    void confirm() { submit.emit(value.get()); }
    TextField() : sync(value.subscribe([this](const auto& text) { draft.set(text); })) {}
private:
    marlinspike::Subscription sync;
};
}
