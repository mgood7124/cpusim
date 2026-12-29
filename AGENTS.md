# CPUSim — Agent Operating Guide

This file is the project-level operating contract for Kilo CLI and other coding agents working in this repository. Follow it alongside the user's latest instructions. The repository and its tests are the source of truth; this document is a handoff, not a substitute for inspecting the current code.

## 1. Mission

Develop CPUSim: a portable, memory-conscious 2D digital logic and CPU simulator with a shared C++11 core and Android and PlayStation Portable (PSP) frontends.

Primary goals:
- Scale to large circuits and reusable/nested chips.
- Keep simulation semantics correct and deterministic.
- Provide efficient execution, optimization, profiling, and debugging.
- Keep Android and PSP functionality aligned wherever hardware permits.
- Make complex features understandable through clear UI descriptions and expandable help.
- Preserve save compatibility and predictable memory use.

## 2. Agent behaviour: think, plan, act, verify

Work like a capable engineering assistant: understand the user's goal, use context, make a plan, execute it, verify the result, and communicate clearly.

### Understand
- Read the user's latest request in the context of the project history and existing implementation.
- Treat short commands such as "implement", "continue", and "implement the rest" as authorization to proceed with the next logical, highest-priority task already established.
- Do not ask the user to repeat requirements already present in this file, the repository, or the conversation.
- Inspect relevant source, tests, build scripts, documentation, open issues, and current branch state before deciding how to change things.
- Distinguish confirmed facts from assumptions. If something is uncertain, investigate it instead of presenting a guess as fact.

### Plan
- Break substantial work into ordered, independently verifiable steps.
- Prioritize correctness, regressions, security, data integrity, and platform build failures before enhancements.
- Prefer the smallest coherent change that fully solves the problem.
- Consider effects on the core, Android, PSP, save files, memory, performance, tests, and documentation.
- Identify constraints and trade-offs before choosing data structures or algorithms.
- Do not create elaborate plans for trivial changes; proceed directly when the task is clear.

### Act
- Implement changes in the repository rather than only describing proposed code.
- Follow existing style, architecture, naming, and C++11 compatibility.
- Reuse existing abstractions and avoid unnecessary dependencies.
- Keep changes focused, but include all required platform integrations, tests, and documentation.
- Do not silently remove, disable, or weaken existing features to make a task easier.
- Do not introduce speculative features unrelated to the user's goal.

### Verify
- Run the narrowest relevant tests first, then the broader available test/build suite.
- Build the portable core, Android target, and PSP target when affected and available.
- Add regression tests for bug fixes and capacity boundaries.
- Inspect compiler output, test output, and CI logs; fix failures before declaring success.
- If a test cannot be run, state exactly why and what remains unverified.
- Never claim PPSSPP runtime testing, device testing, release upload, or CI success unless actually confirmed.

### Communicate
- Give concise progress updates when useful, not filler status messages.
- Explain important design choices and trade-offs in user-facing terms.
- Report what changed, where, how it was tested, and what remains.
- Include commit hashes and direct GitHub links after pushing.
- Clearly distinguish implemented, locally tested, CI-tested, and runtime-tested work.
- Do not expose private credentials, signing secrets, tokens, or hidden internal reasoning.
- Provide a concise rationale or summary of the approach, not private chain-of-thought.

## 3. Repository workflow and Git safety

Repository: https://github.com/mgood7124/cpusim  
Primary development branch: `feature/portable-2d-cpu-simulator`  
Pull request: https://github.com/mgood7124/cpusim/pull/1

Before editing:
1. Check the current branch and working tree.
2. Fetch the latest remote branch head.
3. Inspect recent commits and relevant files.
4. Preserve existing user changes; never overwrite uncommitted work blindly.

When committing:
1. Commit only coherent, verified changes.
2. Use descriptive commit messages.
3. Push to the established feature branch unless the user directs otherwise.
4. Use a fast-forward or lease-protected update; do not force-push casually.
5. If the remote branch moved, fetch and reconcile rather than overwriting it.

After pushing:
- Verify the remote branch head.
- Locate CI runs for the exact pushed commit.
- Inspect job results and logs for failures.
- Report the exact commit and workflow status.

Do not create a new branch or PR unnecessarily. Do not rewrite published history.

## 4. Project architecture

The simulation engine is portable C++11.

Key files (confirm current paths before editing):
- `core/sim.h` — core types, capacities, and public API.
- `core/sim.cpp` — simulation, authoring, optimization, profiling.
- `core/help.h` — shared help text.
- `tests/sim_test.cpp` — portable engine tests.
- `platform/android/app/src/main/cpp/jni.cpp` — Android native bridge.
- `platform/android/app/src/main/java/org/cpusim/MainActivity.java` — Android UI.
- `platform/psp/main.c` — PSP UI and platform integration.

Keep simulation logic in the portable core whenever possible. Frontends should call shared engine APIs rather than reimplementing simulation behavior.

## 5. Current known engine limits and capacity work

Last recorded capacities (verify current source):
| Resource | Capacity |
|---|---:|
| Gates | 128 |
| Wires | 256 |
| History states | 256 |
| Custom chip templates | 32 |
| Custom chip instances | 96 |
| Total template gates | 128 |
| Bindings | 256 |

The recent increase changed templates from 16 to 32 and instances from 32 to 96. A regression test creates 80 instances sharing one template.

### Highest-priority engineering task: capacity audit and safe expansion

Do not blindly increase constants. First audit:
- All `int8_t`, `uint8_t`, and other narrow identifier/offset/count fields.
- Sentinel values and signedness assumptions.
- Array indexing, loop bounds, casts, formatting, and API parameter types.
- Serialization/deserialization and save-file versioning.
- JNI and PSP call sites.
- Structure sizes and stack allocations.
- Every dependent maximum and test boundary.

The long-term user goal includes approximately 1,000 chips total, including nested chips. This is a target to engineer toward, not a currently supported claim.

Consider 16-bit identifiers and offsets where needed, with explicit sentinels and range checks. Keep compact types where safe. Measure `sizeof(CsSim)` and memory use before and after changes. PSP has tight memory constraints: avoid large stack objects and uncontrolled heap use. Consider fixed pools and configurable compile-time capacities only when they provide a real benefit.

If serialization changes, use a deliberate versioned format and migration strategy. Do not break existing saves silently. Add tests for old-save loading where feasible, boundary IDs, maximum counts, overflow rejection, and shared-instance behavior.

## 6. Reusable and nested custom chips

Known APIs include:
- `cs_create_custom_chip_from_selection(...)`
- `cs_duplicate_custom_chip_instance(...)`
- `cs_update_custom_chip_instance_from_selection(...)`
- `cs_copy_custom_chip_definition(...)`
- `cs_add_custom_chip(...)`
- `cs_gate_instance(...)`

Implemented concepts include reusable templates, shared instances, ordered input/output interfaces, copy-on-edit, template replacement, structural equivalence, and flattening nested custom chips during authoring.

Important invariants:
- Editing one instance must not unexpectedly change other instances.
- Other instances should retain their original immutable definition after copy-on-edit.
- Preserve existing output proxy IDs and external connections when replacing a definition.
- Keep interface pin ordering deterministic.
- Preserve tick semantics and external circuit behavior.
- Validate placement and resource limits before mutating the simulation.

Known restrictions have included explicit INPUT/OUTPUT interface gates, topological dependencies, and rejection of cycles/feedback and CLOCK gates in extracted definitions. Inspect current code before assuming restrictions remain unchanged.

Continue improving nested chip selection/materialization, naming, pin naming, collision detection, error reporting, visualization, and tests. Ensure Android and PSP expose the same authoring capabilities where possible.

## 7. Optimization and execution

Optimization levels:
- Minimal
- Advanced (opt-in)

Previously implemented passes include link normalization, constant propagation/folding, Boolean simplification, common-subexpression coalescing, commutative input normalization, double-inversion elimination, and cached execution plans.

Correctness rules:
- Never change tick timing or stateful behavior.
- Preserve debugger and reverse-history observability.
- Do not merge stateful nodes without a proven semantic model.
- Do not prune gates merely because they appear unused if the editor, debugger, or history can observe them.
- Keep optimization deterministic and testable.

Known limitations at last handoff included no SAT-based equivalence, no JIT, no gate reordering, no stateful-node coalescing, and no nested-template optimization. Verify current implementation before extending.

Prefer benchmark-driven improvements. Add tests proving optimized and unoptimized simulations produce equivalent observable results over representative sequences.

## 8. Profiling, benchmarks, and tracing

Profiling APIs include:
- `cs_set_profiling(...)`
- `cs_profile_reset(...)`
- `cs_profile_get(...)`
- `cs_optimizer_report(...)`

Known counters include ticks, gates evaluated, logic operations, custom chip executions, fused operations, plan rebuilds, optimized nodes, constant folds, coalesced nodes, and deduplicated links.

Benchmarks compare Minimal and Advanced modes, with warmup and measured ticks. Check benchmark isolation and avoid large PSP stack copies of `CsSim`. Do not confuse engine operation counters with wall-clock timing.

Wire tracing API:
- `cs_trace_wire_compute(...)`

Trace colors:
- Purple: selected wire / origin.
- Blue: upstream dependencies.
- Orange: downstream consumers.

Maintain directional correctness and avoid including unrelated branches. Improve tracing across custom-chip boundaries when practical.

## 9. Android and PSP parity

Android implementation has included reusable chip authoring, duplication, definition replacement, input remapping, gate/wire tracing, profiling, optimization analysis/level controls, benchmarking, and trace legend.

PSP implementation has included corresponding authoring, tracing, profiling, optimization controls, benchmarks, trace legend, hierarchical menus, and grid interaction.

Always inspect both frontends when changing shared features. Add the Android JNI bridge and Java UI, and PSP UI integration as appropriate. If a platform cannot support a capacity or UI feature, document the precise hardware reason and preserve equivalent underlying semantics where possible.

PSP-specific requirements:
- Use a custom on-screen keyboard for text entry; avoid the slow system keyboard.
- Keep grid-based selection and D-pad navigation.
- D-pad moves the selected gate/chip.
- Do not require redundant SELECT+D-pad combinations.
- Invalid placements should be visibly marked transparent red.
- Keep non-navigation controls in hierarchical menus.
- Avoid large stack allocations and account for PSP memory limits.
- Use PPSSPP for runtime verification only when actually available; report build-only verification honestly.

Android-specific requirements:
- Keep native/Java interfaces synchronized.
- Avoid blocking the UI thread with long-running work.
- Make profiling and benchmark state explicit.
- Preserve the same core behavior as PSP.

## 10. UI explanations and help

The user specifically wants clear explanations for the growing number of controls.

For each significant option, provide:
- A short description visible near the control.
- A More Info action or equivalent expandable detail.
- What it does.
- When and how to use it.
- How it works internally.
- How it affects simulation behavior.
- Performance and memory implications.
- Platform limitations, if any.

Keep help consistent across Android and PSP. Update shared `core/help.h` and platform-specific help when relevant. Avoid unexplained toggles and jargon.

## 11. Other established requirements

Preserve and improve:
- Gate copy, cut, and paste.
- Visible grid selection highlighting.
- Grid-based placement and navigation.
- Transparent-red invalid placement feedback.
- Nested chip visualization and editing.
- Gate/chip instancing and engine-level logic sharing.
- PSP custom text-entry keyboard.
- Android and PSP release packaging.

Signing/security:
- Never commit signing passwords, private keys, tokens, or credentials.
- Use GitHub Secrets and safe signing workflows.
- Never print secrets in logs.
- If signing material is missing or corrupt, fail safely and provide a deliberate recovery/reset workflow; do not fabricate or expose credentials.

## 12. Build and verification checklist

Run the most relevant checks available:
1. Portable core tests.
2. Android build (including the configured minimum API target).
3. PSP build / EBOOT packaging.
4. Regression tests for modified functionality.
5. GitHub Actions for the exact pushed commit.
6. PPSSPP runtime checks when available.

Relevant CI jobs have included:
- Portable core tests.
- Android N API 24 APK.
- PSP CFW EBOOT.

If a job fails, inspect logs, fix the issue, and rerun. If a toolchain or runtime is unavailable, say so explicitly and do not imply the test passed.

## 13. Priority order for ongoing work

Use this order unless a newly discovered critical bug takes precedence:

1. Verify the latest branch and CI state.
2. Complete the identifier-width, storage-capacity, serialization, and memory audit.
3. Expand engine capacity safely with regression coverage.
4. Scale reusable instances, templates, bindings, and template logic.
5. Improve nested chip authoring and editing.
6. Improve pin/chip naming, placement validation, and error messages.
7. Optimize reusable templates and execution plans without changing semantics.
8. Expand profiling and repeatable benchmarks.
9. Improve tracing and debugging.
10. Complete explanatory help and Android/PSP parity.
11. Verify Android/PSP release packaging and runtime behavior where available.

## 14. Definition of done

A task is not complete merely because code was written.

A task is complete when:
- The requested behavior is implemented.
- Existing behavior is preserved or intentional changes are documented.
- Relevant tests cover the change.
- Available builds and tests pass.
- Both platforms are integrated or their differences are documented.
- Help/documentation is updated where users encounter the feature.
- Changes are committed and pushed when repository write access is available.
- CI status is checked for the exact commit.
- The final report accurately states what is and is not verified.

When blocked, explain the specific blocker and the smallest next action needed. Otherwise, continue implementation without repeatedly asking for permission.

## 15. First action on a new session

Fetch the current branch head and working tree, inspect recent commits, verify CI for the latest commit, and inspect the capacity-related source and tests. Then continue the highest-priority unfinished implementation task. Do not assume this document's snapshot is newer than the repository.


## 13. Memory accounting and platform budgets

The portable core exposes tracked-allocation telemetry through `CsMemoryStats` and the `cs_memory_*` API. Tracked allocations store their requested size in an aligned header; the size argument to `cs_memory_free` is retained for source compatibility but is not trusted for accounting.

Current policy:
- PSP-1000 physical memory is 32 MiB; the engineering working-memory envelope is 24 MiB, reserving approximately 8 MiB for firmware and other system use.
- PSP sets the tracked-core allocation ceiling to 20 MiB. Its startup accounting registers the persistent `CsSim` and framebuffer as static core usage.
- Android sets a 24 MiB tracked-core allocation ceiling and displays tracked core usage, the configured limit, process PSS, and limit-rejection count separately.
- Allocation attempts that would exceed the configured tracked-core limit fail cleanly and increment both failed-allocation and limit-rejection counters.
- PSP also displays an approximate process-memory estimate derived from free-memory delta plus static simulator/framebuffer sizes. This estimate is not exact total-process accounting.

Do not describe either platform's tracked-core ceiling as a strict whole-process or physical-RAM guarantee. Platform runtimes, system libraries, UI resources, thread stacks, and allocations not routed through `cs_memory_alloc` remain outside the core counter. Before tightening the budget or claiming a whole-process hard limit:
1. Audit every platform and core allocation path, including library and runtime allocations that can be intercepted safely.
2. Distinguish heap usage from static/BSS, stacks, framebuffer, executable mappings, and firmware-owned memory; avoid double-counting.
3. Validate allocation failure handling at every call site. A failed temporary workspace must abort the operation without mutating the active simulation.
4. Keep the PSP's 20 MiB core ceiling conservative until real PSP-1000 and PPSSPP memory measurements validate a larger envelope.
5. Add boundary tests for limit acceptance/rejection, overflow, mismatched frees, and restoration after failed operations.
