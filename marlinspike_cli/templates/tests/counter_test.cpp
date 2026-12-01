#include <catch2/catch_test_macros.hpp>
#include "../src/counter.hpp"
#include <vector>

TEST_CASE("counter starts at zero") {
    app::Counter counter;
    REQUIRE(counter.value.get() == 0);
}

TEST_CASE("increment and reset publish observable changes") {
    app::Counter counter;
    std::vector<int> values;
    auto subscription = counter.value.subscribe([&](int n) { values.push_back(n); });
    counter.increment();
    counter.increment();
    counter.reset();
    REQUIRE(values == std::vector<int>{0, 1, 2, 0});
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
