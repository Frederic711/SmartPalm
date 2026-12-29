// SPDX-License-Identifier: BSD-2-Clause-Patent
// Copyright (c) 2026, SmartPalm contributors. See LICENSE and NOTICE.
#ifndef SMARTPALM_OPD2515_HPP
#define SMARTPALM_OPD2515_HPP

#include "smartpalm.hpp"

namespace smartpalm::opd2515 {

// Reference tuning from the OPD2515 prototype, not universal thresholds.
// Sensor pixels: 1680 x 2520; electrode grid: 32 x 48.
inline constexpr Config config{40, 3, 250};

struct Blob {
    int32_t area_taxels;  // active electrodes in the basin
    int32_t minor_01mm;   // short-axis diameter, tenths of a millimetre
    int32_t aspect_q8;    // major / minor * 256
    int32_t density;      // summed weight / active electrodes
    int32_t threshold;    // sensor-specific detection threshold
    bool clear_signal;
    bool z_unstable;
    bool palm;
};

constexpr Quality quality(const Blob& b) noexcept {
    if (b.palm) return Quality::blocked;
    if (b.clear_signal && !b.z_unstable && b.area_taxels >= 2 && b.area_taxels <= 12 &&
        b.minor_01mm > 0 && b.minor_01mm <= 130 && b.aspect_q8 >= 256 &&
        b.aspect_q8 < 420 && b.threshold > 0 && b.density >= b.threshold)
        return Quality::tip;
    return Quality::uncertain;
}

// A single weak indication still counts on the current scan. It should
// influence later contacts only if repeated for the same tracked object.
constexpr bool remember_palm(bool palm_now, bool single_sign, bool palm_previous) noexcept {
    return palm_now && (!single_sign || palm_previous);
}

} // namespace smartpalm::opd2515
#endif
