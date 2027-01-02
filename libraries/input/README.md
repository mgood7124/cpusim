# Input model

The shared input library exposes exactly two **logical UI input sources**:

- **Keyboard** — physical keyboards and directional navigation. A gamepad/handheld D-pad is normalized to the four keyboard arrow keys, so focus movement and directional navigation use one code path.
- **Finger** — direct pointing and touch-originated actions. Mouse pointers can be adapted to this source on desktop; touch contacts, taps, long presses, and gestures are finger input.

The original physical device remains in each event for diagnostics. Widgets should branch on `source`, not on whether an event came from a mouse, touchscreen, or gamepad.

## Controller normalization

`cs_input_gamepad_button` provides the common handheld mapping:

| Physical control | Logical input |
| --- | --- |
| D-pad up/down/left/right | Keyboard Up/Down/Left/Right key down/up |
| Cross / Accept | Finger primary button down/up |
| Keyboard Enter | Finger primary / click (also retains Enter key state) |
| Circle / Back | Finger Back button down/up |
| Keyboard Backspace | Finger Back button (also retains Backspace key state) |
| Other buttons | Ordinary button events |

Thus Cross is a finger-style primary activation, while Circle is the finger Back action. Platform shells can still use these actions for platform-specific navigation, but should not invent a third logical input source.

## Multi-finger input

Each touch pointer has its own pointer ID. The state tracks active contacts (up to `CS_INPUT_MAX_FINGERS`) independently of the primary pointer position. Gesture events carry the gesture kind, contact count, centroid/location, movement delta, pinch scale, and rotation.

Supported gesture classifications are tap, two-finger tap, long press, pan, pinch, rotate, and swipe. In particular, a two-finger tap is not reduced to a right-click: it remains a finger gesture with `CS_GESTURE_TWO_FINGER_TAP` and a contact count of two. This allows the UI to assign context-menu behavior without losing the fact that it was a multi-finger action.

## Adapter guidance

- Emit pointer down/move/up for each contact, preserving stable pointer IDs.
- Emit a gesture event in addition to contact events when the platform recognizes a gesture.
- Cancel all active contacts on focus loss or platform cancellation.
- Keep keyboard focus/navigation independent from finger hit-testing.
- Use the same hit targets and actions across platforms; only the platform adapter should translate native events.

## Triangle / long-press mapping

The Triangle action is the shared long-press action:

| Input | Logical action |
| --- | --- |
| Two-finger tap | Finger long press / Triangle |
| Forward-slash key (/) | Finger long press / Triangle while held |
| Enter held for at least 500 ms | Finger long press / Triangle; Enter still provides primary activation |
 
Two-finger tap is normalized to `CS_GESTURE_LONG_PRESS` while retaining its two-contact count. Slash emits the same long-press action and holds the Triangle action until key-up. Enter remains a primary click immediately; the platform event loop calls `cs_input_advance_time` with its monotonic timestamp so a hold of 500 ms or more additionally emits the long-press/Triangle action. A short Enter press remains an ordinary click.

## Motion batching (Android-style)

Platform adapters may submit a frame of motion samples with `cs_input_push_batch`. Adjacent `CS_INPUT_POINTER_MOVE` events for the same device and pointer ID are merged into one queued event. The event retains up to `CS_INPUT_MAX_HISTORY` timestamped historical coordinates, then the newest coordinate and timestamp; accumulated deltas are preserved. This lets drag/swipe processing inspect intermediate path points and calculate velocity without dispatching every raw move separately.

Batching never crosses a pointer down, pointer up, pointer cancel, button transition, different pointer ID, or different device. Those events remain ordered queue boundaries, so taps and drag start/end semantics are not lost. When history exceeds the fixed bound, the oldest samples are discarded while the newest path remains available. The queue remains bounded and reports dropped events through `CsInputState.dropped_events`.

Consumers that need smooth gesture tracking should process the historical samples in timestamp order before the event's final `x/y`. Shared pointer state is updated to the newest point when the batched event is dispatched.
