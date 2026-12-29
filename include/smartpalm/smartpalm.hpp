// SPDX-License-Identifier: BSD-2-Clause-Patent
// Copyright (c) 2026, SmartPalm contributors. See LICENSE and NOTICE.
#ifndef SMARTPALM_SMARTPALM_HPP
#define SMARTPALM_SMARTPALM_HPP

#include <stdint.h>

namespace smartpalm {

// Positions must use the same isotropic units for every tracked contact.
// Widen before subtraction; even (65535,65535) fits the squared-distance math.
struct Point {
    uint16_t x, y;
};

struct Config {
    uint16_t min_travel;
    uint8_t min_samples;
    uint32_t max_pending_ms;
};

enum class Quality : uint8_t { uncertain, tip, blocked };
enum class Reference : uint8_t { history, tracked, unresolved };

struct Palm {
    Reference kind;
    uint32_t track; // identity *with generation*, not a recyclable slot number
    Point position;

    static constexpr Palm history() noexcept {
        return {Reference::history, 0, {}};
    }
    static constexpr Palm tracked(uint32_t id, Point p) noexcept {
        return {Reference::tracked, id, p};
    }
    static constexpr Palm unresolved() noexcept {
        return {Reference::unresolved, 0, {}};
    }
};

struct Sample {
    uint32_t ms;
    Point tip;
    Palm palm;
    Quality quality;
    uint64_t surface; // stable routing token, including orientation; zero forbids delivery
};

enum class Decision : uint8_t { hold, start_motion, motion, reject };

namespace detail {
constexpr uint64_t distance2(Point a, Point b) noexcept {
    const int64_t dx = int64_t(a.x) - b.x;
    const int64_t dy = int64_t(a.y) - b.y;
    return uint64_t(dx * dx + dy * dy);
}
} // namespace detail

// One candidate per physical contact, created only for an unpublished,
// ambiguous neighbour. This class never emits pointer, click or key events.
class Candidate {
public:
    explicit constexpr Candidate(Config config) noexcept : config_(config) {}

    // Only reset after the physical contact ends, never on a change of focus.
    void reset() noexcept { *this = Candidate(config_); }
    Decision cancel() noexcept {
        state_ = Decision::reject;
        return state_;
    }

    [[nodiscard]] Decision update(const Sample& sample) noexcept {
        if (state_ == Decision::reject || sample.quality == Quality::blocked ||
            sample.surface == 0 || config_.min_samples < 2 || config_.min_travel == 0 ||
            config_.max_pending_ms == 0 || config_.max_pending_ms > 0x7fffffffu)
            return cancel();

        if (surface_ == 0) {
            surface_ = sample.surface;
            start_ = sample.ms;
            last_ = sample.ms;
        }
        // Unsigned subtraction also handles a single millisecond-counter wrap.
        const uint32_t step = sample.ms - last_;
        if (surface_ != sample.surface || step > 0x7fffffffu) return cancel();
        last_ = sample.ms;
        if (state_ == Decision::motion) return Decision::motion;
        if (sample.ms - start_ > config_.max_pending_ms) return cancel();

        if (sample.quality != Quality::tip ||
            (sample.palm.kind != Reference::tracked && sample.palm.kind != Reference::history)) {
            good_ = 0;
            return Decision::hold;
        }

        // Anchor at the first clear sample. Never accumulate noisy path length
        // or compare an old palm position with a replacement palm.
        if (!good_ || sample.palm.kind != palm_.kind ||
            (palm_.kind == Reference::tracked && sample.palm.track != palm_.track)) {
            origin_ = sample.tip;
            palm_ = sample.palm;
            good_ = 1;
            return Decision::hold;
        }
        if (!step) return Decision::hold; // duplicate timestamps do not create evidence
        if (good_ < config_.min_samples) ++good_;
        if (good_ < config_.min_samples) return Decision::hold;
        const uint64_t d2 = detail::distance2(origin_, sample.tip);
        if (d2 < uint64_t(config_.min_travel) * config_.min_travel) return Decision::hold;
        if (palm_.kind == Reference::tracked &&
            4u * detail::distance2(palm_.position, sample.palm.position) >= d2)
            return Decision::hold;

        // Starting a stroke is a one-shot transition, not permission to tap.
        state_ = Decision::motion;
        return Decision::start_motion;
    }

private:
    Config config_;
    Decision state_ = Decision::hold;
    uint8_t good_ = 0;
    Point origin_{};
    Palm palm_ = Palm::history();
    uint64_t surface_ = 0;
    uint32_t start_ = 0;
    uint32_t last_ = 0;
};

// Optional post-delivery policy for a trackpad. The host still owns contact
// matching, deliberate cancellation, normal lift and all event generation.
// Never construct this for a prediction, a suppressed down or a palm.
class RoutedStroke {
public:
    enum class Origin : uint8_t { ordinary, recovered };
    enum class Action : uint8_t { keep, motion_only, cancel, silent };

    // Both tokens must be nonzero and include a generation. A reusable HID
    // slot or a rectangle alone is not an identity. Discard on physical lift.
    constexpr RoutedStroke(uint64_t track, uint64_t surface, Origin origin) noexcept
        : track_(track), surface_(surface), origin_(origin) {}

    // Shape is deliberately not an input. Crossing an edge is not a new
    // target while the router still owns the original contact.
    [[nodiscard]] Action follow(uint64_t track, uint64_t surface) noexcept {
        if (!track_ || !surface_) return Action::silent;
        if (track != track_ || surface != surface_) return cancel();
        return origin_ == Origin::ordinary ? Action::keep : Action::motion_only;
    }

    // Cancel the old owner exactly once, never the replacement contact.
    [[nodiscard]] Action cancel() noexcept {
        if (!track_ || !surface_) return Action::silent;
        track_ = 0;
        return Action::cancel;
    }

private:
    uint64_t track_;
    uint64_t surface_;
    Origin origin_;
};

} // namespace smartpalm
#endif
