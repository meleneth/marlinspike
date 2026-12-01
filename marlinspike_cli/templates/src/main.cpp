#include "Counter.gen.hpp"
#include <memory>
#include <stdexcept>

int main() {
    static auto view = std::make_unique<marlinspike::generated::CounterView>();
    auto root = marlinspike::dom::Element::query("#app");
    if (!root) throw std::runtime_error("missing #app mount point");
    view->mount(root);
    return 0;
}
