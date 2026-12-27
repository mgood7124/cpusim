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

Install [pspdev](https://github.com/pspdev/pspdev), then run `make` in `platform/psp`. The native shell uses PSP controller and framebuffer APIs and builds `EBOOT.PBP`.

## Tests

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Releases and update feed

GitHub Actions builds Android and PSP packages. A single concurrency group with `cancel-in-progress: true` cancels older runs when a newer commit arrives; branch-head checks prevent stale commits from publishing. Release assets include `cpusim-android.apk`, the Android bundle, `cpusim-psp.zip`, and `update-manifest.json`. The manifest includes commit identity, package URLs and SHA-256 checksums. The Android updater restricts downloads to `github.com/mgood7124/cpusim` release URLs and explains that a checksum hosted alongside the APK is not independent publisher authentication. To enable release publishing and Android in-app updates, configure one repository Actions secret: `CPUSIM_KEYSTORE_PASSWORD`. On the first signed build, CI generates a long-lived RSA signing keystore and stores an GPG AES-256 encrypted backup as `cpusim-signing-keystore.jks.gpg` in the dedicated prerelease `cpusim-signing-key`. Later builds restore that exact keystore from the release asset. If the asset is missing, CI creates a new one and restores the encrypted backup; note that replacing a lost signing identity means already-installed APKs signed by the old key cannot be updated in place. The password is deliberately a GitHub secret, not a public workflow constant. Keep it stable and back it up securely. If it is not configured, CI produces a debug APK artifact and skips release publication.

## Current limitations

The Android frontend is an initial functional shell, not a full drag-and-drop circuit editor. The PSP frontend remains a basic controller-driven demo. Custom-chip instances currently expand into ordinary gates and wires; a visual hierarchy editor, chip pin editor, richer watchpoint controls and full PSP update client remain future work. Android save/load controls persist the current project in the app-private files directory. SPS is a frontend measurement and should be measured over a rolling wall-clock interval; simulated tick frequency is separate.
