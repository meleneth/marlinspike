#pragma once
#include <vector>
#include "marlinspike/dom.hpp"
#include "marlinspike/ownership.hpp"

namespace marlinspike::dom {
// Unsubscribe, destroy children, remove the root, then release DOM handles.
class MountScope {
public:
    std::vector<Element> nodes;
    std::vector<Subscription> subscriptions;
    OwnedChildren children;
    MountScope() = default;
    MountScope(const MountScope&) = delete;
    MountScope& operator=(const MountScope&) = delete;
    ~MountScope() {
        subscriptions.clear();
        children.clear();
        if (!nodes.empty()) nodes.front().remove();
    }
};
} // namespace marlinspike::dom
