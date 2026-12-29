// SPDX-License-Identifier: BSD-2-Clause-Patent
#include <smartpalm/smartpalm.hpp>
#include <stdio.h>

using namespace smartpalm;

static const char* label(Decision d) {
    switch (d) {
        case Decision::hold: return "HOLD";
        case Decision::start_motion: return "START MOTION";
        case Decision::motion: return "MOTION";
        case Decision::reject: return "REJECT";
    }
    return "?";
}

int main() {
    // Illustrative units, sample count and timeout, not hardware defaults.
    constexpr Config example{40, 3, 250};
    Candidate swipe(example), fragment(example);
    puts("Synthetic traces | Same tip, different palm");
    puts("time   tip x   still palm        moving palm");
    for (uint32_t i=0; i<3; ++i) {
        const Point tip{uint16_t(100 + i * 24), 120};
        const auto a = swipe.update({8*i, tip, Palm::tracked(1, {300,120}), Quality::tip, 1});
        const auto b = fragment.update({8*i, tip, Palm::tracked(1, {uint16_t(300+24*i),120}), Quality::tip, 1});
        printf("%2u ms  %4u    %-16s  %s\n", unsigned(i*8), unsigned(tip.x), label(a), label(b));
    }
}
