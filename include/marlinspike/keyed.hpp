#pragma once
#include <algorithm>
#include <cstddef>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace marlinspike {
// Keyed, exclusive child ownership. Entries are stable across reorder.
// Factory creates detached children; update refreshes existing child data;
// place(child, next) positions the child immediately before next, or the end.
// Calls must not recursively reconcile the same collection.
template<class Key, class Child>
class Keyed {
    std::map<Key, std::unique_ptr<Child>> children_;
    std::vector<Key> order_;
public:
    Keyed() = default;
    Keyed(const Keyed&) = delete;
    Keyed& operator=(const Keyed&) = delete;
    std::size_t size() const noexcept { return children_.size(); }

    template<class Range, class KeyOf, class Factory, class Update, class Place>
    void reconcile(const Range& rows, KeyOf key_of, Factory factory,
                   Update update, Place place) {
        std::vector<Key> desired;
        std::set<Key> unique;
        for (const auto& row : rows) {
            Key key = key_of(row);
            if (!unique.insert(key).second)
                throw std::invalid_argument("duplicate key in Marlinspike list");
            desired.push_back(std::move(key));
        }

        // Prepare new children before changing the existing collection.
        std::map<Key, std::unique_ptr<Child>> fresh;
        std::size_t i = 0;
        for (const auto& row : rows) {
            const auto& key = desired[i++];
            if (!children_.contains(key)) {
                auto child = factory(row);
                if (!child) throw std::logic_error("null keyed child");
                fresh.emplace(key, std::move(child));
            }
        }
        children_.merge(fresh);
        // Maintain a consistent owned set even if a subsequent update throws.
        // On retry, unknown ordering forces placement of all desired children.
        auto previous = std::exchange(order_, {});
        std::erase_if(children_, [&](const auto& entry) { return !unique.contains(entry.first); });
        std::erase_if(previous, [&](const auto& key) { return !unique.contains(key); });
        i = 0;
        for (const auto& row : rows) update(*children_.at(desired[i++]), row);

        // Retain a longest increasing subsequence of old positions. Only new
        // children and children outside that subsequence need moving.
        std::map<Key, std::size_t> old_positions;
        for (i = 0; i < previous.size(); ++i) old_positions.emplace(previous[i], i);
        std::vector<std::size_t> tails, tail_indices;
        std::vector<std::size_t> predecessor(desired.size(), desired.size());
        std::vector<bool> retain(desired.size(), false);
        for (i = 0; i < desired.size(); ++i) {
            auto found = old_positions.find(desired[i]);
            if (found == old_positions.end()) continue;
            auto pos = std::lower_bound(tails.begin(), tails.end(), found->second);
            auto length = static_cast<std::size_t>(pos - tails.begin());
            if (length) predecessor[i] = tail_indices[length - 1];
            if (pos == tails.end()) {
                tails.push_back(found->second);
                tail_indices.push_back(i);
            } else {
                *pos = found->second;
                tail_indices[length] = i;
            }
        }
        if (!tail_indices.empty()) {
            for (i = tail_indices.back(); i != desired.size(); i = predecessor[i])
                retain[i] = true;
        }
        Child* next = nullptr;
        for (i = desired.size(); i > 0; --i) {
            auto& child = *children_.at(desired[i - 1]);
            if (!retain[i - 1]) place(child, next);
            next = &child;
        }
        order_ = std::move(desired);
    }
};
} // namespace marlinspike
