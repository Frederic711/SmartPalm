// SPDX-License-Identifier: BSD-2-Clause-Patent
// Copyright (c) 2026, SmartPalm contributors. See LICENSE and NOTICE.
#ifndef SMARTPALM_MOTION_HPP
#define SMARTPALM_MOTION_HPP

#include "smartpalm.hpp"

namespace smartpalm {

// A separate output type for a formerly suppressed neighbour. Neither anchor
// nor stop is a button edge. Never put this stream into a tap recognizer.
struct Motion {
    enum class Kind : uint8_t { quiet, anchor, move, stop };
    Kind kind;
    int32_t dx, dy;
};

// One instance per unpublished physical contact. The host owns matching,
// hard palm classification and authorization; a slot alone is not a token.
// Supply only real measurements, never a held/predicted coordinate.
class MotionContact {
public:
    constexpr MotionContact(Config config, uint32_t max_gap_ms) noexcept
        : gate_(config), max_gap_ms_(max_gap_ms) {}

    MotionContact(const MotionContact&) = delete;
    MotionContact& operator=(const MotionContact&) = delete;

    [[nodiscard]] bool closed() const noexcept { return closed_; }

    // Physical lift, tracker loss, hard rejection and target revocation all
    // end the same motion-only channel. Nothing is replayed on release.
    [[nodiscard]] Motion finish() noexcept {
        const bool notify = anchored_ && !closed_;
        closed_ = true;
        return {notify ? Kind::stop : Kind::quiet, 0, 0};
    }

    [[nodiscard]] Motion update(uint64_t track, const Sample& sample) noexcept {
        if (closed_) return quiet();
        if (!track || !max_gap_ms_ || max_gap_ms_ > 0x7fffffffu ||
            (track_ && (track != track_ || sample.ms - last_ms_ > max_gap_ms_)))
            return finish();

        // The gate checks hard blocks and surface changes even on the same
        // timestamp. Duplicate scans never contribute a second displacement.
        const Decision decision = gate_.update(sample);
        if (decision == Decision::reject) return finish();
        if (track_ && sample.ms == last_ms_) return quiet();
        track_ = track;
        last_ms_ = sample.ms;
        if (decision == Decision::hold) return quiet();

        if (decision == Decision::start_motion) {
            anchored_ = true;
            last_ = sample.tip;
            return {Kind::anchor, 0, 0};
        }
        const int32_t dx = int32_t(sample.tip.x) - last_.x;
        const int32_t dy = int32_t(sample.tip.y) - last_.y;
        last_ = sample.tip;
        if (!dx && !dy) return quiet();
        return {Kind::move, dx, dy};
    }

private:
    using Kind = Motion::Kind;
    static constexpr Motion quiet() noexcept { return {Kind::quiet, 0, 0}; }

    Candidate gate_;
    uint32_t max_gap_ms_;
    uint32_t last_ms_ = 0;
    uint64_t track_ = 0;
    Point last_{};
    bool anchored_ = false;
    bool closed_ = false;
};

} // namespace smartpalm
#endif
