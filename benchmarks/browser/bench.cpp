#include "marlinspike/diagnostics.hpp"
#include "marlinspike/dom.hpp"
#include "marlinspike/dom_scheduler.hpp"
#include "marlinspike/signal.hpp"
#include "marlinspike/update_queue.hpp"
#include <emscripten.h>
#include <memory>
#include <stdexcept>
#include <string>

namespace {
struct Bench {
    marlinspike::dom::Element root = marlinspike::dom::Element::query("#bench-root");
    marlinspike::dom::Element immediate = marlinspike::dom::Element::create("span");
    marlinspike::dom::Element batched = marlinspike::dom::Element::create("span");
    marlinspike::Signal<int> direct_value{-1};
    marlinspike::Signal<int> batch_value{-1};
    marlinspike::UpdateQueue updates{marlinspike::dom::post_microtask};
    marlinspike::Subscription direct_sub;
    marlinspike::Subscription batch_sub;

    Bench() {
        if (!root) throw std::runtime_error("missing #bench-root");
        immediate.append_to(root);
        batched.append_to(root);
        direct_sub = direct_value.subscribe([this](int value) {
            immediate.text(std::to_string(value));
        }, false);
        batch_sub = batch_value.subscribe([this](int) {
            updates.enqueue(1, [this] {
                batched.text(std::to_string(batch_value.get()));
            });
        }, false);
    }
};
std::unique_ptr<Bench> benchmark;
}

extern "C" {
EMSCRIPTEN_KEEPALIVE void marlinspike_bench_run(int mode, int writes) {
    if (!benchmark || mode < 0 || mode > 1 || writes < 1 || writes > 1000000)
        return;
    marlinspike::diagnostics::reset();
    for (int i = 0; i < writes; ++i) {
        if (mode == 0) benchmark->direct_value.set(i);
        else benchmark->batch_value.set(i);
    }
}
EMSCRIPTEN_KEEPALIVE int marlinspike_bench_dom_writes() {
    return static_cast<int>(marlinspike::diagnostics::snapshot().dom_text_writes);
}
EMSCRIPTEN_KEEPALIVE int marlinspike_bench_schedules() {
    return static_cast<int>(marlinspike::diagnostics::snapshot().dom_flush_scheduled);
}
EMSCRIPTEN_KEEPALIVE int marlinspike_bench_flushes() {
    return static_cast<int>(marlinspike::diagnostics::snapshot().dom_flushes);
}
EMSCRIPTEN_KEEPALIVE int marlinspike_bench_coalesced() {
    return static_cast<int>(marlinspike::diagnostics::snapshot().dom_invalidations_coalesced);
}
}

int main() {
    benchmark = std::make_unique<Bench>();
    return 0;
}
