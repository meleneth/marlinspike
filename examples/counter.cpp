#include "marlinspike/dom.hpp"
#include "marlinspike/signal.hpp"
#include <memory>
#include <string>
#include <stdexcept>

using namespace marlinspike;

struct App {
    dom::Element button = dom::Element::query("#increment");
    dom::Element output = dom::Element::query("#count");
    dom::Element status = dom::Element::query("#status");
    Signal<int> count{0};
    Subscription render;
    Subscription clicks;
    Subscription connectivity;

    App() {
        if (!button || !output || !status) throw std::runtime_error("demo DOM is missing");
        render = count.subscribe([this](int n) {
            output.text("Count: " + std::to_string(n));
        });
        clicks = button.on("click", [this] {
            count.set(count.get() + 1);
        });
        connectivity = button.watch_connection([this](bool attached) {
            status.text(attached ? "Button attached" : "Button detached");
        });
    }
};

int main() {
    static auto app = std::make_unique<App>();
    return 0;
}
