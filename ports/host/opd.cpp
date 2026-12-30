// SPDX-License-Identifier: BSD-2-Clause-Patent
// Host observer only. Use the upstream matrix generator and real HBP tracker;
// do not change their decisions or send the resulting motion anywhere.
#include "replay.hpp"
#include <smartpalm/opd2515.hpp>
#define main unused_opd_benchmark_main
#include "touch_eval_bench.cpp"
#undef main

enum class Case { swipe, grip, rest, history };

static void run(Case which, const char* name) {
    using namespace smartpalm;
    NewPipeline pipeline;
    pipeline.init(0);
    auto& hbp = pipeline.hbp;
    Replay replay(smartpalm::opd2515::config);
    const bool history = which == Case::history;
    int last_peak = 0;

    // Prime a palm. For history only, lift it for one empty scan first.
    for (int i = history ? -2 : -1; i < 10; ++i) {
        SimMatrix frame;
        frame.clear();
        const int dx = i < 0 || which == Case::rest ? 0 : -28 * i;
        if (!history || i == -2)
            frame.addBlobPx(1320 + (which == Case::grip ? dx : 0), 1850, 250, 32, 38);
        if (i >= 0) frame.addBlobPx(1120 + dx, 1680, 195, 9, 9);
        const uint32_t ms = 1000 + i * 8;
        hbpApplyMaskedCmr(hbp, frame.delta, kRows, kCols);
        processHbpFrame(hbp, frame.delta, kRows, kCols, ms, pipeline.lastOut);
        REQUIRE(pipeline.lastOut.count == 0); // the unmodified port withheld it
        if (i < 0) continue;

        // Read current physical evidence, not the latched satellite role.
        int tip = -1;
        Palm reference = history ? Palm::history() : Palm::unresolved();
        for (uint32_t b = 0; b < hbp.blobCount; ++b) {
            const auto& blob = hbp.blobs[b];
            const int slot = hbp.blobToSlot[b];
            REQUIRE(slot >= 0 && slot < int(kHbpInternalSlots));
            const auto& t = hbp.slots[slot];
            REQUIRE(t.active && t.hidSlot < 0 && !t.everCancelled);
            if (blob.isPalm) {
                REQUIRE(reference.kind == Reference::unresolved);
                // Short fixture: down time and slot uniquely identify this palm.
                reference = Palm::tracked((t.downMs << 8) | uint32_t(slot),
                                          {uint16_t(blob.px), uint16_t(blob.py)});
            } else {
                REQUIRE(tip < 0);
                if (i == 0) REQUIRE(t.role == kRolePalmSatellite);
                tip = int(b);
            }
        }
        REQUIRE(tip >= 0 && reference.kind != Reference::unresolved);
        const auto& b = hbp.blobs[tip];
        const int slot = hbp.blobToSlot[tip];
        const auto& t = hbp.slots[slot];
        const bool unstable = last_peak && abs(b.peakVal - last_peak) * 100 >= last_peak * 35;
        last_peak = b.peakVal;
        const auto quality = smartpalm::opd2515::quality({
            b.areaTaxels, b.minor01Mm, b.aspectQ8, b.density, hbp.cfg.thresh,
            t.stableFrames >= 2, unstable, b.isPalm});
        const uint64_t track = (uint64_t(t.downMs) << 32) | uint32_t(slot);
        replay.observe(track, {ms, {uint16_t(b.px), uint16_t(b.py)}, reference, quality, 1});
    }
    replay.check(name, which == Case::swipe || history, which != Case::rest);
}

int main() {
    run(Case::swipe, "OPD independent");
    run(Case::grip, "OPD grip");
    run(Case::rest, "OPD rest");
    run(Case::history, "OPD recent palm");
}
