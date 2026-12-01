#include <catch2/catch_test_macros.hpp>
#include "marlinspike/update_queue.hpp"
#include <memory>
#include <vector>

using marlinspike::UpdateQueue;

TEST_CASE("DOM updates coalesce by binding into one deferred flush") {
    std::vector<UpdateQueue::Task> turns;
    UpdateQueue queue([&](auto task) { turns.push_back(std::move(task)); });
    std::vector<int> calls;
    queue.enqueue(17, [&] { calls.push_back(1); });
    queue.enqueue(18, [&] { calls.push_back(2); });
    queue.enqueue(17, [&] { calls.push_back(3); });
    REQUIRE(turns.size() == 1);
    REQUIRE(queue.pending() == 2);
    REQUIRE(calls.empty());
    turns.front()();
    REQUIRE(calls == std::vector<int>{3, 2});
    REQUIRE(queue.pending() == 0);
}
TEST_CASE("one microtask per burst, not one per signal write") {
    std::vector<UpdateQueue::Task> turns;
    UpdateQueue queue([&](auto cb) { turns.push_back(std::move(cb)); });
    int count = 0;
    queue.enqueue(1, [&] { ++count; });
    queue.enqueue(1, [&] { ++count; });
    REQUIRE(turns.size() == 1);
    turns[0]();
    queue.enqueue(1, [&] { ++count; });
    REQUIRE(turns.size() == 2);
    turns[1]();
    REQUIRE(count == 2);
}
TEST_CASE("work enqueued during a flush runs on the next turn") {
    std::vector<UpdateQueue::Task> turns;
    UpdateQueue queue([&](auto cb) { turns.push_back(std::move(cb)); });
    std::vector<int> values;
    queue.enqueue(1, [&] {
        values.push_back(1);
        queue.enqueue(2, [&] { values.push_back(2); });
    });
    turns[0]();
    REQUIRE(values == std::vector<int>{1});
    REQUIRE(turns.size() == 2);
    turns[1]();
    REQUIRE(values == std::vector<int>{1, 2});
}
TEST_CASE("pending work is canceled if its owner is destroyed") {
    std::vector<UpdateQueue::Task> turns;
    int writes = 0;
    {
        auto queue = std::make_unique<UpdateQueue>([&](auto cb) { turns.push_back(std::move(cb)); });
        queue->enqueue(1, [&] { ++writes; });
    }
    turns[0]();
    REQUIRE(writes == 0);
}
TEST_CASE("cancelling during flush prevents later writes") {
    std::vector<UpdateQueue::Task> turns;
    auto queue = std::make_unique<UpdateQueue>([&](auto cb) { turns.push_back(std::move(cb)); });
    int writes = 0;
    queue->enqueue(1, [&] { queue.reset(); });
    queue->enqueue(2, [&] { ++writes; });
    turns[0]();
    REQUIRE(writes == 0);
}
