#pragma once
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include "marlinspike/keyed.hpp"
#include "marlinspike/composition.hpp"
#include "marlinspike/dom.hpp"

namespace marlinspike::dom {
// Row views expose model().update(row), mount(parent), and root().
// The factory mounts in a detached container; only the real root is moved.
template<class View, class Range, class KeyOf>
class KeyedView {
    using Row = typename Range::value_type;
    using Key = std::remove_cvref_t<std::invoke_result_t<KeyOf&, const Row&>>;
    std::shared_ptr<AppContext> context_;
    std::shared_ptr<ProviderScope> providers_;
    Keyed<Key, View> children_;
public:
    explicit KeyedView(std::shared_ptr<AppContext> context = std::make_shared<AppContext>(),
                       std::shared_ptr<ProviderScope> providers = {})
        : context_(std::move(context)), providers_(std::move(providers)) {}
    void reconcile(const Range& rows, KeyOf key_of, const Element& anchor) {
        children_.reconcile(rows, key_of,
            [this](const Row& row) {
                auto child = std::make_unique<View>(context_, providers_);
                child->model().update(row);
                auto detached = Element::create("div");
                child->mount(detached);
                return child;
            },
            [](View& child, const Row& row) { child.model().update(row); },
            [&](View& child, const View* next) {
                child.root().insert_before(next ? next->root() : anchor);
            });
    }
};
} // namespace marlinspike::dom
