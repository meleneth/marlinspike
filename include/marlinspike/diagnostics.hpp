#pragma once
#include <cstdint>

namespace marlinspike::diagnostics {
struct Counters {
    std::uint64_t computed_evaluations{}, signal_sets{}, signal_notifications{}, subscriptions_created{},
        subscriptions_removed{}, dom_nodes_created{}, dom_text_writes{},
        dom_attribute_writes{}, dom_property_writes{}, dom_appends{},
        dom_removes{}, dom_handles_acquired{}, dom_handles_released{},
        dom_listeners_created{}, dom_listeners_removed{}, dom_dispatches{},
        dom_flush_scheduled{}, dom_flushes{}, dom_invalidations_coalesced{};
};

#ifdef MARLINSPIKE_DIAGNOSTICS
inline thread_local Counters counters{};
inline void record(std::uint64_t Counters::* field) noexcept { ++(counters.*field); }
inline Counters snapshot() noexcept { return counters; }
inline void reset() noexcept { counters = {}; }
#else
inline void record(std::uint64_t Counters::*) noexcept {}
inline Counters snapshot() noexcept { return {}; }
inline void reset() noexcept {}
#endif
} // namespace marlinspike::diagnostics
