#include <catch2/catch_test_macros.hpp>
#include "marlinspike/keyed.hpp"
#include <algorithm>
#include <memory>
#include <vector>

namespace {
struct Row { int id; int value; };
struct Child {
    int id, value;
    std::vector<Child*>& dom;
    ~Child() { std::erase(dom, this); }
};
struct Harness {
    std::vector<Child*> dom;
    marlinspike::Keyed<int, Child> list;
    int creates = 0, moves = 0;
    void set(const std::vector<Row>& rows) {
        list.reconcile(rows, [](const Row& row) { return row.id; },
            [&](const Row& row) {
                ++creates;
                return std::unique_ptr<Child>(new Child{row.id, row.value, dom});
            },
            [](Child& child, const Row& row) { child.value = row.value; },
            [&](Child& child, Child* next) {
                ++moves;
                std::erase(dom, &child);
                dom.insert(std::find(dom.begin(), dom.end(), next), &child);
            });
    }
    std::vector<int> ids() const {
        std::vector<int> result;
        for (auto* child : dom) result.push_back(child->id);
        return result;
    }
};
}
TEST_CASE("keyed updates preserve identity and avoid unnecessary moves") {
    Harness h;
    h.set({{1,10},{2,20},{3,30},{4,40}});
    auto* original = h.dom[1];
    h.moves = 0;
    h.set({{1,10},{2,99},{3,30},{4,40}});
    REQUIRE(h.moves == 0);
    REQUIRE(h.creates == 4);
    REQUIRE(h.dom[1] == original);
    REQUIRE(original->value == 99);
    h.set({{1,10},{3,30},{4,40},{2,99}});
    REQUIRE(h.ids() == std::vector<int>{1,3,4,2});
    REQUIRE(h.moves == 1);
    REQUIRE(h.dom.back() == original);
}
TEST_CASE("keyed insert delete and clear release removed children") {
    Harness h;
    h.set({{1,0},{2,0},{3,0}});
    auto* survivor = h.dom[1];
    h.moves = 0;
    h.set({{4,0},{2,1},{5,0}});
    REQUIRE(h.ids() == std::vector<int>{4,2,5});
    REQUIRE(h.dom[1] == survivor);
    REQUIRE(h.creates == 5);
    REQUIRE(h.moves == 2);
    h.set({});
    REQUIRE(h.dom.empty());
    REQUIRE(h.list.size() == 0);
}
TEST_CASE("duplicate keys fail before mutating the current list") {
    Harness h;
    h.set({{1,0},{2,0}});
    REQUIRE_THROWS_AS(h.set({{1,9},{1,10}}), std::invalid_argument);
    REQUIRE(h.ids() == std::vector<int>{1,2});
    REQUIRE(h.dom.front()->value == 0);
}
TEST_CASE("large keyed workload keeps existing children") {
    Harness h;
    std::vector<Row> rows;
    for (int i = 0; i < 1000; ++i) rows.push_back({i, i});
    h.set(rows);
    h.moves = 0;
    std::swap(rows[1], rows[998]);
    h.set(rows);
    REQUIRE(h.creates == 1000);
    REQUIRE(h.moves == 2);
    REQUIRE(h.dom[1]->id == 998);
    REQUIRE(h.dom[998]->id == 1);
}
