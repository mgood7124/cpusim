# CPUSim — portable 2D logic simulator

CPUSim targets Android 7.0 (API 24+) and PlayStation Portable custom firmware (PSP CFW). Both frontends use the same portable C++11 simulation engine and the same project file format. A feature being absent from a frontend does not necessarily mean the engine cannot do it: the frontend must also provide controls, rendering, storage access and platform integration.

## Shared architecture and compatibility policy

The simulation rules and circuit data model live in `core/`. Android JNI and the PSP native frontend call that same core; platform-specific code is limited to presentation, input, storage and operating-system integration. Keep simulation behavior in the core wherever possible. When a feature genuinely needs different device interaction, implement equivalent operations using the device's natural controls and document any remaining gap here and in the UI.

The core provides:
- Input, output, AND, OR, XOR, NOT, NAND, NOR and clock gates.
- Gate positioning, two-input wire connections and deterministic tick evaluation.
- Bounded reverse-step history (256 states), breakpoints and value watchpoints.
- Versioned project save/load with validation before replacing the live circuit.
- Reusable custom-circuit instantiation via `cs_add_custom_chip`; definitions are flattened into ordinary gates and wires.
- Fixed capacities: 128 gates, 256 wires; gate labels up to 23 visible characters.

## Feature availability by device

| Feature | Shared engine | Android frontend | PSP frontend | Why a frontend may lack it |
|---|---|---|---|---|
| Logic gates and simulation | Yes | Yes | Yes | Same core evaluation on both devices. |
| Inputs, outputs and wire connections | Yes | Touch toggle/connect | Input toggle and sequential connection via hierarchical Edit menu | PSP has a compact one-step connection workflow rather than touch pin selection. |
| Add gates | Yes | AND button only | Hierarchical Edit menu: add gate, cycle type | PSP uses a controller shortcut instead of a visual palette. |
| Grid navigation and placement | Shared coordinates | D-pad moves a 20-unit cursor; translucent green/red preview; touch Add commits only valid placements | D-pad moves a 20-unit cursor; translucent green/red preview; menu Add commits only valid placements | Android supports hardware/keyboard D-pad as well as touch; PSP uses its controller. Both reject gate overlap and capacity overflow. |
| Move gates | Yes | Drag, 20-unit snap | D-pad moves selected gate directly in 20-unit increments | Different input methods; both move the same core coordinates. |
| Workspace navigation | N/A (view state) | Drag empty space to pan; pinch zoom 35–300% | Analog stick pan; L/R zoom 40–250% | Touch gestures are not available on PSP; PSP uses its analog stick and triggers. |
| Grid | N/A (view) | Visible 20-unit dot grid and snapped placement/movement | Visible zoom-aware 20-unit dot grid and snapped selected-gate movement | Grid is a frontend alignment aid, not simulation logic. |
| Run/pause, step, reverse, reset | Yes | Yes | Yes | Controls differ by device. |
| Breakpoints | Yes | Long-press a gate to toggle | Hierarchical Debugger menu toggles selected-gate breakpoint | PSP UI has not yet allocated a controller action/status workflow for debugger markers. |
| Watchpoints | Yes | Not exposed in current Android UI | Hierarchical Debugger menu toggles selected-gate watchpoint | Android UI still lacks a watchpoint editor. |
| Project save/load | Yes | App-private file, save/load buttons | Hierarchical Project menu, fixed Memory Stick path | Android uses app-private storage; PSP uses a fixed path to avoid a file-picker dependency. |
| Gate renaming | Core stores names | Not exposed in current Android UI | Edit menu + custom on-screen keyboard | PSP avoids the slow system keyboard and uses its own controller-driven text entry. |
| Custom-chip instantiation | Yes, flattened | No chip authoring/instance UI | No chip authoring/instance UI | The core API can clone/flatten a definition, but neither frontend has a chip editor, pin mapping dialog or visual grouping. |
| Release updater | No (platform service) | Startup release check, confirmation, SHA-256 check and installer handoff on release-signed builds | No updater | Android provides package-installer APIs; PSP update installation needs a separate CFW/Memory Stick workflow. |

**Important:** “Not exposed” means the current device UI does not offer the operation; it does not mean the shared engine lacks the underlying simulation capability. The reason is listed per feature above. Platform-only features (touch gestures, PSP controller navigation, Android package installation) cannot be identical in implementation, but should have equivalent user-facing outcomes where practical.

## Android

The Android project is in `platform/android`. It uses a Java Canvas frontend and JNI to access the shared C++ engine. The current editor supports circuit rendering, input toggles, run/pause, step, reverse, reset, adding an AND gate, connecting selected gates, dragging gates, pan/zoom, breakpoints, and save/load. A hardware/keyboard D-pad moves a 20-unit grid cursor and selects gates under it; the cursor previews gate placement in translucent green when valid and red when overlapping or at capacity. Add commits at the cursor only when valid. Touch editing remains available. The startup updater is enabled only for release-signed builds. It asks before downloading, checks the APK SHA-256 against the release manifest, and hands installation to Android's package installer; Android may require permission to install from this source.

Build locally with Android SDK/NDK and Gradle 8.7:
```sh
cd platform/android
gradle assembleDebug
```

## PSP

Install [pspdev](https://github.com/pspdev/pspdev), then run `make` in `platform/psp`. The native shell builds `EBOOT.PBP` and currently demonstrates a sample circuit. Controls: analog stick pans, L/R zoom (40–250%), D-pad always moves a 20-world-unit grid cursor independently of selection; Edit circuit > Select gate at cursor explicitly selects the gate under the cursor; When a gate is selected, D-pad moves it directly in 20-unit increments; with no selection, D-pad moves the placement cursor. All non-navigation operations are grouped in a hierarchical controller menu opened with SELECT+START. Simulation contains run/pause, step, reverse and reset; Edit circuit contains add gate, cycle gate type, connect selected gate to the next gate, toggle selected input and rename; Debugger contains breakpoint and watchpoint toggles; Project files saves/loads `ms0:/PSP/GAME/CPUSIM/circuit.cps`. Menu navigation uses D-pad, CROSS selects and CIRCLE returns. Rename opens the custom on-screen keyboard; D-pad selects characters, CROSS inserts, CIRCLE deletes, START accepts, TRIANGLE cancels. The keyboard does not invoke the PSP system keyboard.

The PSP framebuffer is 480×272. Content outside the viewport is clipped. The grid is drawn only for visible intersections. Gate placement uses a grid-snapped ghost preview: valid locations are translucent green, while overlapping or capacity-blocked placements are translucent red and cannot be committed. The PSP D-pad always moves the grid cursor in 20-world-unit increments; when a gate is selected, D-pad moves that gate; when no gate is selected, it moves the placement cursor. It does not yet provide a visual gate palette, arbitrary pin selection, or custom-chip controls. PSP project save/load uses a fixed Memory Stick path rather than a file picker. Reasons and corresponding Android availability are listed in the matrix above.

## Tests

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Releases and signing

GitHub Actions builds Android and PSP packages. Release assets are intended to include `cpusim-android.apk`, the Android bundle, `cpusim-psp.zip` and `update-manifest.json`. The manifest includes commit identity, package URLs and SHA-256 checksums. The Android updater restricts downloads to `github.com/mgood7124/cpusim` release URLs and explains that a checksum hosted alongside the APK is not independent publisher authentication.

CI creates a random password and publishes it with an AES-256 encrypted keystore in the dedicated prerelease `cpusim-signing-key`. The password and keystore are intentionally PUBLIC: anyone can recover the signing key and sign an APK that Android regards as having the same signing identity. This accepts copying and impersonation risk; the signing identity and repository download URL do not prove that a particular APK was built or published by mgood7124. Do not install APKs from untrusted sources. Replacing the key may prevent existing installations from accepting updates and may require reinstalling.

## Known limitations

- The feature matrix above is the authoritative per-device inventory; frontend gaps are explicit and should be updated whenever a feature changes.
- Android's workspace is not yet a full drag-and-drop gate palette or hierarchical chip editor.
- PSP is currently a compact controller-driven sample-circuit editor, not a full visual circuit designer.
- Custom-chip instances are flattened into ordinary gates and wires. There is no visual grouping, chip boundary/pin layout, resize/reflow or dedicated chip editor.
- PSP viewport navigation is not persisted with the project.
- The core uses fixed-capacity storage (128 gates/256 wires); labels are limited to 23 visible characters.
