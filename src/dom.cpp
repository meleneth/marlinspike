#include "marlinspike/dom.hpp"
#include "marlinspike/diagnostics.hpp"

namespace diag = marlinspike::diagnostics;
#include <emscripten.h>
#include <atomic>
#include <cstdlib>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

namespace {
std::unordered_map<int, std::function<void(int)>> callbacks;
int next_token = 1;
std::unordered_map<int, std::function<void()>> microtasks;
int next_microtask = 1;
int add_callback(std::function<void(int)> callback) {
    const int token = next_token++;
    callbacks.emplace(token, std::move(callback));
    return token;
}

EM_JS(void, js_schedule_microtask, (int token), {
    queueMicrotask(() => Module._marlinspike_microtask(token));
});
EM_JS(int, js_query, (const char* selector), {
    const element = document.querySelector(UTF8ToString(selector));
    if (!element) return 0;
    const s = Module.marlinspike ||= {next: 1, elements: new Map(), listeners: new Map()};
    const id = s.next++;
    s.elements.set(id, element);
    return id;
});
EM_JS(int, js_create, (const char* tag), {
    const element = document.createElement(UTF8ToString(tag));
    const s = Module.marlinspike ||= {next: 1, elements: new Map(), listeners: new Map()};
    const id = s.next++;
    s.elements.set(id, element);
    return id;
});
EM_JS(int, js_create_text, (), {
    const node = document.createTextNode("");
    const s = Module.marlinspike ||= {next: 1, elements: new Map(), listeners: new Map()};
    const id = s.next++;
    s.elements.set(id, node);
    return id;
});
EM_JS(int, js_create_comment, (), {
    const node = document.createComment("spike");
    const s = Module.marlinspike ||= {next: 1, elements: new Map(), listeners: new Map()};
    const id = s.next++;
    s.elements.set(id, node);
    return id;
});
EM_JS(void, js_insert_before, (int child, int anchor), {
    const s = Module.marlinspike;
    const c = s.elements.get(child), a = s.elements.get(anchor);
    if (c && a && a.parentNode) a.parentNode.insertBefore(c, a);
    else throw new Error("invalid Marlinspike insertion anchor");
});
EM_JS(void, js_property, (int id, const char* key, const char* value), {
    const node = Module.marlinspike.elements.get(id);
    if (node) node[UTF8ToString(key)] = UTF8ToString(value);
});
EM_JS(void, js_boolean_property, (int id, const char* key, int value), {
    const node = Module.marlinspike.elements.get(id);
    if (node) node[UTF8ToString(key)] = !!value;
});
EM_JS(char*, js_read_string, (int id, const char* key), {
    const value = String(Module.marlinspike.elements.get(id)[UTF8ToString(key)]);
    const bytes = lengthBytesUTF8(value) + 1;
    const ptr = _malloc(bytes);
    if (ptr) stringToUTF8(value, ptr, bytes);
    return ptr;
});
EM_JS(int, js_read_bool, (int id, const char* key), {
    return Module.marlinspike.elements.get(id)[UTF8ToString(key)] ? 1 : 0;
});
EM_JS(int, js_retain, (int id), {
    const s = Module.marlinspike;
    const node = s.elements.get(id);
    if (!node) return 0;
    const copy = s.next++;
    s.elements.set(copy, node);
    return copy;
});
EM_JS(void, js_focus, (int id), {
    Module.marlinspike.elements.get(id)?.focus();
});
EM_JS(void, js_blur, (int id), {
    Module.marlinspike.elements.get(id)?.blur();
});
EM_JS(void, js_release, (int id), {
    Module.marlinspike.elements.delete(id);
});
EM_JS(int, js_connected, (int id), {
    return Module.marlinspike.elements.get(id)?.isConnected ? 1 : 0;
});
EM_JS(void, js_text, (int id, const char* str), {
    const el = Module.marlinspike.elements.get(id);
    if (el) el.textContent = UTF8ToString(str);
});
EM_JS(void, js_attribute, (int id, const char* key, const char* value), {
    const el = Module.marlinspike.elements.get(id);
    if (el) el.setAttribute(UTF8ToString(key), UTF8ToString(value));
});
EM_JS(void, js_append, (int child, int parent), {
    const s = Module.marlinspike;
    const c = s.elements.get(child), p = s.elements.get(parent);
    if (c && p) p.appendChild(c);
});
EM_JS(void, js_remove, (int id), {
    Module.marlinspike.elements.get(id)?.remove();
});
EM_JS(void, js_listen, (int element_id, const char* event, int token, int flags), {
    const s = Module.marlinspike;
    const el = s.elements.get(element_id);
    const type = UTF8ToString(event);
    const capture = !!(flags & 8);
    const once = !!(flags & 4);
    const handler = (event) => {
        if (flags & 1) event.preventDefault();
        if (flags & 2) event.stopPropagation();
        Module._marlinspike_dispatch(token, 1);
    };
    el.addEventListener(type, handler, {capture, once});
    s.listeners.set(token, () => el.removeEventListener(type, handler, capture));
});
EM_JS(void, js_watch, (int element_id, int token), {
    const s = Module.marlinspike;
    const el = s.elements.get(element_id);
    let previous = el.isConnected;
    const observer = new MutationObserver(() => {
        const current = el.isConnected;
        if (current !== previous) {
            previous = current;
            Module._marlinspike_dispatch(token, current ? 1 : 0);
        }
    });
    observer.observe(document, {subtree: true, childList: true});
    s.listeners.set(token, () => observer.disconnect());
});
EM_JS(void, js_unsubscribe, (int token), {
    const s = Module.marlinspike;
    s.listeners.get(token)?.();
    s.listeners.delete(token);
});
} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void marlinspike_microtask(int token) {
    auto it = microtasks.find(token);
    if (it == microtasks.end()) return;
    auto cb = std::move(it->second);
    microtasks.erase(it);
    cb();
}

extern "C" EMSCRIPTEN_KEEPALIVE void marlinspike_dispatch(int token, int state) {
    const auto it = callbacks.find(token);
    if (it != callbacks.end()) {
        auto callback = it->second; // safe if callback unsubscribes itself
        diag::record(&diag::Counters::dom_dispatches);
        callback(state);
    }
}

namespace marlinspike::dom {
void post_microtask(std::function<void()> callback) {
    const int token = next_microtask++;
    microtasks.emplace(token, std::move(callback));
    js_schedule_microtask(token);
}
Element Element::query(std::string_view selector) {
    const int handle = js_query(std::string(selector).c_str());
    if (handle) diag::record(&diag::Counters::dom_handles_acquired);
    return Element(handle);
}
Element Element::create(std::string_view tag) {
    const int handle = js_create(std::string(tag).c_str());
    diag::record(&diag::Counters::dom_nodes_created);
    diag::record(&diag::Counters::dom_handles_acquired);
    return Element(handle);
}
Element Element::create_text() {
    const int handle = js_create_text();
    diag::record(&diag::Counters::dom_nodes_created);
    diag::record(&diag::Counters::dom_handles_acquired);
    return Element(handle);
}
Element Element::create_comment() {
    const int handle = js_create_comment();
    diag::record(&diag::Counters::dom_nodes_created);
    diag::record(&diag::Counters::dom_handles_acquired);
    return Element(handle);
}
Element::Element(Element&& other) noexcept : handle_(std::exchange(other.handle_, 0)) {}
Element& Element::operator=(Element&& other) noexcept {
    if (this != &other) {
        release();
        handle_ = std::exchange(other.handle_, 0);
    }
    return *this;
}
Element::~Element() { release(); }
void Element::release() noexcept {
    if (handle_) {
        js_release(std::exchange(handle_, 0));
        diag::record(&diag::Counters::dom_handles_released);
    }
}
bool Element::connected() const { return handle_ && js_connected(handle_); }
Element Element::retain() const {
    if (!handle_) return {};
    const int copy = js_retain(handle_);
    if (copy) diag::record(&diag::Counters::dom_handles_acquired);
    return Element(copy);
}
void Element::focus() const { if (handle_) js_focus(handle_); }
void Element::blur() const { if (handle_) js_blur(handle_); }
void Element::text(std::string_view value) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    js_text(handle_, std::string(value).c_str());
    diag::record(&diag::Counters::dom_text_writes);
}
void Element::attribute(std::string_view key, std::string_view value) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    js_attribute(handle_, std::string(key).c_str(), std::string(value).c_str());
    diag::record(&diag::Counters::dom_attribute_writes);
}
void Element::property(std::string_view key, std::string_view value) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    js_property(handle_, std::string(key).c_str(), std::string(value).c_str());
    diag::record(&diag::Counters::dom_property_writes);
}
void Element::boolean_property(std::string_view key, bool value) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    js_boolean_property(handle_, std::string(key).c_str(), value ? 1 : 0);
    diag::record(&diag::Counters::dom_property_writes);
}
std::string Element::string_property(std::string_view key) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    std::unique_ptr<char, decltype(&std::free)> value(
        js_read_string(handle_, std::string(key).c_str()), &std::free);
    if (!value) throw std::bad_alloc();
    return std::string(value.get());
}
bool Element::boolean_property(std::string_view key) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    return js_read_bool(handle_, std::string(key).c_str()) != 0;
}
void Element::append_to(const Element& parent) const {
    if (!handle_ || !parent.handle_) throw std::logic_error("invalid DOM element handle");
    js_append(handle_, parent.handle_);
    diag::record(&diag::Counters::dom_appends);
}
void Element::insert_before(const Element& anchor) const {
    if (!handle_ || !anchor.handle_) throw std::logic_error("invalid DOM element handle");
    js_insert_before(handle_, anchor.handle_);
    diag::record(&diag::Counters::dom_appends);
}
void Element::remove() const {
    if (handle_) {
        js_remove(handle_);
        diag::record(&diag::Counters::dom_removes);
    }
}
Subscription Element::on(std::string_view event, std::function<void()> callback, EventOptions options) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    const int token = add_callback([cb = std::move(callback)](int) { cb(); });
    const int flags = (options.prevent ? 1 : 0) | (options.stop ? 2 : 0) | (options.once ? 4 : 0) | (options.capture ? 8 : 0);
    js_listen(handle_, std::string(event).c_str(), token, flags);
    diag::record(&diag::Counters::dom_listeners_created);
    return Subscription([token] {
        js_unsubscribe(token);
        callbacks.erase(token);
        diag::record(&diag::Counters::dom_listeners_removed);
    });
}
Subscription Element::watch_connection(std::function<void(bool)> callback) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    const int token = add_callback([cb = std::move(callback)](int state) { cb(state != 0); });
    js_watch(handle_, token);
    diag::record(&diag::Counters::dom_listeners_created);
    auto guard = Subscription([token] {
        js_unsubscribe(token);
        callbacks.erase(token);
        diag::record(&diag::Counters::dom_listeners_removed);
    });
    marlinspike_dispatch(token, connected() ? 1 : 0);
    return guard;
}
} // namespace marlinspike::dom
