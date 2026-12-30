# Android N (API 24+) application

Native Android application with a Java Canvas frontend and a shared C++11 simulation engine connected through JNI. The core simulation and project format are shared with the PSP build; frontend controls are not yet fully feature-parity.

## Build

Install Android SDK, NDK, CMake 3.22.1 and Gradle 8.7, then:

```sh
gradle -PgitCommit=local assembleDebug
```

The APK is written to `app/build/outputs/apk/debug/app-debug.apk`. GitHub Actions builds the APK for ARM64, ARMv7, x86 and x86-64.

## Included Android controls

- Touch controls for two logic inputs.
- Run/pause, single-step, reverse-step and reset.
- Circuit rendering, tick/SPS status and a 20-unit alignment grid.
- Drag gates with 20-unit snapping; drag empty space to pan; pinch to zoom.
- D-pad moves the selected gate in 20-unit increments, or moves the placement cursor when no gate is selected; touch dragging also snaps to the same grid and rejects overlap.
- Long-press a gate or empty workspace to open a hierarchical context menu: Edit circuit (select/clear, area-select by dragging a rectangle, copy/cut/paste selected gates, add any supported basic gate, connect selected source to the next free target pin, toggle selected input), Debugger (breakpoint/watchpoint), Simulation (run, step, reverse, reset), and Project files (save/load).
- Copy/paste preserves gate types, positions relative to the selection, input values and wires wholly inside the selection. Cut also removes attached wires. Clipboard data stays in memory for the current app session.
- The placement cursor is translucent green when valid and red when blocked; invalid placement is rejected.
- Save/load the current circuit in app-private storage. The portable file format preserves gate layout, connections, values and debugger markers.
- Startup release check on release-signed builds, user-confirmed APK download, repository-host restriction, SHA-256 verification and Android package-installer handoff.

Android's package installer may require permission to install apps from this source. The app does not silently install updates. A checksum from the same release is not independent publisher authentication.

## Cross-device feature availability and reasons

Both platforms use the same core for logic evaluation, gate data, stepping, reverse history, breakpoints/watchpoints and project serialization. The core also exposes `CsRenderSnapshot`, a detached, validated copy of active gates, groups, wires and tick/stop metadata. Android exposes this through `nativeRenderSnapshot`; its packed JNI layout is documented beside the bridge function. Snapshot capture must happen on the simulator-owning thread. It is a read-isolation boundary, not a mutex or permission to mutate `CsSim` concurrently. PSP should consume the same C snapshot API when its renderer is migrated; until then its existing renderer remains single-threaded. The current Android UI exposes only part of that API:

- **Not exposed on Android yet:** gate renaming, custom-chip authoring/instantiation UI, arbitrary pin selection, and a visual nested-chip editor. Group dragging with touch is still a single-gate operation; use D-pad movement for the whole selected group. Clipboard paste preserves gate labels, values, debugger markers and wires internal to the copied selection. The context menu can add all basic gate types and connect a selected source to the next free target pin. These need dedicated touch controls and editor workflows; their absence is a frontend gap, not a different simulation engine.
- **PSP-only interaction:** the custom controller-driven on-screen name keyboard and discrete SELECT+D-pad gate movement. Android uses touch drag and currently has no gate-name editor.
- **Android-only interaction/services:** pinch zoom, touch panning, APK download and package-installer handoff. PSP has no touchscreen or Android package-installer APIs; a PSP updater would need its own Memory Stick/CFW installation flow.
- **PSP frontend gaps:** add-gate, wire editing, breakpoints/watchpoints and project save/load are not yet exposed. PSP's 480×272 framebuffer and controller-only input require a compact palette, navigation and Memory Stick file-picker/confirmation flow.

See the repository root README's feature matrix for the complete current Android/PSP comparison. Update both documents whenever availability changes.

## Signing and updater

The updater is enabled only for release-signed builds. CI creates a random signing password and stores it alongside an encrypted keystore in the public `cpusim-signing-key` prerelease. Both are intentionally public, so anyone can recover the signing key and sign APKs with the same Android signing identity. This accepts copying/impersonation risk and is not proof that an APK was built by the repository owner. Do not install APKs from untrusted sources. Replacing the signing key may require users to uninstall/reinstall if Android rejects an update.

## Remaining frontend work

The Android UI still needs gate renaming, arbitrary pin selection and a custom-chip editor. These should use the shared core APIs rather than reimplement simulation behavior.

## Contextual help

Open **Help and feature information** from the workspace context menu to browse the shared documentation catalog. Each topic includes an overview, when/how to use it, internal behaviour, simulation effects, limitations and Android/PSP availability. The catalog is stored in the portable repository at `core/help.h`; update it when adding or changing user-facing features so both frontends remain consistent.
