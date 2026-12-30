# Two controllers, one motion policy

The question is not just whether a small contact moves. **Does it move
independently of the hand holding the tablet?** These host tests use two
unchanged touch processing cores. They read synthetic matrices, run tracking,
then pass measurements to the same [motion-only policy](../../include/smartpalm/motion.hpp).
No OS input, raw captures, private firmware, or physical device is involved.

## Reproduce

From a SmartPalm checkout with Git, CMake 3.16+, C11 and C++17 compilers.
Use fresh sibling directories; both external checkouts remain read-only during the build.

```sh
git clone --no-checkout https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release.git ../opd-host
git -C ../opd-host checkout --detach 13a71ced25b01239af5a74f9b351e8e0075752b5
git clone --no-checkout https://github.com/UniXNU/ShengNovatekTouch.git ../nvt-host
git -C ../nvt-host checkout --detach a716c517f32d2777988b85b07e7e4a627e2f7070
cmake -S ports/host -B build-ports \
  -DOPD_ROOT="$PWD/../opd-host" -DNVT_ROOT="$PWD/../nvt-host"
cmake --build build-ports --parallel
(cd build-ports && ctest -V)
```

## What should change?

Each row is **one deterministic sequence of ten observations**, 8 ms apart.
The test passes the same tip, timestamps, quality and route to both decisions.
The tip-only control skips the palm comparison using the historical-reference
branch. It is an ablation, **not** the stock driver. An anchor starts at the
current position with zero displacement. Only later samples can move.

| Controller | Scene | First anchor, tip only | First anchor, with reference | Moves | Stops |
| --- | --- | ---: | ---: | ---: | ---: |
| OPD2515 | Independent swipe | 3 | 3 | 7 | 1 |
| OPD2515 | Moving grip | 3 | — | 0 | 0 |
| OPD2515 | Both still | — | — | 0 | 0 |
| OPD2515 | Recent palm, now lifted | 3 | 3 | 7 | 1 |
| NT36532E | Independent swipe | 3 | 3 | 7 | 1 |
| NT36532E | Moving grip | 3 | — | 0 | 0 |

Sample numbers count eligible observations, not controller latency.
A stop only retires motion state. Neither adapter drives a button or a gesture
recognizer, so this is not a measurement of end-to-end clicks.

## Where the measurements come from

- [OPD2515](opd.cpp): the [HBP tracker](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/13a71ced25b01239af5a74f9b351e8e0075752b5/board/opd2515/package/Opd2515TouchHbp.h)
  receives a palm and a compact tip moving 28 panel pixels per step, or a
  stationary control. The observer checks initial satellite suppression, reads
  each physical blob and slot, and checks that the port published no contact.
  It does not reactivate a canceled ID. The example uses 40 px of net travel.
- [ShengNovatekTouch](nvt.cpp): the [C core](https://github.com/UniXNU/ShengNovatekTouch/blob/a716c517f32d2777988b85b07e7e4a627e2f7070/NvtTouchCore.c)
  processes a baseline, an onset frame, then a 3×3 tip moving one column per
  scan next to a 9×9 palm. Only the tip comes from `nvt_contact`. The observer
  estimates a centre from the large region in this revision's scratch labels.
  It assumes exactly one continuous palm, not a stable label index. This is
  **not** a public palm API or a shipping Sheng integration. Travel is 400
  tenths of a pixel. A port without palm association must not infer a stationary
  reference from missing data.

Both examples use three clear samples, a 250 ms admission deadline and a
24 ms maximum sample gap. These are fixture settings, not portable defaults.
For real inputs, assign new generations on slot reuse and revalidate the
[delivery contract](../../docs/integration.md#motion-only-delivery). Keep
hardware checks separate from these two host executables.
