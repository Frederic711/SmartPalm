// SPDX-License-Identifier: BSD-2-Clause-Patent
#include <smartpalm/motion.hpp>
#include <stdio.h>
#include <stdlib.h>

using namespace smartpalm;
using K = Motion::Kind;

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); return EXIT_FAILURE; \
} } while (false)

constexpr Config profile{40, 3, 250};

static Sample scan(uint32_t i, uint16_t palm_x = 300) {
    return {8 * i, {uint16_t(100 + 24 * i), 120}, Palm::tracked(9, {palm_x, 90}),
            Quality::tip, 17};
}

int main() {
    // Same tip in both streams. Only the reference palm moves in the second.
    MotionContact swipe(profile, 24), grip(profile, 24);
    for (uint16_t i = 0; i < 4; ++i) {
        const auto a = swipe.update(1, scan(i));
        CHECK(a.kind == (i < 2 ? K::quiet : i == 2 ? K::anchor : K::move));
        CHECK(a.dx == (i == 3 ? 24 : 0) && a.dy == 0);
        CHECK(grip.update(2, scan(i, uint16_t(300 + 24 * i))).kind == K::quiet);
    }
    CHECK(grip.finish().kind == K::quiet);
    auto duplicate = scan(3);
    duplicate.tip.x = 500;
    CHECK(swipe.update(1, duplicate).kind == K::quiet);
    auto turn = scan(4);
    turn.tip = {160, 100};
    turn.quality = Quality::uncertain; // shape alone does not revoke a measured tip
    const auto delta = swipe.update(1, turn);
    CHECK(delta.kind == K::move && delta.dx == -12 && delta.dy == -20);
    CHECK(swipe.finish().kind == K::stop);
    CHECK(swipe.finish().kind == K::quiet && swipe.closed());
    CHECK(swipe.update(1, scan(5)).kind == K::quiet);

    // A slot replacement, orientation change, stale scan or real palm can
    // end a stream, never resume it or manufacture a click on release.
    for (int reason = 0; reason < 4; ++reason) {
        MotionContact c(profile, 24);
        CHECK(c.update(1, scan(0)).kind == K::quiet);
        CHECK(c.update(1, scan(1)).kind == K::quiet);
        CHECK(c.update(1, scan(2)).kind == K::anchor);
        auto s = scan(3);
        if (reason == 1) { s.surface++; s.ms = 16; }
        if (reason == 2) s.ms = 41;
        if (reason == 3) s.quality = Quality::blocked;
        CHECK(c.update(reason == 0 ? 2 : 1, s).kind == K::stop);
        CHECK(c.closed() && c.finish().kind == K::quiet);
        CHECK(c.update(1, scan(6)).kind == K::quiet);
    }
    MotionContact pending(profile, 24);
    CHECK(pending.update(1, scan(0)).kind == K::quiet);
    CHECK(pending.update(1, scan(4)).kind == K::quiet && pending.closed());
    return EXIT_SUCCESS;
}
