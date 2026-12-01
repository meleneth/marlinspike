#include <catch2/catch_test_macros.hpp>
#include "marlinspike/signal.hpp"
#include <memory>
#include <vector>
using marlinspike::Signal;

TEST_CASE("subscribers receive initial state and subsequent updates") {
    Signal<int> value{3};
    std::vector<int> observed;
    auto sub = value.subscribe([&](int n) { observed.push_back(n); });
    value.set(4);
    REQUIRE(observed == std::vector<int>{3, 4});
}
TEST_CASE("RAII unsubscribe prevents later notifications") {
    Signal<int> value{0};
    int called = 0;
    {
        auto sub = value.subscribe([&](int) { ++called; }, false);
        value.set(1);
    }
    value.set(2);
    REQUIRE(called == 1);
}
TEST_CASE("unsubscribe while dispatching skips disconnected subscriber") {
    Signal<int> value{0};
    std::vector<int> observed;
    marlinspike::Subscription second;
    auto first = value.subscribe([&](int) {
        observed.push_back(1);
        second.reset();
    }, false);
    second = value.subscribe([&](int) { observed.push_back(2); }, false);
    value.set(1);
    REQUIRE(observed == std::vector<int>{1});
}
TEST_CASE("subscription outlives signal safely") {
    marlinspike::Subscription sub;
    {
        auto signal = std::make_unique<Signal<int>>(4);
        sub = signal->subscribe([](int) {});
    }
    REQUIRE_NOTHROW(sub.reset());
}
TEST_CASE("move transfers cleanup ownership") {
    Signal<int> signal{0};
    int called = 0;
    auto first = signal.subscribe([&](int) { ++called; }, false);
    auto second = std::move(first);
    first.reset();
    signal.set(1);
    REQUIRE(called == 1);
    second.reset();
    signal.set(2);
    REQUIRE(called == 1);
}
