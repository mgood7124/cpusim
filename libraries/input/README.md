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
