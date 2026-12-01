#include "counter.hpp"
#include "marlinspike/dom.hpp"
#include <memory>
#include <stdexcept>
#include <string>

namespace {
struct Application {
    app::Counter counter;
    marlinspike::dom::Element count = marlinspike::dom::Element::query("#count");
    marlinspike::dom::Element increment = marlinspike::dom::Element::query("#increment");
    marlinspike::dom::Element reset = marlinspike::dom::Element::query("#reset");
    marlinspike::Subscription render;
    marlinspike::Subscription on_increment;
    marlinspike::Subscription on_reset;

    Application() {
        if (!count || !increment || !reset) throw std::runtime_error("missing application DOM");
        render = counter.value.subscribe([this](int n) {
            count.text("Count: " + std::to_string(n));
        });
        on_increment = increment.on("click", [this] { counter.increment(); });
        on_reset = reset.on("click", [this] { counter.reset(); });
    }
};
} // namespace

int main() {
    static auto application = std::make_unique<Application>();
    return 0;
}
