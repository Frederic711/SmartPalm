// SPDX-License-Identifier: BSD-2-Clause-Patent
#include "replay.hpp"
extern "C" {
#include "NvtTouchCore.h"
}

using namespace smartpalm;

// This fixture has one continuous palm and one tip. The public nvt_contact
// array omits palms. Estimate the large basin's centre from the pinned core's
// scratch labels, not from the expected trajectory or a second reported tip.
// Scratch is NOT a public interface. A port needs its own reference tracker.
static Palm reference(const nvt_touch_core& core) {
    struct Basin { int area, x, y; } basins[2]{};
    for (int i = 0; i < NVT_NODES; ++i) {
        const int id = core.label[i];
        if (id < 0) continue;
        REQUIRE(id < 2);
        auto& b = basins[id];
        ++b.area;
        b.x += nvt_touch_column_center(i % NVT_COLUMNS);
        b.y += nvt_touch_row_center(i / NVT_COLUMNS);
    }
    Palm p = Palm::unresolved();
    for (const auto& b : basins) {
        if (b.area < NVT_PALM_MIN_NODES) continue;
        REQUIRE(p.kind == Reference::unresolved);
        p = Palm::tracked(1, {uint16_t(b.x * NVT_SUPER_RESOLUTION / b.area),
                              uint16_t(b.y * NVT_SUPER_RESOLUTION / b.area)});
    }
    return p;
}

static void blob(int16_t* frame, int row, int col, int radius) {
    for (int y = -radius; y <= radius; ++y)
        for (int x = -radius; x <= radius; ++x)
            frame[(row+y)*NVT_COLUMNS + col+x] += int16_t(900 - 20*(x*x + y*y));
}

static void run(bool grip) {
    static nvt_touch_core core;
    nvt_touch_reset(&core);
    int16_t frame[NVT_NODES]{};
    nvt_contact out[NVT_SLOTS]{};
    REQUIRE(nvt_touch_process(&core, frame, 2, out, NVT_SLOTS) == -1);
    Replay replay({400, 3, 250}); // tenths of a pixel, illustrative only
    for (int i = -1; i < 10; ++i) {
        for (auto& node : frame) node = 0;
        const int shift = i < 0 ? 0 : i;
        blob(frame, 25, 21 + (grip ? shift : 0), 4);
        blob(frame, 17, 21 + shift, 1);
        int n = nvt_touch_process(&core, frame, 4, out, NVT_SLOTS);
        if (i < 0) { REQUIRE(n == 0); continue; } // onset, before visible age
        REQUIRE(n == 1);
        const auto& t = out[0];
        REQUIRE(t.tracking_id > 0 && t.weight > 0); // exclude held coordinates
        const auto palm = reference(core);
        REQUIRE(palm.kind == Reference::tracked);
        const auto quality = t.area >= NVT_MIN_ONSET_AREA && t.area <= 12 &&
                             t.peak >= NVT_DOWN_THRESHOLD ? Quality::tip : Quality::uncertain;
        // One uninterrupted lifetime per run; never carry IDs across runs.
        replay.observe(uint64_t(t.tracking_id), {uint32_t(i * 8), {uint16_t(t.x), uint16_t(t.y)},
                                                palm, quality, 1});
    }
    replay.check(grip ? "Novatek grip" : "Novatek independent", !grip);
}

int main() {
    run(false);
    run(true);
}
