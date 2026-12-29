# OPD2515 · where a touch can disappear

A user may describe both failures as “the screen stopped responding.” To tell them apart, ask **whether the driver ever reported the contact**. These tests target the OPPO Pad Mini's UniXNU board driver, not a common filter in every UniXNU port.

| Observation | Where to look | What to vary |
| --- | --- | --- |
| The first tap in a bottom corner is missing. | A palm has gone, but [its history can still suppress a new fingertip](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/d6cf3546562defbea561d4bb419171a072592144/board/opd2515/package/Opd2515TouchHbp.h#L1023-L1040). | Same compact fingertip in the same corner, with and without a preceding palm. |
| A moving pointer stops until lift. | The [current footprint](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/d6cf3546562defbea561d4bb419171a072592144/board/opd2515/package/Opd2515TouchHbp.h#L704-L718) can change a live track to a palm. The driver [cancels the published ID](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/d6cf3546562defbea561d4bb419171a072592144/board/opd2515/package/Opd2515TouchHbp.h#L1068-L1079). | Same single-finger path, with and without two wider samples at a turn. No second hand is needed. |

## What changed

1. **Admission.** The driver still rejects obvious palms. A new, ambiguous neighbour can stay unpublished while its motion is compared with the reference palm. A recovered swipe starts at the current point; it must not produce a delayed tap. See the [portable algorithm](../../docs/integration.md).
2. **Continuity.** In 2.1, a brief area change at a turn could withhold a scan and make the next scan decide the fate of the whole swipe. In 2.2, the router marks a physical track **after** delivery to the trackpad (`hbpBindPadFingers`). Subsequent matched samples skip palm reclassification and do not seed palm history for another finger. No travel threshold is needed to protect an ordinary press.
3. **End of ownership.** Crossing the region boundary does not transfer ownership. Lift, lost tracking, revoked input or a change of target ends delivery. A recycled ID must not inherit it. A counter for contacts currently inside the rectangle can go quiet while a previously accepted contact is still moving outside it.

The last two rules are scoped to the custom trackpad region. Direct touch shares the underlying contact pipeline, **not** the trackpad's ownership exemption. A palm admitted as a finger at touchdown cannot be corrected later by shape alone. That's why the initial checks still matter.

## Results

**On the device.** On one OPPO Pad Mini, I retested both direct touch and the on-screen trackpad with a custom v0.5.4 build containing the 2.2 changes. Taps and continuous swipes at the bottom of the screen worked in portrait. Both felt as smooth as in landscape, without the earlier interruptions. This is a user report for the whole build, not a latency benchmark, a test of the draft PR on hardware, or proof that one rule fixed both input modes.

**On the host.** [One probe](probe.cpp) compiled against each source tree, using its 32 × 48 simulator and production touch headers. Columns count samples, not gestures, users or success rates. The first two rows use board HBP output; the last two additionally exercise the custom region router.

| Source | Corner after palm lift, left / right | Constant size at turn | Two wider samples at turn | Cancel frames, wider case |
| --- | ---: | ---: | ---: | ---: |
| [Upstream snapshot](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/commit/d6cf3546562defbea561d4bb419171a072592144) | 0/5 · 0/5 | 140/140 | 8/140 | 1 |
| [Draft PR #397 snapshot](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/pull/397) at `b004ad6` | 5/5 · 5/5 | 140/140 | 8/140 | 1 |
| Custom 2.1 region | Not tested | 140/140 | 8/140 | 1 |
| Custom 2.2 region | Not tested | 140/140 | 140/140 | 0 |

- **Corner:** geometry from [PR #397's test](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/b004ad6883c13a03cfd3198e3d0782e7da742d1d/tests/touch_eval_bench.cpp#L1002-L1048). Simulate a palm, one empty scan, then a compact fingertip for five scans and a lift. Without prior palm contact both upstream snapshots reported 5/5 and one simulated click on each side. With history, the PR restored both clicks. The turn result is a separate case, not a regression introduced by that PR.
- **Turn:** one synthetic blob, 8 ms between scans, peak 240. At zero-based indices 8 and 9 only, change simulated diameter from 10 × 11 to 22 × 23 mm, then restore it. Count scans reporting the original ID before a separate lift. The first missing scan was index 8 in the interrupted runs. The terminal cancellation, not just two missing samples, explains why the count stays at eight.
- **Limits:** these are deterministic inputs, not estimates of physical finger size or captured finger coordinates. A real tracking gap cannot be repaired by this rule. The earlier grid photos and the scripted spiral on the homepage are not inputs to this test.

## Run the comparison without a tablet

Start at the SmartPalm repository root. Supply an existing checkout containing the [v0.5.4 baseline](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/commit/7e0a8cf8b012ea79647175bd08f7fefdd4ed3bd4). The script builds two host programs in a temporary directory using C++17, ASan and UBSan. It does not change the checkout or contact a device.

```sh
git clone --no-checkout https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release.git opd-source
CXX=clang++ bash ports/opd2515/replay.sh opd-source
```

The two patches are **sequential**, not alternatives. [01](01-v0.5.4-to-2.1.patch) supplies the custom region path and the earlier prototype. [02](02-2.1-to-2.2.patch) contains the continuity change and regression tests. These are source changes against v0.5.4, not a patch against the current upstream branch. They exclude the app, device data, firmware and boot images. The host probe supplies an active region itself; a live region needs a compatible host. The board implementation is independent of the portable C++ API.

To check the two upstream snapshots separately, compile the same probe **without** either patch. Fetch the PR head in case it is not part of the regular branch history. The checks below use only the pinned revisions, not the latest head.

```sh
git -C opd-source fetch origin refs/pull/397/head
git -C opd-source worktree add --detach ../opd-base d6cf3546562defbea561d4bb419171a072592144
git -C opd-source worktree add --detach ../opd-pr397 b004ad6883c13a03cfd3198e3d0782e7da742d1d
for tree in opd-base opd-pr397; do
  clang++ -std=c++17 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -fno-omit-frame-pointer -I"$tree/board/opd2515/package" -I"$tree/tests" \
    ports/opd2515/probe.cpp -o "$tree-probe"
  "./$tree-probe"
done
```

[Issue #389](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/issues/389) · [UniXNU porting checklist discussion](https://github.com/UniXNU/UniXNU/issues/470) · [Credits](../../NOTICE) · [BSD-2-Clause-Patent](../../LICENSE)
