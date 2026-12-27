# CPUSim — portable 2D logic simulator

A lightweight digital logic sandbox targeting Android 7.0 (API 24+) and PlayStation Portable custom firmware.

## Architecture

The portable C++11 core uses fixed-size storage for constrained devices. It provides AND, OR, XOR, NOT, NAND, NOR, input, output and clock components, editable 2D positions, wires, deterministic tick evaluation, bounded reverse-step history, and tick counters.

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

GitHub Actions builds Android and PSP packages. A single concurrency group with `cancel-in-progress: true` cancels older runs when a newer commit arrives; branch-head checks prevent stale commits from publishing. Release assets include `cpusim-android.apk`, the Android bundle, `cpusim-psp.zip`, and `update-manifest.json`. The manifest includes commit identity, package URLs and SHA-256 checksums. To enable release publishing and Android in-app updates, configure repository Actions secrets `ANDROID_KEYSTORE_BASE64`, `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS`, and `ANDROID_KEY_PASSWORD` with a persistent Android signing keystore. Without these secrets, CI still produces a debug APK artifact but intentionally skips release publication so users are not offered an APK that cannot update an existing installation.

## Current limitations

The Android frontend is an initial functional shell, not a full drag-and-drop circuit editor. The PSP frontend remains a basic controller-driven demo. Custom-chip instances currently expand into ordinary gates and wires; a visual hierarchy editor, chip pin editor, persistent project format, richer breakpoints/watchpoints and full PSP update client remain future work. SPS is a frontend measurement and should be measured over a rolling wall-clock interval; simulated tick frequency is separate.
