#include "marlinspike/dom.hpp"
#include <emscripten.h>
#include <atomic>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

namespace {
std::unordered_map<int, std::function<void(int)>> callbacks;
int next_token = 1;
int add_callback(std::function<void(int)> callback) {
    const int token = next_token++;
    callbacks.emplace(token, std::move(callback));
    return token;
}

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
EM_JS(void, js_property, (int id, const char* key, const char* value), {
    const node = Module.marlinspike.elements.get(id);
    if (node) node[UTF8ToString(key)] = UTF8ToString(value);
});
EM_JS(void, js_boolean_property, (int id, const char* key, int value), {
    const node = Module.marlinspike.elements.get(id);
    if (node) node[UTF8ToString(key)] = !!value;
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
EM_JS(void, js_listen, (int element_id, const char* event, int token), {
    const s = Module.marlinspike;
    const el = s.elements.get(element_id);
    const type = UTF8ToString(event);
    const handler = () => Module._marlinspike_dispatch(token, 1);
    el.addEventListener(type, handler);
    s.listeners.set(token, () => el.removeEventListener(type, handler));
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

extern "C" EMSCRIPTEN_KEEPALIVE void marlinspike_dispatch(int token, int state) {
    const auto it = callbacks.find(token);
    if (it != callbacks.end()) {
        auto callback = it->second; // safe if callback unsubscribes itself
        callback(state);
    }
}

namespace marlinspike::dom {
Element Element::query(std::string_view selector) {
    return Element(js_query(std::string(selector).c_str()));
}
Element Element::create(std::string_view tag) {
    return Element(js_create(std::string(tag).c_str()));
}
Element Element::create_text() { return Element(js_create_text()); }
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
    if (handle_) js_release(std::exchange(handle_, 0));
}
bool Element::connected() const { return handle_ && js_connected(handle_); }
void Element::text(std::string_view value) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    js_text(handle_, std::string(value).c_str());
}
void Element::attribute(std::string_view key, std::string_view value) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    js_attribute(handle_, std::string(key).c_str(), std::string(value).c_str());
}
void Element::property(std::string_view key, std::string_view value) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    js_property(handle_, std::string(key).c_str(), std::string(value).c_str());
}
void Element::boolean_property(std::string_view key, bool value) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    js_boolean_property(handle_, std::string(key).c_str(), value ? 1 : 0);
}
void Element::append_to(const Element& parent) const {
    if (!handle_ || !parent.handle_) throw std::logic_error("invalid DOM element handle");
    js_append(handle_, parent.handle_);
}
void Element::remove() const {
    if (handle_) js_remove(handle_);
}
Subscription Element::on(std::string_view event, std::function<void()> callback) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    const int token = add_callback([cb = std::move(callback)](int) { cb(); });
    js_listen(handle_, std::string(event).c_str(), token);
    return Subscription([token] {
        js_unsubscribe(token);
        callbacks.erase(token);
    });
}
Subscription Element::watch_connection(std::function<void(bool)> callback) const {
    if (!handle_) throw std::logic_error("invalid DOM element handle");
    const int token = add_callback([cb = std::move(callback)](int state) { cb(state != 0); });
    js_watch(handle_, token);
    callback(connected());
    return Subscription([token] {
        js_unsubscribe(token);
        callbacks.erase(token);
    });
}
} // namespace marlinspike::dom
