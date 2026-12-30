# Integrating SmartPalm

Two decisions happen at different points in the driver. `Candidate` asks whether a previously withheld contact has shown independent motion. The optional `RoutedStroke` asks whether a contact already delivered to a trackpad is still the same contact on the same target. Neither sends HID reports.

## Input contract

1. Segment a sensor frame, match tracks and label obvious palms upstream. Bypass the library for normal touches. Don't put an already reported contact into the candidate path.
2. At an ambiguous touchdown near a current or recent palm, start one `smartpalm::Candidate` per physical track. Call `update` once per scan, including weak scans. Use one monotonically advancing millisecond counter modulo 2³². Discard the candidate on a tracking gap or session reset; don't join distinct strokes.
3. Provide coordinates in the same non-negative, isotropic scale on both axes. The range is 0…65535. Validate **before** converting to `uint16_t`. Use a stable, nonzero `surface` token for the original target including its generation and orientation. A reused screen rectangle is not proof of the same target.
4. Use `Palm::tracked(generation_id, position)` for the closest currently tracked reference palm. A new palm in a recycled slot must have a new ID. Use `Palm::history()` only when no live reference is present and a prior palm record prompted review. If a live palm can't be associated, use `Palm::unresolved()`, not history.
5. Supply `Quality::tip` only for a clear, stable, compact contact. Weak or uncertain samples reset the evidence run. A confirmed palm, tracking failure requiring cancellation, or revoked input is `Quality::blocked` or an explicit `cancel()`.

The class has no locks. Serialize updates for one contact. A duplicate timestamp cannot promote a candidate. Backward jumps of less than half the counter range are rejected; use a new session if the clock changes.

## From a tracked contact to a sample

The [OPD2515 adapter](../include/smartpalm/opd2515.hpp) separates two decisions that are easy to conflate: **what this contact looks like now** and **whether to remember it as a palm for future contacts**.

| Evidence on this scan | `quality()` | Effect on a pending candidate |
| --- | --- | --- |
| The tracker marks the contact as a palm. | `blocked` | Reject until lift, even if the shape would otherwise qualify. |
| Clear, stable signal; compact shape; sufficient density. | `tip` | Test the reference and motion criteria below. |
| Anything else. | `uncertain` | Clear consecutive evidence but keep the original deadline. |

For this profile, compact means 2–12 active electrodes, a short-axis diameter greater than zero and at most 13 mm, and an aspect ratio in Q8 units from 256 through 419. Density must meet a positive sensor threshold. These are sensor measurements, not cells in a screen-coverage test.

A single weak palm sign can block a contact on the current scan without affecting the next touch nearby. `remember_palm` records a current palm only if the evidence is stronger than one sign or the same track also met the palm criterion on the preceding scan. Pass the previous **raw** flag, not the helper's return value. Otherwise a repeated weak sign may never enter history.

## Decisions and lifecycle

| Decision | Host action |
| --- | --- |
| `hold` | Continue observing. Do not send an event, including a fake lift. |
| `start_motion` | Once only. Recheck the target, edge policy and input permissions. If still valid, start motion at the **current** contact; otherwise cancel. |
| `motion` | Follow the originally admitted stroke. The candidate does not reclassify its shape. The host must still reject actual palms and revoked targets. |
| `reject` | Terminal until lift. If already visible, cancel it once using the host's normal protocol. Never turn a cancel into a click. |

A held contact that lifts is discarded. Never replay a pending down/up pair. Latch **no tap** for the entire gesture involving a promoted contact, even when the finger count changes or the frame clock pauses. Do not reuse a canceled external ID in the same report. Call `reset()` only after lift, or destroy the instance.

## Motion-only delivery

Use [`MotionContact`](../include/smartpalm/motion.hpp) instead of calling
`Candidate` directly when a port can route **relative motion separately from
contacts**. Do not send either a normal down or an up for the recovered track.
If the host can only synthesize a touchscreen tap, leave recovery off.

1. Create one instance per unpublished ambiguous contact. Pass a calibrated
   `Config` and a maximum inter-sample gap in milliseconds (1 through
   2³¹−1). The gap guards tracking continuity, not the initial decision deadline.
   Ordinary touches and known palms stay in the existing driver path.
2. Call `update(track, sample)` on measured positions in time order.
   Use nonzero generation tokens for the physical track and `sample.surface`.
   Change the latter on rotation, route replacement or authorization change.
   Before admission a weak shape restarts the evidence run. After admission
   a shape change alone does not interrupt a real measurement. Never forward
   predictions, held coordinates or a lost track as measured input.
3. `quiet` does nothing. `anchor` starts at the current sample with zero travel.
   For `move`, apply only `dx` and `dy` to a dedicated relative-motion sink
   after checking that the original route is still allowed. Do not mix the
   recovered contact into touch counts, clicks, scrolling or drag recognition.
4. Call `finish()` on lift, tracker loss, suspension or revocation, including
   when no more samples arrive. A hard palm (`Quality::blocked`), changed
   identity or target, backward clock or excessive gap closes the stream too.
   A previously anchored stream returns `stop` once; discard the anchor without synthesizing a button release. A closed instance stays silent until discarded. Start a new
   instance **only for a new physical contact**.

The [host adapters](../ports/host) show how to source measurements on two
controllers. The [lifecycle tests](../tests/motion.cpp) exercise a turn,
duplicate timestamp, slot reuse, target replacement, hard block and lost scan.

## Motion rule

Let F and P be net displacements of the tip and the reference palm, respectively, since the first qualifying scan in the current run. With a tracked palm the gate is:

```text
enough consecutive qualifying samples
and |F|² >= min_travel²
and 4 |P|² < |F|²
```

This compares **magnitudes**, not direction or change in the distance between contacts. A palm that travels exactly half as far still yields hold. The last condition is omitted in the history-only case. A change of reference, uncertain signal, or loss of palm identity breaks the run, not the overall deadline. The deadline starts on the first update and is inclusive. No timeout promotes a contact.

For the OPD2515 profile, the inputs are native panel pixels, not UI points. The example uses 3 consecutive samples, 40 px and a 250 ms review limit. These are initial engineering values, not universal defaults.

## After the first delivery

The [OPD2515 port](../ports/opd2515) can track a finger across a turn even when its footprint transiently looks like a palm. The portable equivalent is opt-in. Keep the existing `Candidate` API for admission; construct **one** `RoutedStroke` per physical contact only after the original target actually receives it. A coordinate inside a rectangle, a queued event, or a `start_motion` decision alone does not count as delivery.

```cpp
#include <smartpalm/smartpalm.hpp>

int main() {
    using Stroke = smartpalm::RoutedStroke;
    // The router just delivered a recovered swipe to surface generation 41.
    Stroke s(17, 41, Stroke::Origin::recovered);
    if (s.follow(17, 41) != Stroke::Action::motion_only) return 1;
    if (s.follow(17, 42) != Stroke::Action::cancel) return 2;
    return s.follow(17, 41) == Stroke::Action::silent ? 0 : 3;
}
```

- Use nonzero **generation tokens** for the physical track and the input target. Include rotation and session changes. Neither a recycled HID slot nor a rectangle is sufficient. A track may leave the rectangle without losing its original owner.
- For a delivered ordinary finger, `keep` leaves the host's normal click and drag rules intact. For a recovered candidate, `motion_only` never grants a click. Keep the no-tap rule for the whole gesture, including changes of finger count.
- Match the track **before** classifying new palm evidence. While an accepted stroke remains valid, do not pass it back through the admission gate or let a transient increase in its area suppress a neighbour. Continue normal signal processing and tracking.
- On a genuine lift, finish through the host's normal release path and discard the object. On lost tracking, revoked permissions, sleep or explicit interruption, call `cancel()` instead. A changed generation passed to `follow` also returns `cancel` once. Release only the **old** owner. Later calls return `silent`; no delayed down, tap or restart.

This cannot correct a palm that was mistaken for a finger at first delivery or detect a swap the tracker itself missed. Keep new-contact checks and test accidental activation as well as missed motion. The [synthetic board probe](../ports/opd2515/probe.cpp) exercises the driver implementation, not this wrapper.

## Porting checklist

Start with synthetic traces in [the tests](../tests/candidate.cpp). Adjust travel using the panel's physical scale and sample count using its scan rate. Never infer pressure from a field that your controller does not expose. If your device only reports a mouse cursor after firmware filtering, this layer cannot reconstruct discarded contacts.

For a new profile, compare: stationary palm plus moving finger, a small contact moving with the palm, isolated taps, short lifts after promotion, adjacent fingers scrolling, slowly starting swipes, canceled contacts and target changes. Measure unwanted clicks separately from rejected real swipes. Check the whole path before enabling an adapter by default.

## CMake

Add this directory with `add_subdirectory` and link `SmartPalm::smartpalm`. Only top-level builds create the demo and test executables. The portable core requires only `<stdint.h>`; a host adapter is still required.

## Background

- [OPPO Pad Mini touch driver](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/7e0a8cf8b012ea79647175bd08f7fefdd4ed3bd4/board/opd2515/package/Opd2515TouchHbp.h) — origin of the device-specific feature definitions.
- [Android palm rejection](https://source.android.com/docs/core/interaction/input/touch-devices#palm-rejection) — per-contact suppression and cancellation semantics.
- [PalmTouch](https://github.com/interactionlab/PalmTouch) — a different task: palm-versus-finger classification on capacitive images. SmartPalm uses no trained weights.

The portable API omits the original driver's acquisition, signal processing, touch tracking, gestures and delivery code. It also adds range checks on profile data, a timestamp guard and explicit terminal states. The OPD2515 profile is a starting point, not a drop-in firmware replacement.
