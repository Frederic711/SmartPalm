# SmartPalm

**Keep a swipe. Ignore a palm fragment.** A small C++17 filter for ambiguous touchscreen contacts near a resting hand.

[简体中文](README.zh-CN.md) · [Integration guide](docs/integration.md) · [Run the example](examples/compare.cpp) · [BSD-2-Clause-Patent](LICENSE)

A tablet sees a small contact next to a palm. Is it a finger moving on its own, or another part of the same hand moving with it? A distance threshold alone can't tell. SmartPalm compares the motion of the two contacts **before the driver reports a new touch**.

![The orange line flattens in portrait mode. Below, two simulated gestures show how the drivers handle a swipe and a change of grip.](docs/figures/near-palm-swipe.png)

**a · Device test.** The finger kept moving, but the pointer stalled. In portrait mode, the trackpad sent no pointer updates for 1.525 seconds. Both runs used the same driver.

**b–c · Simulation.** The SmartPalm prototype picked up the swipe on the third scan. PadGuard missed it. Neither driver mistook a change of grip for a swipe.

[Decision flow](#how-smartpalm-recognizes-a-swipe) · [Swipe interruption](#when-a-swipe-stops-halfway) · [Grid photos](#touch-grid-photos)

## Try it in 30 seconds

```sh
git clone https://github.com/Frederic711/SmartPalm.git
cd SmartPalm
c++ -std=c++17 -Iinclude examples/compare.cpp -o ./smartpalm-demo
./smartpalm-demo
```

![Two synthetic traces. The tip moves 48 pixels in both. With a stationary palm the filter starts motion; with an equally moving palm it holds.](docs/motion.svg)

```text
Synthetic traces | Same tip, different palm
time   tip x   still palm        moving palm
 0 ms   100    HOLD              HOLD
 8 ms   124    HOLD              HOLD
16 ms   148    START MOTION      HOLD
```

The example uses invented coordinates, not a latency benchmark. Both traces start 200 px apart. Only the motion of the reference palm changes.

## How SmartPalm recognizes a swipe

**A moving grip can look like a swipe if you only watch the fingertip.** The [portable filter](include/smartpalm/smartpalm.hpp) compares two movements instead. Only unreported, ambiguous contacts near a palm need this check.

![One scan of a candidate. Invalid input ends the contact. An admitted swipe continues. Pending contacts need a clear fingertip and evidence of independent motion.](docs/figures/candidate-flow.png)

[Edit the flowchart](docs/figures/candidate-flow.drawio) · [Reference profile](include/smartpalm/opd2515.hpp) · [Boundary cases](tests/candidate.cpp)

1. **Measure from a stable starting point.** Use the first clear sample of the current run as the origin for each contact. Compare net displacement, not the sum of small steps. Otherwise, jitter alone can add up to a swipe.
2. **Compare the two distances.** In the OPD2515 example, three consecutive qualifying samples and at least 40 px of fingertip displacement are required. With a tracked palm, the fingertip must move **more than twice** as far as the palm. At 40 px versus 20 px, keep waiting. At 41 px versus 20 px, motion can start.
3. **Keep the original deadline.** A weak sample or an unmatched live palm clears the run. Changing the reference starts a new run. Neither restarts the 250 ms clock. The comparison is skipped only when a past palm prompted review and no live palm remains.

When the evidence is sufficient, the filter returns `start_motion` exactly once. The driver rechecks the target and starts at the current point, without replaying withheld samples. The deadline applies only while waiting: it does not cut off a long swipe.

## Where it fits

```text
sensor → your segmentation and tracking → normal finger  → existing input path
                                      → confirmed palm → existing rejection
                                      → uncertain neighbour → SmartPalm → motion evidence
```

Use [one header](include/smartpalm/smartpalm.hpp) for the decision logic. No operating-system APIs, floating point, exceptions, allocations or external dependencies. The [OPD2515 profile](include/smartpalm/opd2515.hpp) is optional.

```cpp
#include <smartpalm/opd2515.hpp>

using namespace smartpalm;
Candidate finger(opd2515::config);  // one per unpublished candidate
const Palm hand = Palm::tracked(7, {300, 120});
auto a = finger.update({ 0, {100, 120}, hand, Quality::tip, 1}); // hold
auto b = finger.update({ 8, {124, 120}, hand, Quality::tip, 1}); // hold
auto c = finger.update({16, {148, 120}, hand, Quality::tip, 1}); // start_motion
```

**Do not turn `start_motion` into a tap.** The host must keep ownership of the original surface, verify it at delivery, and prevent synthetic clicks or a second pointer-down after cancellation. SmartPalm neither emits events nor revives a canceled ID. See the [driver contract](docs/integration.md).

## What has been tested?

- The original, customized driver was tried on one OPPO Pad Mini (OPD2515). Its user reported smoother operation. That trial included other driver changes; it does not establish an improvement attributable to this library alone.
- This extracted library has host-side synthetic tests. It is not a complete touchscreen driver or a reproduction of iPadOS. A mixed palm-and-finger blob still needs to be separated by the upstream tracker.
- The first profile prioritizes deliberate swipes. Very slow starts, near-palm taps, or two independently moving hands can remain suppressed. No accuracy claim is made for other devices.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## When a swipe stops halfway

**Synthetic illustration, not a device recording.** Follow the blue line to the right edge of the spiral. The finger trace stops there, but the strongest touch signal continues around the outside.

![Scripted example: the blue finger trace ends at 4.36 s and the last 36 peak samples are shown in red through 5.94 s.](docs/figures/swipe-gap-synthetic.png)

The illustration cuts off the finger trace at sample 99 of 135 (4.36 s). Red marks the remaining 36 peak samples through 5.94 s. Only the gray and red paths on the left are smoothed. A signal peak can come from a palm, so **red means suspected filtering, not 36 confirmed errors**. The cutoff is scripted, not output from this library.

**Driver prototype 2.1.** When a finger changes direction, the pointer may stay still for one scan. For an established single-finger swipe, the prototype can withhold one scan if contact area alone briefly crosses the threshold after that pause. It continues only if the next scan confirms a clear, compact fingertip on the same track. Otherwise it cancels. This mid-swipe check is separate from the portable filter’s decision to **start** motion.

## Touch grid photos

| Before · 100% | After · 96% |
| :---: | :---: |
| [![Before: every grid cell is green.](docs/figures/grid-before.png)](docs/figures/grid-before.png) | [![After: 24 grid cells remain dark along the lower edge.](docs/figures/grid-after.png)](docs/figures/grid-after.png) |

These are two photographs cropped and corrected for perspective. The percentages show how much of the 672-cell grid had responded when each photo was taken. The second photo still shows 24 unlit cells. A coverage snapshot cannot tell us why a cell stayed dark or whether a continuous swipe was interrupted.

## Help tune another device

Have a trace where a grip looks like a swipe, or a swipe gets lost? Share a **minimal synthetic example** with the panel's scale, scan rate and expected decisions. See [CONTRIBUTING](CONTRIBUTING.md). Please don't upload raw touch logs or firmware.

Started by [Frederic711](https://github.com/Frederic711) while working with the [OPPO Pad Mini macOS port](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release). See [NOTICE](NOTICE) for provenance.
