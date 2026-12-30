// SPDX-License-Identifier: BSD-2-Clause-Patent
#pragma once
#include <smartpalm/motion.hpp>
#include <stdio.h>
#include <stdlib.h>

#define REQUIRE(x) do { if (!(x)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(EXIT_FAILURE); \
} } while (false)

struct Replay {
    using Kind = smartpalm::Motion::Kind;
    smartpalm::MotionContact contact;
    smartpalm::Candidate tip_only;
    int samples = 0, anchor = 0, moves = 0, tip_only_anchor = 0;

    explicit Replay(smartpalm::Config config) : contact(config, 24), tip_only(config) {}

    void observe(uint64_t track, smartpalm::Sample sample) {
        ++samples;
        const auto m = contact.update(track, sample);
        // Counterfactual on the exact same measurements: remove only the
        // live palm comparison. This branch never feeds the motion channel.
        auto control = sample;
        control.palm = smartpalm::Palm::history();
        if (tip_only.update(control) == smartpalm::Decision::start_motion)
            tip_only_anchor = samples;
        REQUIRE(!contact.closed());
        if (m.kind == Kind::move) {
            REQUIRE(anchor && (m.dx || m.dy));
            ++moves;
        } else {
            REQUIRE(!m.dx && !m.dy);
            if (m.kind == Kind::anchor) {
                REQUIRE(!anchor);
                anchor = samples;
            } else REQUIRE(m.kind == Kind::quiet);
        }
    }

    void check(const char* name, bool swipe, bool moving_tip = true) {
        const auto end = contact.finish();
        printf("%-20s samples=%d tip_only=%d anchor=%d moves=%d stops=%d\n",
               name, samples, tip_only_anchor, anchor, moves, end.kind == Kind::stop);
        REQUIRE(samples == 10);
        REQUIRE(tip_only_anchor == (moving_tip ? 3 : 0));
        REQUIRE(anchor == (swipe ? 3 : 0));
        REQUIRE(moves == (swipe ? 7 : 0));
        REQUIRE(end.kind == (swipe ? Kind::stop : Kind::quiet));
        REQUIRE(contact.finish().kind == Kind::quiet);
    }
};
