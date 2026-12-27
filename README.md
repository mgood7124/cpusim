# CPUSim — portable 2D logic simulator

A lightweight digital logic sandbox targeting Android 7.0 (API 24) and PlayStation Portable custom firmware.

## Architecture
The portable C++11 core uses fixed-size storage for constrained PSP memory. It provides AND, OR, XOR, NOT, NAND, NOR, input, output and clock components, editable 2D positions, wires, deterministic tick evaluation, bounded state history, reverse-step, and simulation tick counters.

## Build

### Core tests
```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

### PSP
Install [pspdev](https://github.com/pspdev/pspdev), then run `make` in `platform/psp`. The native shell uses GU/controller APIs and builds EBOOT.PBP.

## Debugging
The core exposes single-step and reverse-step. A frontend should measure SPS over a wall-clock interval; SPS is a measured UI statistic, not simulated clock frequency.

## Scope
This branch establishes the portable simulation core and PSP shell. The Android Canvas frontend, hierarchical custom-chip editor/serialization, and richer probes are follow-on implementation work. The initial `CS_CUSTOM` gate type reserves the extension point for macro expansion.