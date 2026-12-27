# CPUSim — portable 2D logic simulator

A lightweight digital logic sandbox targeting Android 7.0 (API 24+) and PlayStation Portable custom firmware.

## Architecture

The portable C++11 core uses fixed-size storage for constrained devices. It provides AND, OR, XOR, NOT, NAND, NOR, input, output and clock components, editable 2D positions, wires, deterministic tick evaluation, bounded reverse-step history, gate breakpoints and value watchpoints. The portable versioned project format saves gate types, positions, connections, current values and debugger markers, and validates loaded files before replacing the live circuit.

Reusable circuits can be authored as a separate `CsSim` definition and instantiated with `cs_add_custom_chip`. The instance copies its internal gates and wires into the destination circuit, maps its input pins to existing source gates, and returns the instantiated output gate IDs. Since the result is flattened, nested definitions can be composed without runtime heap allocation.

## Android application

The Android project is in `platform/android`. It targets API 24+, uses a Java Canvas frontend and the shared C++ engine through JNI. The current starter UI demonstrates a small editable-by-controls logic circuit with input toggles, run/pause, step, reverse and reset. On startup it checks the latest GitHub release, downloads the standalone APK only after user confirmation, verifies SHA-256, and hands installation to Android's package installer. Android may require the user to allow installs from this source. The updater is enabled only in APKs signed with the repository's stable release key; development/debug APKs deliberately disable it.

Build locally with Android SDK/NDK and Gradle 8.7:
```sh
cd platform/android
gradle assembleDebug
```

## PSP

Install [pspdev](https://github.com/pspdev/pspdev), then run `make` in `platform/psp`. The native shell uses PSP controller and framebuffer APIs and builds `EBOOT.PBP`. Use the analog stick to pan the circuit, L/R triggers to zoom (40–250%), and the visible 20-world-unit dot grid as an alignment reference. Hold SELECT and press a D-pad direction to move the selected gate by one 20-world-unit grid interval; movement snaps the gate to the grid first. Without SELECT, LEFT/RIGHT selects a gate and UP/DOWN toggles a selected input. Press TRIANGLE while a gate is selected to open the custom on-screen name keyboard; use the D-pad to select characters, CROSS to insert, CIRCLE to delete, START to accept, and TRIANGLE to cancel. This keyboard edits the selected gate's label locally and does not invoke the PSP system keyboard.

## Tests

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Releases and update feed

GitHub Actions builds Android and PSP packages. A single concurrency group with `cancel-in-progress: true` cancels older runs when a newer commit arrives; branch-head checks prevent stale commits from publishing. Release assets include `cpusim-android.apk`, the Android bundle, `cpusim-psp.zip`, and `update-manifest.json`. The manifest includes commit identity, package URLs and SHA-256 checksums. The Android updater restricts downloads to `github.com/mgood7124/cpusim` release URLs and explains that a checksum hosted alongside the APK is not independent publisher authentication. CI generates a cryptographically random password on first key creation and publishes it as `cpusim-signing-password.txt` alongside the AES-256 encrypted keystore in the dedicated prerelease `cpusim-signing-key`. Later builds restore both assets and reuse the same signing identity. The password and keystore are intentionally PUBLIC: anyone can download them, recover the signing key, and sign an APK that Android will regard as having the same signing identity. This project accepts that copying and impersonation risk; the signing identity and repository download URL do not prove that a particular APK was built or published by mgood7124. Do not install APKs from untrusted sources. Existing installations signed with a previous key may not accept updates if the signing identity is replaced. For migration from the older secret-based setup, configure `CPUSIM_KEYSTORE_PASSWORD` once so CI can decrypt the existing keystore, rotate it to a generated password, and publish both assets; after migration the secret is no longer needed. If no signing backup exists, CI creates a new random identity and publishes it.

## Current limitations

The Android frontend now has a pannable, pinch-zoomable 2D workspace with a 20-pixel placement grid, but it is not yet a full drag-and-drop palette or hierarchical chip editor. The PSP frontend is a compact controller-driven editor/demo with gate renaming via its custom on-screen keyboard; it is not yet a full visual circuit designer. The shared core has fixed capacities of 128 gates and 256 wires, and gate labels are limited to 23 visible characters plus the terminator.

There is no enforced logical grid size in the core: gate positions are pixel coordinates. Android snaps gate moves and new placements to a 20-pixel visual grid; panning and pinch zoom are frontend viewport transforms and do not alter saved circuit coordinates. The PSP view is a fixed 480x272 framebuffer; objects outside that viewport are clipped. The PSP viewport now supports a zoom-aware 20-world-unit dot grid, analog-stick panning and L/R-trigger zoom (40–250%), and supports discrete grid-snapped gate movement with SELECT+D-pad, but still has no automatic layout, collision avoidance, or drag-to-place editor. PSP viewport navigation is not yet persisted with the project. Android's current starter screen also does not yet provide a flexible chip-grid workspace. A custom-chip instance is flattened into ordinary gates and wires rather than displayed as a single grouped block; visual hierarchy, chip boundary/pin layout, resize/reflow, and a dedicated chip editor remain future work. Richer watchpoint controls and a full PSP update client are also not implemented. Android save/load controls persist the current project in the app-private files directory. SPS is a frontend measurement and should be measured over a rolling wall-clock interval; simulated tick frequency is separate.
