# SmartPalm

**Why can a swipe stop while your finger is still moving?**

[简体中文](README.zh-CN.md) · [C++17 header](include/smartpalm/smartpalm.hpp) · [Integration guide](docs/integration.md) · [Driver patches and replay](ports/opd2515) · [License](LICENSE)

In the UniXNU port for the OPPO Pad Mini, I found two ways the touch driver can lose intentional input. They feel similar, but happen at different times:

- **The first tap never arrives.** After a palm lifts, its position stays in the driver's history. A [new fingertip near that position](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/d6cf3546562defbea561d4bb419171a072592144/board/opd2515/package/Opd2515TouchHbp.h#L1023-L1040) can be suppressed as part of the palm, even though the hand has moved away.
- **A swipe stops halfway.** A fingertip can spread out as it turns. If the [shape test](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/d6cf3546562defbea561d4bb419171a072592144/board/opd2515/package/Opd2515TouchHbp.h#L704-L718) changes the contact's role to palm, the driver [cancels the reported ID](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/d6cf3546562defbea561d4bb419171a072592144/board/opd2515/package/Opd2515TouchHbp.h#L1068-L1079). Narrowing again may not restore it until lift.

These paths are in the OPD2515 board driver. Other ports can check for the same symptoms without assuming a shared UniXNU bug.

## The fix: separate admission from continuity

**Before the first report**, SmartPalm compares the fingertip's motion with the palm's. A small contact moving with a grip should not start a swipe. **After a trackpad accepts a finger**, the 2.2 prototype follows that physical contact on its original target. A wider footprint alone no longer cancels a tap, turn or drag. New contacts still go through palm rejection.

**On my OPPO Pad Mini:** I retested both direct screen touch and the on-screen trackpad with the custom 2.2 build. Taps and continuous swipes at the bottom worked in portrait, and both felt as smooth as in landscape. I haven't seen the stalls or interruptions again. This is a hands-on report from one device, not a latency benchmark. Both modes share the touch tracker; the new continuity rule applies specifically to accepted trackpad contacts.

[Reproduce both cases](ports/opd2515) · [OPPO report](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/issues/389) · [UniXNU porting checklist discussion](https://github.com/UniXNU/UniXNU/issues/470)

## What the interruption looked like

![The orange line flattens in portrait mode. Below, two simulated gestures show how the drivers handle a swipe and a change of grip.](docs/figures/near-palm-swipe.png)

**a · Earlier device test.** The finger kept moving, but the pointer stalled. In portrait mode, the trackpad sent no pointer updates for 1.525 seconds. Both runs used the same driver.

**b–c · Simulation.** The SmartPalm prototype picked up the swipe on the third scan. PadGuard missed it. Neither driver mistook a change of grip for a swipe.

[Decision flow](#how-smartpalm-recognizes-a-swipe) · [Swipe interruption](#when-a-swipe-stops-halfway) · [Grid photos](#touch-grid-photos)

## Try the comparison

```sh
git clone https://github.com/Frederic711/SmartPalm.git
cd SmartPalm
c++ -std=c++17 -Iinclude examples/compare.cpp -o ./smartpalm-demo
./smartpalm-demo
```

SmartPalm compares **how far the fingertip moves with how far the palm moves**. In the two examples below, the fingertip moves 48 px. When the palm stays still, the third sample provides evidence of a swipe. When the palm moves just as far, SmartPalm keeps waiting.

![Synthetic traces: the same 48 px fingertip motion yields START MOTION beside a stationary palm and HOLD beside a palm moving 48 px.](docs/motion.svg)

```text
Synthetic traces | Same tip, different palm
time   tip x   still palm        moving palm
 0 ms   100    HOLD              HOLD
 8 ms   124    HOLD              HOLD
16 ms   148    START MOTION      HOLD
```

The coordinates and timestamps are synthetic. **16 ms is the time of the third sample, not measured latency.**

## How SmartPalm recognizes a swipe

**A moving grip can look like a swipe if you only watch the fingertip.** The [portable filter](include/smartpalm/smartpalm.hpp) compares two movements instead. Only unreported, ambiguous contacts near a palm need this check.

![One scan of a candidate. Invalid input ends the contact. An admitted swipe continues. Pending contacts need a clear fingertip and evidence of independent motion.](docs/figures/candidate-flow.png)

[Edit the flowchart](docs/figures/candidate-flow.drawio) · [Reference profile](include/smartpalm/opd2515.hpp) · [Boundary cases](tests/candidate.cpp)

1. **Measure from a stable starting point.** Use the first clear sample of the current run as the origin for each contact. Compare net displacement, not the sum of small steps. Otherwise, jitter alone can add up to a swipe.
2. **Compare the two distances.** In the OPD2515 example, three consecutive qualifying samples and at least 40 px of fingertip displacement are required. With a tracked palm, the fingertip must move **more than twice** as far as the palm. At 40 px versus 20 px, keep waiting. At 41 px versus 20 px, motion can start.
3. **Keep the original deadline.** A weak sample or an unmatched live palm clears the run. Changing the reference starts a new run. Neither restarts the 250 ms clock. The comparison is skipped only when a past palm prompted review and no live palm remains.

When the evidence is sufficient, the filter returns `start_motion` exactly once. The driver rechecks the target and starts at the current point, without replaying withheld samples. The deadline applies only while waiting: it does not cut off a long swipe.

## Use the portable header

The library is a single C++17 header with no OS dependencies, heap allocation or floating-point math.

The [core](include/smartpalm/smartpalm.hpp) needs tracked contacts, not raw sensor frames. This complete example reproduces the stationary-palm case without a device profile:

```cpp
#include <smartpalm/smartpalm.hpp>

int main() {
    using namespace smartpalm;
    Candidate tip(Config{40, 3, 250});
    const Palm palm = Palm::tracked(7, {300, 120});
    const auto a = tip.update({ 0, {100, 120}, palm, Quality::tip, 1});
    const auto b = tip.update({ 8, {124, 120}, palm, Quality::tip, 1});
    const auto c = tip.update({16, {148, 120}, palm, Quality::tip, 1});
    return a == Decision::hold && b == Decision::hold &&
           c == Decision::start_motion ? 0 : 1;
}
```

Here `7` identifies the palm track and `1` identifies the original input surface. The example requires at least 40 units of net fingertip displacement and 3 consecutive qualifying samples. The 250 ms limit ends the review; it never triggers a swipe.

With a tracked palm, its net displacement must be **strictly less than half** the fingertip's. Each displacement is measured from that contact's own starting point in the qualifying run. The rule compares magnitudes, not directions or the change in distance between contacts.

## Integrate with a touch driver

1. **Before reporting:** Your driver separates and tracks contacts, rejects confirmed palms and handles ordinary fingers as usual. Create one `Candidate` only for an ambiguous, **unreported** contact near a current or recent palm.
2. **On each scan:** Pass the contact's quality, position, timestamp and current surface identity, including orientation. A change of surface cancels the candidate. Use `Palm::history()` only when a past palm prompted review and no live palm is present. It skips the palm-motion comparison. If a live palm cannot be matched, use `Palm::unresolved()` instead.
3. **On delivery:** SmartPalm emits no events. For `hold`, send nothing, even if the finger lifts. On the one-time `start_motion`, recheck the target and permissions before starting at the current point. Continue that stroke on `motion`. **Never turn it into a tap.** A `reject` ends the candidate until lift; cancel any visible stroke once and do not restart it.
4. **After successful routing (optional):** `RoutedStroke` follows one admitted track on one target. Use a generation for each identity. Explicit cancellation and tracking loss still end the stroke.

See the [integration guide](docs/integration.md) for tracking gaps, target changes and cancellation.

## Calibrate and test

Use the same physical scale on both axes. If a new controller reports twice as many units per millimetre, double the travel threshold to keep the same physical distance. Then check the noise floor and scan rate before choosing the sample count and timeout. The [OPD2515 profile](include/smartpalm/opd2515.hpp) is one example, not a universal preset.

Test both cases above with the same fingertip path. Count missed swipes and unwanted taps separately. If the controller already discards ambiguous contacts, this filter needs to run earlier in the pipeline.

The host tests use synthetic inputs. Slow starts, taps near a palm and two independently moving hands can still be suppressed. The library cannot separate a merged palm and fingertip or recover contacts already discarded by firmware.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

[Contribute a minimal synthetic trace](CONTRIBUTING.md) with the scale, scan rate and expected decisions. Please do not post raw touch logs, firmware or device identifiers.

## When a swipe stops halfway

**Synthetic illustration, not a device recording.** Follow the blue line to the right edge of the spiral. The finger trace stops there, but the strongest touch signal continues around the outside.

![Scripted example: the blue finger trace ends at 4.36 s and the last 36 peak samples are shown in red through 5.94 s.](docs/figures/swipe-gap-synthetic.png)

The illustration cuts off the finger trace at sample 99 of 135 (4.36 s). Red marks the remaining 36 peak samples through 5.94 s. Only the gray and red paths on the left are smoothed. A signal peak can come from a palm, so **red means suspected filtering, not 36 confirmed errors**. The cutoff is scripted, not output from this library.

**Actual driver comparison.** In a separate [synthetic turn test](ports/opd2515#results), 2.1 held one scan for a second opinion, then canceled the contact. It kept the original finger ID for 8 of 140 scans. The 2.2 trackpad path kept it for all 140. Both kept it for all 140 when the contact size stayed constant.

## Touch grid photos

These earlier coverage checks predate the 2.2 continuity test.

| Before · 100% | After · 96% |
| :---: | :---: |
| [![Before: every grid cell is green.](docs/figures/grid-before.png)](docs/figures/grid-before.png) | [![After: 24 grid cells remain dark along the lower edge.](docs/figures/grid-after.png)](docs/figures/grid-after.png) |

These are two photographs cropped and corrected for perspective. The percentages show how much of the 672-cell grid had responded when each photo was taken. The second photo still shows 24 unlit cells. A coverage snapshot cannot tell us why a cell stayed dark or whether a continuous swipe was interrupted.

## Origins

[Frederic711](https://github.com/Frederic711) extracted and adapted the decision logic from a customized driver for the [OPPO Pad Mini macOS port](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release). The portable API and the board driver are separate implementations. The prototype numbers 2.1 and 2.2 identify the driver, not library releases. See [NOTICE](NOTICE) for upstream credits.
