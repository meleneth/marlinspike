#include "marlinspike/dom.hpp"
#include "marlinspike/computed.hpp"
#include <emscripten.h>
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <vector>

namespace {
constexpr int count = 10000;
constexpr int burst = 1000;
using marlinspike::dom::Element;
struct Mutation { int id; int value; };
static_assert(sizeof(Mutation) == 8);
EM_JS(void, apply_values, (const Mutation* data, int size), {
    const start = data >>> 2;
    for (let i = 0; i < size; ++i) {
        const offset = start + 2 * i;
        Module.shootoutNodes[HEAP32[offset]].textContent = String(HEAP32[offset + 1]);
    }
});
EM_JS(void, cache_nodes, (), {
    Module.shootoutNodes = Array.from(document.getElementById('rows').children,
        row => row.firstChild);
});
struct Row {
    marlinspike::Signal<int> value;
    marlinspike::Computed<int> score;
    Element node, label;
    marlinspike::Subscription sub;
    explicit Row(int id) : value(id % 100), score([this]{ return value.get()*3+7; }, value),
        node(Element::create("div")), label(Element::create("span")) {}
};
std::vector<std::unique_ptr<Row>> rows;
std::vector<Mutation> pending;
Element root;
Element anchor;
int mode = 0;
int crossings = 0;
int bytes = 0;
bool filtered = false, reversed = false;
int selected = -1;
void order_rows() {
    for (int i=0; i<count; ++i) {
        const int id = reversed ? count-1-i : i;
        rows[id]->node.insert_before(anchor);
        ++crossings;
    }
}
void flush() {
    if (mode && !pending.empty()) {
        apply_values(pending.data(), static_cast<int>(pending.size()));
        ++crossings;
        bytes += static_cast<int>(pending.size()*sizeof(Mutation));
        pending.clear();
    }
}
}
extern "C" {
EMSCRIPTEN_KEEPALIVE void shootout_init(int batched) {
    mode = batched;
    root = Element::query("#rows");
    rows.reserve(count);
    pending.reserve(count);
    for (int id=0; id<count; ++id) {
        auto row = std::make_unique<Row>(id);
        row->node.attribute("data-id", std::to_string(id));
        row->label.text(std::to_string(row->score.get()));
        row->label.append_to(row->node);
        row->node.append_to(root);
        row->sub = row->score.subscribe([id](int value) {
            if (mode) pending.push_back({id,value});
            else {
                auto text = std::to_string(value);
                rows[id]->label.text(text);
                ++crossings;
                bytes += static_cast<int>(text.size()+1);
            }
        }, false);
        rows.push_back(std::move(row));
    }
    cache_nodes();
    anchor = Element::create_comment();
    anchor.append_to(root);
}
EMSCRIPTEN_KEEPALIVE void shootout_step(int operation, int sequence) {
    crossings = bytes = 0;
    if (operation == 0) {
        marlinspike::batch([&] {
            for (int i=0; i<burst; ++i) {
                auto& value = rows[(i*7+sequence*13)%count]->value;
                value.set(value.get()+1);
            }
        });
        flush();
    } else if (operation == 1) {
        filtered = !filtered;
        for (int id=0; id<count; ++id) if (id%2) {
            rows[id]->node.boolean_property("hidden", filtered);
            ++crossings;
        }
    } else if (operation == 2) {
        reversed = !reversed;
        order_rows();
    } else if (operation == 3) {
        if (selected >= 0) {
            rows[selected]->node.attribute("class", "");
            ++crossings;
        }
        selected = sequence % count;
        rows[selected]->node.attribute("class", "selected");
        ++crossings;
    }
}
EMSCRIPTEN_KEEPALIVE int shootout_crossings() { return crossings; }
EMSCRIPTEN_KEEPALIVE int shootout_bytes() { return bytes; }
}
int main() { return 0; }
