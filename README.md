# CPUSim — portable 2D logic simulator

## Windows x64 desktop build

The Windows x64 package is a native WPF desktop application backed by the shared C++ simulation core. It provides a resizable vector-rendered circuit surface, Open/Save for `.cps` projects, single-step, continuous run/pause and reset controls, plus live tick/gate/wire counters. WPF redraws the retained vector scene on resize rather than scaling a captured bitmap. The package is self-contained for .NET 8 and includes the native simulator DLL. Launch `CPUSim.exe` from the extracted folder.

CPUSim targets Android 7.0 (API 24+) and PlayStation Portable custom firmware (PSP CFW). Both frontends use the same portable C++11 simulation engine and the same project file format. A feature being absent from a frontend does not necessarily mean the engine cannot do it: the frontend must also provide controls, rendering, storage access and platform integration.

## Shared architecture and compatibility policy

The simulation rules and circuit data model live in `core/`. Android JNI and the PSP native frontend call that same core; platform-specific code is limited to presentation, input, storage and operating-system integration. Keep simulation behavior in the core wherever possible. When a feature genuinely needs different device interaction, implement equivalent operations using the device's natural controls and document any remaining gap here and in the UI.

The core provides:
- Input, output, AND, OR, XOR, NOT, NAND, NOR and clock gates.
- Gate positioning/removal, two-input wire connections and deterministic tick evaluation.
- Bounded reverse-step history (256 states), bit-packed to one bit per gate (4 KiB at maximum capacity), breakpoints and value watchpoints.
- Versioned project save/load with validation before replacing the live circuit.
- Reusable custom-circuit instancing via `cs_add_custom_chip`; template deduplication uses directed graph isomorphism (not gate-array order), preserves ordered input/output pins and fan-out, and ignores names/coordinates. Editing is copy-on-write; committing an edit reuses any graph-equivalent template and reclaims unused templates, so later edits can converge on a previously edited definition. Visual nested containers can be created from selected gates, saved with parent relationships, and rendered on both devices. Runtime gate, wire and group records use compact 8/16-bit fields while the portable save format remains field-serialized with 32-bit values. Safe single-use AND/NAND/OR/NOR + NOT pairs are fused automatically by the engine. The core also provides Minimal (default) and Advanced optimization levels. Advanced compiles a compact execution plan with conservative Redpiler-inspired identity reduction, constant folding, double-inversion elimination and common-subexpression coalescing, while preserving visible gate values and original tick order. Optional profiling counters are disabled by default and report ticks, gates, logic operations, custom-chip executions, fusion operations, plan rebuilds, optimized nodes, constant folds, coalesced nodes and normalized links. `cs_run_ticks` provides deterministic benchmark batches for platform-native timing.
- Fixed capacities: 256 gates, 512 wires; gate labels up to 23 visible characters.
- Android Debugger > Optimization analysis displays current Advanced execution-plan rewrites, per-gate aliases/constants and explicit unsupported passes. The report is read-only and never deletes editor gates. Both frontends expose optimization selection in the separate Engine Configuration menu.

## Feature availability by device

| Feature | Shared engine | Android frontend | PSP frontend | Why a frontend may lack it |
|---|---|---|---|---|
| Logic gates and simulation | Yes | Yes | Yes | Same core evaluation on both devices. |
| Inputs, outputs and wire connections | Yes | Input buttons; hierarchical Edit menu connects selected source to the next free target pin | Input toggle and sequential connection via hierarchical Edit menu | Both frontends expose connection and input operations through device-appropriate controls; neither has arbitrary pin dragging yet. |
| Add gates | Yes | AND quick button plus hierarchical Edit > Add gate palette | Hierarchical Edit menu: add gate, cycle type | Android uses touch context menus; PSP uses controller navigation. |
| Grid navigation and placement | Shared coordinates | D-pad moves selected gate, otherwise cursor; long-press opens hierarchical menu; translucent green/red placement preview | D-pad moves selected gate, otherwise cursor; hierarchical menu; translucent green/red placement preview | Both reject overlapping gate movement and placement; Android touch drag and PSP controller input provide equivalent movement. |
| Move gates | Yes | Drag or D-pad, 20-unit snap; selected groups move together with D-pad | D-pad moves selected groups directly in 20-unit increments | Both reject collisions against unselected gates. |
| Workspace navigation | N/A (view state) | Drag empty space to pan; pinch zoom 35–300% | Analog stick pan; L/R zoom 40–250% | Touch gestures are not available on PSP; PSP uses its analog stick and triggers. |
| Grid | N/A (view) | Visible 20-unit dot grid and snapped placement/movement | Visible zoom-aware 20-unit dot grid and snapped selected-gate movement | Grid is a frontend alignment aid, not simulation logic. |\n| Area selection | Editor selection state | Edit > Select area, then drag a rectangle around gates | Edit > Area select: set first corner, move cursor, choose again to finish | Android uses touch rectangle; PSP uses two cursor corners. Both select fully enclosed gates. |\n| Copy/cut/paste | Gate/wire data | Edit menu clipboard commands; internal wires are preserved | Edit menu clipboard commands; internal wires are preserved | Clipboard is in-memory and device-local; cut removes selected gates and their attached wires. Paste offsets the copied group from the placement cursor. |
| Run/pause, step, reverse, reset | Yes | Yes | Yes | Controls differ by device. |
| Breakpoints | Yes | Hierarchical Debugger context menu toggles selected-gate breakpoint | Hierarchical Debugger menu toggles selected-gate breakpoint | Both frontends expose debugger marker controls in their hierarchical menus. |
| Watchpoints | Yes | Hierarchical Debugger context menu toggles selected-gate watchpoint | Hierarchical Debugger menu toggles selected-gate watchpoint | Both frontends expose watchpoint toggles; Android uses JNI to call the shared core API. Safe logic fusion is performed automatically inside the shared simulation engine and has no UI control. |
| Project save/load | Yes | App-private file, save/load buttons | Hierarchical Project menu, fixed Memory Stick path | Android uses app-private storage; PSP uses a fixed path to avoid a file-picker dependency. |
| Gate renaming | Core stores names | Not exposed in current Android UI | Edit menu + custom on-screen keyboard | PSP avoids the slow system keyboard and uses its own controller-driven text entry. |
| Custom-chip authoring and instancing | Yes | Create from selection, duplicate and two-stage copy-on-edit | Create from selection, duplicate and two-stage copy-on-edit | Both frontends share immutable acyclic combinational templates. The core flattens nested instances at authoring/commit time; interactive pin remapping is not exposed yet. |
| Release updater | No (platform service) | Startup release check, confirmation, SHA-256 check and installer handoff on release-signed builds | No updater | Android provides package-installer APIs; PSP update installation needs a separate CFW/Memory Stick workflow. |

**Important:** “Not exposed” means the current device UI does not offer the operation; it does not mean the shared engine lacks the underlying simulation capability. The reason is listed per feature above. Platform-only features (touch gestures, PSP controller navigation, Android package installation) cannot be identical in implementation, but should have equivalent user-facing outcomes where practical.

## PSP-1000 memory and capacity profile

The fixed-capacity core is tested against a conservative per-simulation-state budget: `sizeof(CsSim)` must remain at or below 160 KiB. The PSP-1000 profile has 32 MiB RAM, so this bounds the core state object to under 0.5% of that nominal memory before frontend buffers, stacks, graphics, audio, runtime libraries and other allocations. The portable stress test allocates simulation states on the heap (not the PSP UI stack), fills all 256 gate slots and 255 wires, exercises Advanced optimization, wire tracing, more than 256 ticks, and save/load at full capacity. The shared `CsSim` structure is used by Android and PSP; the budget is a regression guard, not a claim that the entire application fits in 160 KiB or that PPSSPP enforces a physical PSP-1000 RAM ceiling. The PSP frontend yields at vertical blank after each input/render cycle, preventing its polling/redraw loop from continuously saturating the CPU; continuous simulation is limited to one tick per display frame. This improves scheduling headroom and keeps input polling frame-paced, but does not make every editor operation asynchronous: the 10,000-tick benchmark, project serialization, custom-chip graph matching and some authoring operations still execute synchronously and may briefly stall on unusually complex work. Those are the next candidates for cooperative chunking or bounded work. The emulator smoke test verifies PSP-1000 model selection and performs a 90-second idle-runtime soak; automated controller-driven authoring and physical-device memory pressure still require hardware validation.

## Android

The Android project is in `platform/android`. It uses a Java Canvas frontend and JNI to access the shared C++ engine. Each Canvas frame now captures one detached core render snapshot and reads gate/wire geometry from that packed buffer, reducing repeated JNI crossings and ensuring the rendered geometry comes from one consistent simulator state. Editing and debugger actions still execute synchronously on the Android UI thread; the snapshot is a rendering boundary, not a worker-thread or locking guarantee. The PSP frontend now captures the same core snapshot once per frame and renders gate/wire geometry and tick/stop indicators from that detached copy. Capture failure pauses execution and reports a render error rather than drawing from invalid data. PSP group overlays and trace computation remain on the main thread against the live simulator; this is a consistency/performance boundary, not concurrent access or a worker-thread implementation. The current editor supports circuit rendering, input toggles, run/pause, step, reverse, reset, adding gates, connecting a selected source to the next free target pin, dragging and area-selecting gates, copy/cut/paste (including internal connections), pan/zoom, breakpoints, watchpoints, and save/load. The D-pad moves a selected gate in 20-unit increments, or moves the placement cursor when nothing is selected. Long-press a gate or empty workspace to open a hierarchical context menu for selection, gate creation, connections, debugger controls, simulation and project files. Placement and movement reject gate overlap; the placement cursor previews valid locations in translucent green and blocked locations in red. The startup updater is enabled only for release-signed builds. It asks before downloading, checks the APK SHA-256 against the release manifest, and hands installation to Android's package installer; Android may require permission to install from this source.

Build locally with Android SDK/NDK and Gradle 8.7:
```sh
cd platform/android
gradle assembleDebug
```

## PSP

Install [pspdev](https://github.com/pspdev/pspdev), then run `make` in `platform/psp`. The native shell builds `EBOOT.PBP` and currently demonstrates a sample circuit. Controls: analog stick pans, L/R zoom (40–250%), D-pad always moves a 20-world-unit grid cursor independently of selection; Edit circuit > Select gate at cursor explicitly selects the gate under the cursor; When a gate is selected, D-pad moves it directly in 20-unit increments; with no selection, D-pad moves the placement cursor. All non-navigation operations are grouped in a hierarchical controller menu opened with SELECT+START. Simulation contains run/pause, step, reverse and reset; Edit circuit contains area selection (set the first cursor corner, then set the opposite corner), copy/cut/paste, add gate, cycle gate type, connect selected gate to the next gate, toggle selected input and rename; Debugger contains breakpoint/watchpoint and profiling controls; Engine Configuration switches Minimal/Advanced optimization; Project files saves/loads `ms0:/PSP/GAME/CPUSIM/circuit.cps`. Menu navigation uses D-pad, CROSS selects and CIRCLE returns. Rename opens the custom on-screen keyboard; D-pad selects characters, CROSS inserts, CIRCLE deletes, START accepts, TRIANGLE cancels. The keyboard does not invoke the PSP system keyboard.

The PSP framebuffer is 480×272. Content outside the viewport is clipped. The grid is drawn only for visible intersections. Gate placement uses a grid-snapped ghost preview: valid locations are translucent green, while overlapping or capacity-blocked placements are translucent red and cannot be committed. The PSP D-pad always moves the grid cursor in 20-world-unit increments; when a gate is selected, D-pad moves that gate; when no gate is selected, it moves the placement cursor. The PSP clipboard is held in memory for the current session and preserves selected gate labels, values, debugger markers and internal wires. The PSP editor supports reusable chip creation from a selected combinational region, duplication from a CUSTOM output proxy, and two-stage copy-on-edit. The flow requires explicit INPUT/OUTPUT interface gates and matching ordered pin counts; nested CUSTOM gates and interactive pin remapping are not supported. PSP project save/load uses a fixed Memory Stick path rather than a file picker. Reasons and corresponding Android availability are listed in the matrix above.

## Contextual help and feature documentation

Both frontends expose a shared help catalog from `core/help.h`. Open **Help and feature information** from the Android workspace context menu or the PSP SELECT+START hierarchical menu. Each entry includes a concise summary, detailed explanation, usage guidance, internal behaviour, simulation effects, limitations and explicit Android/PSP availability. The registry is shared so platform descriptions remain consistent. Documentation must describe implemented behaviour; planned or unavailable features are labelled as such. Add a registry entry whenever a new user-facing feature or setting is introduced, and update its platform status whenever frontend support changes.

Current help entries cover simulation run/step/reverse/reset, gate types, gate selection and movement, wire connections, clipboard editing, breakpoints, watchpoints, optimization levels and profiling, visual chip containers, the core custom-chip instance API, project save/load and grid placement. The PSP help topic list scrolls through the shared catalog; Android presents the full catalog in a scrollable dialog. This is the initial documentation foundation; add or update an entry whenever a user-facing feature changes.

## Profiling and optimization

Use `cs_set_optimization_level` with `CS_OPTIMIZE_MINIMAL` or `CS_OPTIMIZE_ADVANCED`. Minimal retains the cached logic-fusion strategy. Advanced compiles a compact execution plan and applies conservative Redpiler-inspired passes: live-link deduplication, identity reduction (A AND A / A OR A), constant propagation/folding (including A XOR A), NAND/NOR reductions, double-inversion elimination and common-subexpression coalescing for equivalent pure combinational nodes. It preserves gate order and retains visible gate records so reverse history, breakpoints, watchpoints and inspection remain valid. It does not yet prune visible dead gates or merge stateful logic. Enable counters with `cs_set_profiling`, read them with `cs_profile_get`, and clear them with `cs_profile_reset`. Advanced-mode counters include optimized nodes, constant folds, coalesced nodes and removed duplicate/stale links, making the compiler's benefit measurable. `cs_run_ticks` runs a fixed batch; PSP/Android frontends should time the whole batch with their native timer, not time individual gates. Both Android and PSP expose optimization selection under Engine Configuration and profiling enable/view/reset under Debugger.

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
- Android and PSP now expose reusable chip authoring from a selected combinational subgraph and duplication of existing chip instances. This is a first authoring workflow, not yet a complete hierarchical chip editor.
- PSP remains a compact controller-driven editor; Android has a touch workspace and context menus.
- Visual groups remain organizational containers. Reusable chip templates are separate immutable definitions stored once and shared by instances. The authoring flow requires selected INPUT/OUTPUT interface gates, complete selected dependencies and topological gate order. CLOCK, feedback, nested CUSTOM gates and interactive pin remapping are not supported. Copy-on-edit is available in both frontends as a two-stage action: select a CUSTOM output proxy and start Replace chip definition, then select a replacement region with the same ordered interface and invoke Replace again. Other instances remain unchanged. The source circuit is retained when its first reusable instance is created.
- PSP viewport navigation is not persisted with the project.
- The core uses fixed-capacity storage (128 visible gates/256 visible wires, 128 shared template gates, 16 templates, 32 instances and 256 input/output bindings); labels are limited to 23 visible characters. Runtime coordinates are signed 16-bit values (-32768 to 32767); save fields remain 32-bit. Reverse history stores 128 gate values in 16 bytes per tick (4 KiB for 256 ticks). Custom-chip instances share immutable combinational templates, with compact per-instance input/output bindings and output proxy gates; repeated instances do not duplicate internal gate logic. Acyclic combinational definitions only are accepted, allowing internal values to be recomputed each tick and preserving the existing 4 KiB reverse history. Safe single-use AND/NAND/OR/NOR + NOT pairs are fused automatically by the engine using a cached execution plan rebuilt only after graph changes; gate IDs and intermediate values remain observable.


## Contextual action descriptions

Android menu actions display concise descriptions alongside their names. Each major menu category also provides a direct More info entry that opens the relevant detailed shared help topic. PSP displays an explanation for the highlighted action; press TRIANGLE to open the matching detailed topic, and use D-pad Up/Down to scroll through it. Device availability remains visible in the help detail view.

Visual grouping is distinct from reusable chip authoring. Both frontends now offer Create reusable chip from selection and Duplicate chip instance; the shared core validates the selection and stores a reusable immutable combinational template. The source gates remain editable. Limitations and required interface-gate selection are documented in the shared help topic.

Descriptions should be updated whenever an action's behaviour changes. Detailed documentation remains in the shared `core/help.h` catalog so both frontends use the same source of truth.


### Searching help

Android's help catalog includes a live search field that matches topic titles, summaries, detailed explanations and platform-availability text. On PSP, open Help and feature information, press SQUARE to open the built-in on-screen keyboard, and enter a search term. Search matches topic titles, summaries, detailed explanations and platform-availability text without using the slow system keyboard. L/R can additionally filter by initial letter; START clears both search and letter filters.

The portable test suite validates that every shared help entry has a unique ID, a title, summary, detailed explanation, both platform-availability labels, and the required purpose/limitations sections. This guards the shared documentation registry against incomplete or duplicate entries.


PSP help detail pages wrap long paragraphs to the display width instead of clipping them, and scrolling is clamped to the available text. The shared help integrity test accepts either a WHAT IT DOES or OVERVIEW introductory section while still requiring a LIMITATIONS section.


### Gate reference pages

The shared help catalog contains a dedicated reference page for every gate type (INPUT, OUTPUT, AND, OR, XOR, NOT, NAND, NOR, CLOCK and CUSTOM). Each page explains its Boolean or stateful behaviour, input requirements, practical use, simulation effects and current platform/API limitations. The portable test suite checks that all ten pages remain present and retain their required sections.


### PSP-1000 emulator validation

The GitHub Actions PPSSPP smoke test explicitly configures `PSPModel = 0`. In PPSSPP's memory-map implementation, this selects the PSP-1000's 32 MiB guest main-RAM size; `PSPModel = 1` selects the 64 MiB later-model size. This is an emulated guest RAM configuration, not a 32 MiB limit on the Linux PPSSPP process. The test launches the EBOOT as a positional game path (the current PPSSPP CLI does not accept the obsolete `--run` option), uses a dummy audio backend for headless CI, and records the emulator log as an artifact.

This improves memory-limit and model-compatibility coverage, but PPSSPP remains an emulator: it does not reproduce real PSP-1000 CPU timing, physical bus contention, flash/storage latency, display hardware, or every hardware quirk. The PSP performance benchmark runs on a private simulator copy in 256-tick batches, yielding to the normal input/render loop between batches. This avoids the previous long synchronous 20,000-tick operation freezing the frontend; the live circuit is not mutated. The PSP remains single-core, so this is cooperative time-slicing rather than parallel execution.\n\nThe smoke test is not a substitute for testing on a physical PSP-1000. PPSSPP's model setting and PSP memory sizes are documented in the [PPSSPP system settings](https://www.ppsspp.org/docs/settings/system/) and [memory reference](https://www.ppsspp.org/docs/psp-hardware/cpu/memory/).

### Rhythm8 PSP-1000 crash regression fixture

The PPSSPP job checks out the public `mgood7123/Rhythm8` mirror at a pinned revision and launches its EBOOT from a Memory Stick-style `PSP/GAME/Rhythm8` directory. It now performs an A/B comparison: `PSPModel=0` (32 MiB PSP-1000 guest RAM) and `PSPModel=1` (64 MiB later-model guest RAM). For each profile it performs independent fresh boots and captures screenshots 8, 10, 12, 15 and 20 seconds after game-ready, targeting the reported boot-to-menu crash at about 10 seconds. Every checkpoint has a dedicated PPSSPP debug log; screenshots and logs are uploaded for inspection. This compares the actual guest RAM sizes selected by PPSSPP's model configuration; it does not constrain host memory or emulate every physical PSP-1000 quirk. The 64 MiB profile is a RAM-capacity comparison, not an exact PSP Street hardware profile. Guest exception signatures are flagged, but a missing exception or screenshot does not prove compatibility. CI preserves diagnostics without blocking unrelated package validation or releases. The test does not modify or vendor Rhythm8 into this repository; it consumes the external fixture at immutable commit `055c90a35e084b94eb4d1a676b49c3a512f4acf6`, so changes to that fixture can affect future runs.


### Stability regression coverage

The portable test suite includes a 100,000-tick Advanced-optimizer soak, verifies the bounded reverse-history window after sustained execution, and checks that invalid-magic and truncated project files fail without changing the live circuit. PSP clipboard paste prevalidates capacity, gate types, coordinates, overlap and wire endpoints before mutating the active design. The PPSSPP PSP-1000 job now performs a 90-second idle-runtime soak. It does not simulate controller input; menu/editor stress and physical PSP-1000 validation remain manual release checks.
