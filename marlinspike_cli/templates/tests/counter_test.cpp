#include <catch2/catch_test_macros.hpp>
#include "../src/counter.hpp"
#include <vector>

TEST_CASE("counter starts at zero and reset is disabled") {
    app::Counter counter;
    REQUIRE(counter.value.get() == 0);
    REQUIRE(counter.reset_disabled.get());
    REQUIRE(counter.show_hint.get());
}

TEST_CASE("increment and reset publish observable changes") {
    app::Counter counter;
    std::vector<int> values;
    auto subscription = counter.value.subscribe([&](int n) { values.push_back(n); });
    counter.increment();
    REQUIRE_FALSE(counter.reset_disabled.get());
    counter.increment();
    counter.reset();
    REQUIRE(counter.reset_disabled.get());
    REQUIRE(values == std::vector<int>{0, 1, 2, 0});
}

TEST_CASE("hint visibility toggles reactively") {
    app::Counter counter;
    std::vector<bool> values;
    auto subscription = counter.show_hint.subscribe([&](bool shown) { values.push_back(shown); });
    counter.toggle_hint();
    counter.toggle_hint();
    REQUIRE(values == std::vector<bool>{true, false, true});
}

TEST_CASE("unsubscribing ends notifications") {
    app::Counter counter;
    int notifications = 0;
    {
        auto subscription = counter.value.subscribe([&](int) { ++notifications; }, false);
        counter.increment();
    }
    counter.increment();
    REQUIRE(notifications == 1);
}
