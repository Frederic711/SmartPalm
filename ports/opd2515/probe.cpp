// SPDX-License-Identifier: BSD-2-Clause-Patent
// Standalone, synthetic host probe. Use the selected tree's simulator and HBP.
// No device access. The corner control uses the geometry from OPD2515 PR #397.
#define main opd_bench_main
#include "touch_eval_bench.cpp"
#undef main

// PROTOTYPE=0: stock board HBP. 21 and 22: custom builds' region path.
#ifndef PROTOTYPE
#define PROTOTYPE 0
#endif
#if PROTOTYPE != 0 && PROTOTYPE != 21 && PROTOTYPE != 22
#error "Select 0, 21 or 22"
#endif

#if PROTOTYPE == 0
static void corner(bool right, bool history) {
    NewPipeline p;
    p.init(0);
    int32_t x[5]{}, y[5]{}, id[5]{};
    SimMatrix sm;
    unsigned kept = 0;
    sm.clear();
    if (history) sm.addBlobPx(right ? 1320 : 320, 2100, 250, 32, 38);
    p.step(sm, 1000, x, y, id);
    sm.clear();
    p.step(sm, 1008, x, y, id);
    for (int i = 0; i < 5; i++) {
        sm.clear();
        sm.addBlobPx(right ? 1646 : 32, 2465, 255, 9, 9);
        kept += p.step(sm, 1016 + 8 * i, x, y, id) == 1;
    }
    sm.clear();
    p.step(sm, 1060, x, y, id);
    printf("corner=%s history=%d visible=%u/5 completedClicks=%u\n",
           right ? "right" : "left", int(history), kept, p.obs.completedClicks);
}
#else
namespace region = opd2515_region;
#endif

// One simulated contact turns at a fixed location. Only its diameter changes.
// Count reported samples, NOT elapsed time, physical clicks or display refreshes.
static bool turn(bool wide) {
    NewPipeline p;
    p.init(0);
#if PROTOTYPE
    region::Router pad{};
    region::Lease lease = {{{830,1100,1440,1920},region::active,0,14,0},3200,1,4};
    region::Surface surface{};
    surface.pad = &lease.config;
    surface.generation = lease.generation;
#endif
    unsigned kept = 0, cancels = 0;
    int firstGap = -1, firstId = -1;
    for (int i = 0; i <= 140; ++i) {
        const auto ms = static_cast<uint32_t>(1000 + i * 8);
        SimMatrix sm;
        sm.clear();
        const int k = i > 9 ? (i - 9) % 8 : 0;
        const int x = i < 6 ? 950 + 25*i : 1100 - 25*(k <= 4 ? k : 8-k);
        const int width = wide && (i == 8 || i == 9) ? 22 : 10;
        if (i < 140) sm.addBlobPx(x, 1800, 240, width, width + 1);
        hbpApplyMaskedCmr(p.hbp, sm.delta, kRows, kCols);
        auto &out = p.lastOut;
#if PROTOTYPE
        pad.sync(lease, ms, 4, true);
#if PROTOTYPE == 21
        processHbpFrame(p.hbp, sm.delta, kRows, kCols, ms, out,
                        pad.movingFinger(lease, ms, 4, 0), surface);
#else
        processHbpFrame(p.hbp, sm.delta, kRows, kCols, ms, out, surface);
#endif
        region::Frame frame{};
        if (out.shouldPublish(pad.padMask ? 1u : 0u)) {
            pad.route(frame, out.count, out.xs, out.ys, out.ids, out.strengths,
                      out.widths01Mm, out.heights01Mm, out.cancelMask, ms);
        }
#if PROTOTYPE == 22
        if (out.needsBinding(pad.padMask)) hbpBindPadFingers(p.hbp, pad);
#endif
        if (frame.emitScreen || frame.pointer.buttons ||
            pad.gesture.stats.taps || pad.gesture.stats.rclicks) return false;
#else
        processHbpFrame(p.hbp, sm.delta, kRows, kCols, ms, out);
#endif
        cancels += out.cancelMask != 0;
        if (i == 140) {
            if (out.count) return false;
#if PROTOTYPE
            if (pad.padMask) return false;
#endif
            break;
        }
        if (i == 0 && out.count == 1) firstId = out.ids[0];
        bool same = out.count == 1 && out.ids[0] == firstId;
#if PROTOTYPE
        same = same && pad.padMask != 0;
#endif
        kept += same;
        if (!same && firstGap < 0) firstGap = i;
    }
    printf("turn wide=%d sameID=%u/140 firstMissingIndex=%d cancelFrames=%u\n",
           int(wide), kept, firstGap, cancels);
    return firstId >= 0 && ((wide && PROTOTYPE != 22) || (kept == 140 && !cancels));
}

int main() {
#if PROTOTYPE == 0
    corner(false, false);
    corner(true, false);
    corner(false, true);
    corner(true, true);
#endif
    return turn(false) && turn(true) ? 0 : 1;
}
