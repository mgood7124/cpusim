#ifndef CPUSIM_HELP_H
#define CPUSIM_HELP_H

/* Shared, platform-neutral user documentation. Keep claims aligned with the
 * implemented core and frontend feature matrix. */
typedef struct {
    const char *id;
    const char *title;
    const char *summary;
    const char *details;
    const char *android_status;
    const char *psp_status;
} CsHelpEntry;

static const CsHelpEntry cs_help_entries[] = {
 {"simulation.run","Run / pause","Continuously advance the circuit simulation.",
  "WHAT IT DOES\nStarts or pauses repeated simulation ticks. Each tick evaluates the circuit using the selected execution plan.\n\nWHEN TO USE IT\nUse Run to observe changing signals and clock-driven circuits. Pause before making controlled edits or inspecting a particular state.\n\nHOW IT WORKS\nThe frontend schedules calls into the shared portable simulation core. The core owns circuit evaluation; the frontend controls when ticks are requested.\n\nSIMULATION EFFECTS\nRunning advances tick count, signal values and reverse history. Breakpoints and watchpoints can stop continuous execution.\n\nLIMITATIONS\nThe current frontends use frame/time-based stepping and do not expose a configurable scheduler yet.",
  "Available","Available"},
 {"simulation.step","Single step","Advance the simulation by exactly one tick.",
  "WHAT IT DOES\nExecutes one simulation tick and returns control to the editor.\n\nWHEN TO USE IT\nUse this to inspect signal propagation, verify a gate, or debug a circuit deterministically.\n\nHOW IT WORKS\nThe frontend calls the shared core's single-step operation. The core updates values and records reverse history.\n\nSIMULATION EFFECTS\nTick count advances once. Breakpoint/watchpoint stop information is updated.\n\nLIMITATIONS\nA single step is one engine tick, not necessarily one visible gate transition.",
  "Available","Available"},
 {"simulation.reverse","Reverse step","Restore the previous recorded simulation state.",
  "WHAT IT DOES\nMoves the simulation back by one recorded tick.\n\nWHEN TO USE IT\nUse it to examine the state immediately before an unexpected output or debugger stop.\n\nHOW IT WORKS\nThe core restores the prior packed gate-value snapshot from its bounded reverse-history buffer.\n\nSIMULATION EFFECTS\nSignal values and tick position move backward. Circuit edits and project structure are not undone by reverse stepping.\n\nLIMITATIONS\nHistory is finite; it does not provide unlimited time travel or replace editor undo/redo.",
  "Available","Available"},
 {"debug.breakpoint","Breakpoints","Stop continuous execution when a selected gate is reached.",
  "WHAT IT DOES\nMarks a gate as a breakpoint target.\n\nWHEN TO USE IT\nUse breakpoints to stop simulation at an important logic point without manually watching every tick.\n\nHOW TO USE IT\nSelect a gate, open the Debugger menu and toggle its breakpoint. Run the simulation.\n\nINTERNAL BEHAVIOUR\nThe core checks breakpoint markers during simulation and reports a stop reason and gate index to the frontend.\n\nLIMITATIONS\nBreakpoint controls are exposed on Android. The PSP frontend currently does not expose them.",
  "Available","Not exposed in PSP UI"},
 {"debug.watchpoint","Watchpoints","Stop when a selected gate reaches its configured watched value.",
  "WHAT IT DOES\nAssociates a watched value with a selected gate and reports when the condition is met.\n\nWHEN TO USE IT\nUse a watchpoint when you care about a particular signal becoming 0 or 1.\n\nHOW TO USE IT\nSelect a gate and toggle its watchpoint in the Debugger menu. The current gate value is used as the watched value by the present frontend.\n\nINTERNAL BEHAVIOUR\nThe core evaluates watchpoint conditions and exposes a stop reason and gate index.\n\nLIMITATIONS\nThe current UI does not yet provide a separate arbitrary target-value editor. PSP does not expose watchpoint controls.",
  "Available","Not exposed in PSP UI"},
 {"optimization.levels","Optimization levels","Choose the compile-time simplification strategy used by the engine.",
  "WHAT IT DOES\nMinimal uses the existing cached safe logic-fusion strategy. Advanced additionally performs conservative Redpiler-inspired graph analysis, including link normalization, constant propagation, Boolean identity reductions, double-inversion elimination and structural common-subexpression coalescing.\n\nWHEN TO USE IT\nUse Minimal for low compile overhead and predictable baseline behaviour. Use Advanced when circuits are larger or contain repeated combinational logic.\n\nHOW IT WORKS INTERNALLY\nOptimization runs when the execution plan is rebuilt after graph changes, not on every simulation tick. Gate order and visible gate records are retained.\n\nSIMULATION EFFECTS\nAdvanced can reduce redundant work while preserving the current observable gate values and tick ordering.\n\nLIMITATIONS\nDead-gate pruning, unreachable-output removal, stateful-node merging, nested-template optimization and JIT compilation are not implemented by this optimizer yet. Profiling controls are core APIs and are not currently exposed in either frontend.",
  "Core API available; setting not exposed in UI","Core API available; setting not exposed in UI"},
 {"editing.groups","Chip containers","Group selected gates visually; this is not yet a reusable chip instance.",
  "WHAT IT DOES\nCreates a named visual container around a selection. It helps organize a circuit and can be moved or ungrouped using the available editor operations.\n\nWHEN TO USE IT\nUse groups to organize related logic while designing larger circuits.\n\nIMPORTANT DISTINCTION\nA visual group is not the same as a reusable custom-chip definition. The portable core has a limited custom-chip instancing API, but full nested reusable-chip authoring and pin-mapping workflows are not yet implemented in either frontend.\n\nSIMULATION EFFECTS\nGrouping is organizational and does not create a separate simulation engine or independent state boundary.\n\nLIMITATIONS\nThe current group UI does not provide reusable chip interfaces, recursive nested definitions, or copy-on-write instance editing.",
  "Visual grouping available; reusable chip authoring incomplete","Visual grouping available; reusable chip authoring incomplete"},
 {"project.save","Save / load project","Persist circuit structure and supported project metadata.",
  "WHAT IT DOES\nSaves the current circuit to the platform's project file and restores it later.\n\nWHEN TO USE IT\nSave before experimenting with major edits or changing devices.\n\nHOW IT WORKS\nBoth frontends call the portable core serialization API, so the circuit format and core data are shared.\n\nPLATFORM DIFFERENCES\nAndroid stores the current project in app-private storage. PSP uses a fixed Memory Stick path: ms0:/PSP/GAME/CPUSIM/circuit.cps.\n\nLIMITATIONS\nPSP currently has no file picker. Not every frontend-only view state is persisted.",
  "Available; app-private file","Available; fixed Memory Stick path"},
 {"editing.placement","Grid placement","Place and move gates on a 20-unit grid without overlap.",
  "WHAT IT DOES\nUses a 20-world-unit grid for cursor movement and gate placement. Invalid overlapping or over-capacity placement is rejected and previewed in red; valid placement is previewed in green.\n\nWHEN TO USE IT\nUse the grid to keep circuits aligned and readable, especially when wiring larger layouts.\n\nHOW IT WORKS\nThe frontend snaps positions to grid coordinates and checks the proposed gate bounds against existing gates before committing.\n\nPLATFORM DIFFERENCES\nAndroid supports touch dragging, panning and pinch zoom. PSP uses the D-pad for grid movement and the analog stick for panning.\n\nLIMITATIONS\nThe current core has fixed gate/wire capacities documented in the project README.",
  "Touch and D-pad controls","D-pad and analog controls"}
};
#define CS_HELP_COUNT ((int)(sizeof(cs_help_entries)/sizeof(cs_help_entries[0])))
#endif
