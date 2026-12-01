#pragma once
#ifndef __EMSCRIPTEN__
#error "marlinspike/dom.hpp requires an Emscripten browser target"
#endif
#include <functional>
#include <string_view>
#include <string>
#include "marlinspike/subscription.hpp"

namespace marlinspike::dom {
struct EventOptions { bool prevent = false; bool stop = false; bool once = false; bool capture = false; };
// Move-only handle to a JavaScript DOM object, not a raw C++ pointer.
// Removal from the document does not invalidate a handle.
class Element {
public:
    static Element query(std::string_view selector);
    static Element create(std::string_view tag);
    static Element create_text();
    static Element create_comment();
    Element() = default;
    Element(const Element&) = delete;
    Element& operator=(const Element&) = delete;
    Element(Element&& other) noexcept;
    Element& operator=(Element&& other) noexcept;
    ~Element();

    explicit operator bool() const noexcept { return handle_ != 0; }
    bool connected() const;
    Element retain() const;
    void focus() const;
    void blur() const;
    void text(std::string_view value) const;
    void attribute(std::string_view key, std::string_view value) const;
    void property(std::string_view key, std::string_view value) const;
    void boolean_property(std::string_view key, bool value) const;
    std::string string_property(std::string_view key) const;
    bool boolean_property(std::string_view key) const;
    void append_to(const Element& parent) const;
    void insert_before(const Element& anchor) const;
    // Move into a detached container for mounting, or into the real parent.
    // The existing handle and element identity are preserved.
    void remove() const;
    // Callback receives new connectivity state. Initial state delivered immediately.
    Subscription watch_connection(std::function<void(bool)> callback) const;
    // Listeners are removed in the returned Subscription destructor.
    Subscription on(std::string_view event, std::function<void()> callback, EventOptions options = {}) const;
private:
    explicit Element(int handle) : handle_(handle) {}
    void release() noexcept;
    int handle_ = 0;
};
} // namespace marlinspike::dom
