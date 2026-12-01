#include <catch2/catch_test_macros.hpp>
#include "marlinspike/computed.hpp"
#include <vector>
#include <stdexcept>
using namespace marlinspike;

TEST_CASE("nested batches publish final value once") {
    Signal<int> value{0};
    std::vector<int> seen;
    auto subscription = value.subscribe([&](int n) { seen.push_back(n); }, false);
    batch([&] {
        value.set(1);
        batch([&] { value.set(2); value.set(3); });
        REQUIRE(seen.empty());
        REQUIRE(value.get() == 3);
    });
    REQUIRE(seen == std::vector<int>{3});
}
TEST_CASE("diamond graph settles once before observers") {
    Signal<int> input{1};
    Computed left([&] { return input.get() * 2; }, input);
    Computed right([&] { return input.get() + 10; }, input);
    int evaluations = 0;
    Computed total([&] { ++evaluations; return left.get() + right.get(); }, left, right);
    std::vector<int> seen;
    auto s = total.subscribe([&](int n) { seen.push_back(n); }, false);
    auto source = input.subscribe([&](int) { REQUIRE(total.get() == 22); }, false);
    batch([&] { input.set(2); input.set(4); });
    REQUIRE(evaluations == 2);
    REQUIRE(seen == std::vector<int>{22});
}
TEST_CASE("mixed depth graph settles before observation") {
    Signal<int> x{1};
    Computed a([&] { return x.get() + 1; }, x);
    Computed b([&] { return a.get() + x.get(); }, a, x);
    int calls = 0;
    auto sub = b.subscribe([&](int v) { ++calls; REQUIRE(v == 11); }, false);
    x.set(5);
    REQUIRE(calls == 1);
}
TEST_CASE("queued disconnect cancels notification") {
    Signal<int> x{0};
    int calls = 0;
    auto sub = x.subscribe([&](int) { ++calls; }, false);
    batch([&] { x.set(1); sub.reset(); });
    REQUIRE(calls == 0);
}
TEST_CASE("destroyed computed cancels pending work") {
    Signal<int> x{0};
    int calls = 0;
    auto derived = std::make_unique<Computed<int>>([&] { ++calls; return x.get(); }, x);
    batch([&] { x.set(1); derived.reset(); });
    REQUIRE(calls == 1);
}
TEST_CASE("exception in batch still settles committed values") {
    Signal<int> x{0};
    int seen = 0;
    auto sub = x.subscribe([&](int n) { seen = n; }, false);
    REQUIRE_THROWS_AS(batch([&] { x.set(3); throw std::runtime_error("stop"); }), std::runtime_error);
    REQUIRE(seen == 3);
    x.set(4);
    REQUIRE(seen == 4);
}
TEST_CASE("reentrant writes are queued instead of recursive") {
    Signal<int> x{0};
    int calls = 0;
    auto sub = x.subscribe([&](int n) { ++calls; if (n < 100) x.set(n + 1); }, false);
    x.set(1);
    REQUIRE(calls == 100);
    REQUIRE(x.get() == 100);
}

#include "marlinspike/app_context.hpp"
#include "marlinspike/watch.hpp"

namespace {
struct CartStore {
    Signal<int> quantity{0};
    Signal<int> price{5};
    Computed<int> total{[this] { return quantity.get() * price.get(); }, quantity, price};
};
struct CartModel {
    CartStore& cart;
    explicit CartModel(AppContext& context) : cart(context.use_store<CartStore>()) {}
};
struct RecursiveStore {
    explicit RecursiveStore(AppContext& context) { context.use_store<RecursiveStore>(); }
};
}
TEST_CASE("typed stores are shared only within an application") {
    AppContext first, second;
    auto a = make_model<CartModel>(first);
    auto b = make_model<CartModel>(first);
    auto c = make_model<CartModel>(second);
    REQUIRE(&a.cart == &b.cart);
    REQUIRE(&a.cart != &c.cart);
    std::vector<int> seen;
    auto sub = watch(a.cart.total, [&](int n) { seen.push_back(n); });
    first.patch<CartStore>([](auto& cart) { cart.quantity.set(3); cart.price.set(7); });
    REQUIRE(b.cart.total.get() == 21);
    REQUIRE(c.cart.total.get() == 0);
    REQUIRE(seen == std::vector<int>{21});
}
TEST_CASE("cyclic store construction fails and can be retried") {
    AppContext context;
    REQUIRE_THROWS_AS(context.use_store<RecursiveStore>(), std::logic_error);
    REQUIRE_THROWS_AS(context.use_store<RecursiveStore>(), std::logic_error);
}
TEST_CASE("effect scope coalesces explicit dependencies and cancels queued effects") {
    Signal<int> a{1}, b{2};
    Computed sum([&] { return a.get() + b.get(); }, a, b);
    std::vector<int> seen;
    EffectScope scope;
    scope.own(watch_effect([&] { seen.push_back(sum.get()); }, a, b, sum));
    batch([&] { a.set(3); b.set(4); });
    REQUIRE(seen == std::vector<int>{3, 7});
    batch([&] { a.set(5); scope.clear(); });
    REQUIRE(seen == std::vector<int>{3, 7});
}

#include "marlinspike/component.hpp"
TEST_CASE("typed props and custom model events propagate and disconnect") {
    Signal<int> parent{3}, child{0};
    Emit<int> update;
    auto prop = bind_prop(child, parent);
    auto model = bind_model(parent, update);
    REQUIRE(child.get() == 3);
    parent.set(4);
    REQUIRE(child.get() == 4);
    update.emit(8);
    REQUIRE(parent.get() == 8);
    REQUIRE(child.get() == 8);
    prop.reset();
    model.reset();
    update.emit(9);
    parent.set(10);
    REQUIRE(child.get() == 8);
}
TEST_CASE("emits tolerate disconnect during delivery") {
    Emit<int> event;
    Subscription later;
    int seen = 0;
    auto first = event.subscribe([&](int n) { seen = n; later.reset(); });
    later = event.subscribe([&](int) { FAIL("disconnected listener invoked"); });
    event.emit(5);
    REQUIRE(seen == 5);
}

#include "marlinspike/composition.hpp"
namespace {
struct Theme { Signal<int> shade{1}; };
struct ThemedModel {
    Theme& theme;
    explicit ThemedModel(ComponentContext& context) : theme(context.inject<Theme>()) {}
};
struct LocalBehavior {
    Signal<int> count{0};
    void increment() { count.set(count.get() + 1); }
};
}
TEST_CASE("provider chains shadow without splitting application stores") {
    auto app = std::make_shared<AppContext>();
    ComponentContext root(app);
    auto& theme = root.provide<Theme>();
    ComponentContext left(app, root.providers()), right(app, root.providers());
    auto& local = left.provide<Theme>();
    ComponentContext nested(app, left.providers());
    REQUIRE(&make_model<ThemedModel>(nested).theme == &local);
    REQUIRE(&make_model<ThemedModel>(right).theme == &theme);
    REQUIRE(&left.use_store<CartStore>() == &right.use_store<CartStore>());
    REQUIRE_THROWS_AS(left.provide<Theme>(), std::logic_error);
    ComponentContext isolated(app);
    REQUIRE(isolated.find<Theme>() == nullptr);
    REQUIRE_THROWS_AS(isolated.inject<Theme>(), std::logic_error);
}
TEST_CASE("provider lifetime is retained by descendants") {
    auto app = std::make_shared<AppContext>();
    auto parent = std::make_unique<ComponentContext>(app);
    parent->provide<Theme>().shade.set(9);
    ComponentContext child(app, parent->providers());
    parent.reset();
    REQUIRE(child.inject<Theme>().shade.get() == 9);
}
TEST_CASE("composition scope owns behavior and effects") {
    CompositionScope scope;
    auto& behavior = scope.use<LocalBehavior>();
    int seen = 0;
    scope.own(watch(behavior.count, [&](int n) { seen = n; }));
    behavior.increment();
    REQUIRE(seen == 1);
    batch([&] { behavior.increment(); scope.clear(); });
    REQUIRE(seen == 1);
}

#include "marlinspike/lifecycle.hpp"
TEST_CASE("optional lifecycle hooks are typed and support native models") {
    struct Scope { int value = 3; } scope;
    struct Model {
        int value = 0;
        void on_mounted(Scope& s) { value = s.value; }
        void on_unmounting() noexcept { value = 0; }
    } model;
    notify_mounted(model, scope);
    REQUIRE(model.value == 3);
    notify_unmounting(model);
    REQUIRE(model.value == 0);
    struct Plain {} plain;
    notify_mounted(plain, scope);
    notify_unmounting(plain);
}

TEST_CASE("store plugins initialize once in registration order and remain application local") {
    AppContext first, second;
    int calls = 0;
    int seen = 0;
    first.use_store_plugin<CartStore>([&](CartStore& cart, EffectScope&) {
        ++calls;
        cart.price.set(7);
    });
    first.use_store_plugin<CartStore>([&](CartStore& cart, EffectScope& scope) {
        ++calls;
        REQUIRE(cart.price.get() == 7);
        scope.own(watch(cart.total, [&](int n) { seen = n; }));
    });
    auto& cart = first.use_store<CartStore>();
    REQUIRE(&cart == &first.use_store<CartStore>());
    REQUIRE(calls == 2);
    first.patch<CartStore>([](auto& s) { s.quantity.set(3); });
    REQUIRE(seen == 21);
    REQUIRE(second.use_store<CartStore>().price.get() == 5);
    REQUIRE_THROWS_AS(first.use_store_plugin<CartStore>([](auto&, auto&) {}), std::logic_error);
}
TEST_CASE("failed store plugin construction can be retried") {
    AppContext context;
    int attempts = 0;
    context.use_store_plugin<CartStore>([&](CartStore&, EffectScope&) {
        if (++attempts == 1) throw std::runtime_error("plugin failed");
    });
    REQUIRE_THROWS_AS(context.use_store<CartStore>(), std::runtime_error);
    REQUIRE(context.use_store<CartStore>().price.get() == 5);
    REQUIRE(attempts == 2);
}

TEST_CASE("named store actions preserve results and report nested execution") {
    AppContext context;
    std::vector<std::pair<std::string, ActionPhase>> events;
    auto observer = context.on_action([&](const ActionEvent& event) {
        REQUIRE(event.store_type == std::type_index(typeid(CartStore)));
        events.emplace_back(std::string(event.name), event.phase);
    });
    auto result = context.action<CartStore>("outer", [&](CartStore& cart, int quantity) {
        context.action<CartStore>("inner", [&](CartStore& s) { s.quantity.set(quantity); });
        return std::make_unique<int>(cart.total.get());
    }, 3);
    REQUIRE(*result == 15);
    REQUIRE(events.size() == 4);
    REQUIRE(events[0] == std::pair{std::string("outer"), ActionPhase::before});
    REQUIRE(events[1] == std::pair{std::string("inner"), ActionPhase::before});
    REQUIRE(events[2] == std::pair{std::string("inner"), ActionPhase::after});
    REQUIRE(events[3] == std::pair{std::string("outer"), ActionPhase::after});
    auto& ref = context.action<CartStore>("reference", [](CartStore& cart) -> Signal<int>& {
        return cart.quantity;
    });
    REQUIRE(&ref == &context.use_store<CartStore>().quantity);
}
TEST_CASE("failed actions preserve exceptions and isolate instrumentation failures") {
    AppContext context;
    std::vector<ActionPhase> phases;
    std::exception_ptr error;
    auto broken = context.on_action([](const ActionEvent&) { throw std::logic_error("observer"); });
    auto observer = context.on_action([&](const ActionEvent& e) {
        phases.push_back(e.phase);
        error = e.error;
    });
    REQUIRE_THROWS_AS(context.action<CartStore>("fail", [](CartStore&) {
        throw std::runtime_error("action");
    }), std::runtime_error);
    REQUIRE(phases == std::vector<ActionPhase>{ActionPhase::before, ActionPhase::failed});
    REQUIRE(error != nullptr);
    REQUIRE_THROWS_AS(std::rethrow_exception(error), std::runtime_error);
    observer.reset();
    context.action<CartStore>("ignored", [](CartStore&) {});
    REQUIRE(phases.size() == 2);
}
TEST_CASE("action observers can disconnect during notification") {
    AppContext context;
    Subscription later;
    int calls = 0;
    auto first = context.on_action([&](const ActionEvent&) { later.reset(); });
    later = context.on_action([&](const ActionEvent&) { ++calls; });
    context.action<CartStore>("test", [](CartStore&) {});
    REQUIRE(calls == 0);
}
