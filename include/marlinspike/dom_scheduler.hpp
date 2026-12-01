#pragma once
#include <functional>

namespace marlinspike::dom {
// Schedule the callback at a browser microtask checkpoint.
// The callback must not hold dangling references to destroyed components.
void post_microtask(std::function<void()> callback);
} // namespace marlinspike::dom
