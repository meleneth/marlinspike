#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include "marlinspike/signal.hpp"

namespace app {
struct RowData {
    int id;
    std::string label;
    bool operator==(const RowData&) const = default;
};
struct KeyedRow {
    marlinspike::Signal<std::string> label{""};
    marlinspike::Signal<int> clicks{0};
    void update(const RowData& row) { label.set(row.label); }
    void increment() { clicks.set(clicks.get() + 1); }
};
struct KeyedDemo {
    marlinspike::Signal<std::vector<RowData>> rows{{{1,"Row 1"},{2,"Row 2"},{3,"Row 3"}}};
    int next_id = 4;
    void append() {
        auto items = rows.get();
        items.push_back({next_id, "Row " + std::to_string(next_id)});
        ++next_id;
        rows.set(std::move(items));
    }
    void reverse() {
        auto items = rows.get();
        std::reverse(items.begin(), items.end());
        rows.set(std::move(items));
    }
    void remove_first() {
        auto items = rows.get();
        if (!items.empty()) items.erase(items.begin());
        rows.set(std::move(items));
    }
    void clear() { rows.set({}); }
};
}
