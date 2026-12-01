#include <catch2/catch_test_macros.hpp>
#include "marlinspike/ownership.hpp"
#include "marlinspike/signal.hpp"
#include <stdexcept>
#include <vector>
using namespace marlinspike;

namespace {
struct Tracked {
    int& live;
    Subscription subscription;
    Tracked(int& count, Signal<int>& source, int& calls)
        : live(count), subscription(source.subscribe([&calls](int) { ++calls; }, false)) { ++live; }
    ~Tracked() { --live; }
};
}

TEST_CASE("conditional ownership preserves active objects and destroys hidden objects") {
    Signal<int> source{0};
    int live = 0, calls = 0, builds = 0;
    Conditional<Tracked> branch;
    auto factory = [&] { ++builds; return std::make_unique<Tracked>(live, source, calls); };
    branch.update(false, factory);
    REQUIRE(builds == 0);
    branch.update(true, factory);
    branch.update(true, factory);
    REQUIRE(live == 1);
    REQUIRE(builds == 1);
    source.set(1);
    branch.update(false, factory);
    source.set(2);
    REQUIRE(live == 0);
    REQUIRE(calls == 1);
    branch.update(true, factory);
    REQUIRE(builds == 2);
    source.set(3);
    REQUIRE(calls == 2);
}

TEST_CASE("owned subtree releases a thousand subscriptions") {
    Signal<int> source{0};
    int live = 0, calls = 0;
    OwnedChildren children;
    for (int i = 0; i < 1000; ++i) children.emplace<Tracked>(live, source, calls);
    REQUIRE(live == 1000);
    source.set(1);
    REQUIRE(calls == 1000);
    children.clear();
    REQUIRE(live == 0);
    source.set(2);
    REQUIRE(calls == 1000);
}

TEST_CASE("failed conditional construction remains retryable") {
    Conditional<int> branch;
    REQUIRE_THROWS_AS(branch.update(true, []() -> std::unique_ptr<int> {
        throw std::runtime_error("mount failed");
    }), std::runtime_error);
    REQUIRE_FALSE(branch.mounted());
    branch.update(true, [] { return std::make_unique<int>(42); });
    REQUIRE(branch.mounted());
}
