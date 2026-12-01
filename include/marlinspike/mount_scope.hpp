#pragma once
#include <vector>
#include "marlinspike/dom.hpp"
#include "marlinspike/ownership.hpp"
#include "marlinspike/update_queue.hpp"
#include "marlinspike/dom_scheduler.hpp"

namespace marlinspike::dom {
// Unsubscribe, destroy children, remove the root, then release DOM handles.
class MountScope {
public:
    std::vector<Element> nodes;
    std::vector<Subscription> subscriptions;
    OwnedChildren children;
    UpdateQueue updates{post_microtask};
    explicit MountScope(bool multiple_roots = false) : multiple_roots_(multiple_roots) {}
    MountScope(const MountScope&) = delete;
    MountScope& operator=(const MountScope&) = delete;
    ~MountScope() {
        subscriptions.clear();
        updates.cancel();
        children.clear();
        if (multiple_roots_) {
            for (auto& node : nodes) node.remove();
        } else if (!nodes.empty()) nodes.front().remove();
    }
private:
    bool multiple_roots_;
};
} // namespace marlinspike::dom
