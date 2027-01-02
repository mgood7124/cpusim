# Vector library optimization guide

This document describes the vector library's performance model, available optimizations, trade-offs, and practical profiling/debugging workflow. It is intended to evolve alongside the implementation. Claims labelled **implemented** describe current code; **planned** items are recommendations, not existing guarantees.

## Performance goals

- Keep frame cost predictable on Windows, Android, and the memory-/bandwidth-constrained PSP.
- Make font-size changes and scrolling reuse cached glyph resources.
- Avoid work for content outside effective clipping rectangles.
- Batch compatible glyph draws and keep allocations out of hot frame paths.
- Measure CPU layout, glyph preparation, uploads, GPU submissions, and overdraw separately.
- Prefer bounded memory and explicit limits over unbounded caches or queues.

A 60 FPS target gives a 16.67 ms frame budget. It is not a universal guarantee: the supported visible-glyph count, font complexity, display resolution, and platform GPU must be benchmarked and documented.

## Text visibility and clipping

### Effective clip

Use `cs_vector_push_clip` / `cs_vector_pop_clip` for nested containers. Each pushed rectangle is transformed into canvas coordinates and intersected with the previous clip. A scroll view should update its transform and clip every frame; this changes visibility without changing glyph identity or SDF contents.

**Important:** queued text commands capture their transform and clip at submission time. When scrolling, submit commands with the current scroll transform and clip for that frame. Do not reuse stale queued commands across scroll positions unless their captured state is deliberately updated.

### Culling levels

1. **Command culling:** reject a whole text run when its conservative transformed bounds do not intersect the effective clip. This is the cheapest option for long off-screen labels and paragraphs.
2. **Glyph culling:** test each shaped glyph's transformed ink bounds. Skip invisible glyphs while retaining advances, offsets, kerning, and shaping positions. This permits progressive culling down to the last visible character.
3. **Raster/SDF avoidance:** ideally perform the glyph visibility test using cached or outline-derived glyph metrics *before* rasterization/SDF generation. A post-raster glyph test still saves atlas lookups, vertex generation, and GPU work, but not glyph preparation.
4. **GPU clipping:** retain partially intersecting glyphs and let the backend scissor clip the pixels. Never discard a glyph merely because part of its quad lies outside the clip.

The vector path now supports **pre-SDF glyph culling** when a font face supplies the optional `CsFontFace.metrics` callback. `cs_font_draw_utf8_visible` tests metric-derived ink bounds before a cache miss can rasterize a glyph or generate its SDF. Faces without metrics retain the safe fallback: their glyphs are prepared and then checked in the vector SDF callback. The vector layer also performs conservative whole-run rejection when metrics are available, before drawing the run. Text advancement and shaping continue even when individual glyphs are skipped. Direct SDF draws are clip-tested. For the strongest benefit, font adapters should implement `metrics` from outline/font tables without rasterizing.

### Scrolling

Scrolling should change only the transform/clip and the visible glyph set. Reuse glyph SDFs and atlas entries. For small scroll deltas, consider incremental visibility windows or row/line caches, but compare their bookkeeping cost against a simple linear glyph-bound scan. A linear scan is often preferable for short labels; indexed line/cluster ranges become attractive for long documents and large lists.

### Text shaping correctness

Cull shaped glyphs, not UTF-8 bytes. Keep shaping and pen advancement intact for ligatures, combining marks, bidirectional text, fallback faces, and kerning. A glyph may extend beyond its advance box; culling must use its ink bounds, not just the pen position. Avoid splitting a shaping cluster if doing so changes visual output.

## Choosing rendering and batching strategies

| Technique | Prefer when | Trade-offs |
|---|---|---|
| Immediate glyph submission | Few glyphs, simple backend, debugging | More driver calls; simplest ordering |
| SDF glyph batching | Many glyphs share atlas/state | Queue memory and flush complexity; preserve draw order where alpha blending requires it |
| Whole-run culling | Long runs entirely outside a viewport | Needs conservative run bounds; avoid measuring by generating uncached SDFs |
| Per-glyph culling | Text partially crosses viewport or scrolls | CPU bounds tests; saves atlas/backend work |
| GPU scissor only | Most content is visible or CPU bounds cost dominates | Still submits invisible glyph quads |
| CPU culling + scissor | Large text surfaces, scrolling, constrained hardware | Usually best balance; keep clip coordinate spaces consistent |
| Cached layout | Static/repeated text and frequent scroll/scale | Invalidation complexity for text/font/style changes |
| Re-shape each frame | Short dynamic labels or changing scripts | Simpler; allocations and shaping cost can dominate |
| SDF | Broad size range with reusable glyph fields | Quality degrades at extreme magnification; padding/range must be selected |
| MSDF | Large magnification and sharp corners | More channels, memory, generation and shader complexity |
| Atlas | Many glyphs, low texture-bind budget | Fragmentation/eviction and upload policy complexity |
| Separate textures | Few large/rare glyphs or isolated assets | More texture changes and resource management |

## Allocation and memory discipline

- Reserve bounded command and glyph buffers during canvas creation.
- Avoid allocating per glyph or per frame. Reuse shaping scratch buffers and batch storage.
- Bound glyph caches and define eviction policy; report cache bytes, hits, misses, and evictions.
- Keep atlas dimensions, padding, maximum glyph dimensions, and reset/eviction policy explicit.
- Do not clear/repack an atlas while pending vertices still reference its previous contents.
- Upload dirty atlas regions rather than the entire atlas when supported.
- On PSP, account for texture alignment, cache writeback, EDRAM/RAM residency, and the cost of CPU-side hashing. Stable font-face/glyph IDs are preferable to hashing full bitmap pixels every frame.

## Geometry and draw-call optimization

- Batch by compatible texture, shader, blend mode, and clipping state.
- Preserve painter's order for translucent UI; only reorder opaque independent primitives when correctness is proven.
- Use conservative transformed AABBs for CPU visibility tests under rotation/shear.
- Avoid per-call temporary arrays; use reusable scratch storage or caller-provided buffers.
- Keep debug overlays disabled in release profiling runs.

## Profiling workflow

1. Build the same revision and configuration for Windows, Android, and PSP.
2. Measure a baseline with identical text, viewport, scale, and scroll trajectory.
3. Record median, 95th percentile, and worst frame time over a fixed warm-up and capture interval.
4. Separate layout/shaping, glyph cache lookup, SDF generation, atlas upload, CPU culling, draw submission, and GPU time.
5. Repeat with text fully visible, fully outside, crossing one edge, rapid scrolling, nested clips, and large font scaling.
6. Compare cold-cache and warm-cache runs. A warm scroll/scale test should not regenerate SDFs.
7. Profile release builds on actual target hardware; desktop emulation is not a PSP performance substitute.

At 60 FPS, the frame budget is 16.67 ms. Report dropped frames and percentile times, not only average FPS. Test a declared visible-glyph workload and disclose when it exceeds the target.

## Debugging techniques

- Use layout boxes to inspect component bounds and clipping relationships.
- Use the overdraw overlay as a heuristic only: intersecting bounding boxes are not proof of actual pixel overdraw.
- Compare clip rectangles before and after nested push/pop and scroll updates.
- Temporarily color visible, culled, and partially clipped glyphs differently in a diagnostic build.
- Log glyph-cache hit/miss/eviction counts and SDF generation counts; a scroll-only test should have zero new SDF generations after warm-up.
- Check for stale queued commands capturing an old transform or clip.
- Verify rotated/scaled text with conservative AABBs and backend scissor rectangles.
- Test empty clips, zero-sized rectangles, deeply nested clips, UTF-8 replacement characters, fallback fonts, combining marks, ligatures, and RTL text.
- Keep diagnostics bounded and compile or disable expensive pairwise overdraw analysis in performance builds.

## Current implementation notes and limitations

- Nested vector clips are maintained in a fixed-depth stack.
- Text batching has bounded command, byte, and glyph capacities.
- Per-glyph visibility is checked in the vector SDF callback before batching/backend submission.
- Direct SDF draws now respect the active clip.
- Debug stats expose command and glyph visibility counts.
- The font cache and shaping scratch allocation are not yet fully bounded/allocation-free.
- Glyph visibility currently happens after the font system has obtained/generated the SDF. Pre-SDF metrics-based culling remains required for the strongest CPU saving.
- The current font-face rasterizer still supplies bitmap coverage at a fixed base pixel height; the metrics callback permits outline-derived bounds but does not itself provide vector outlines.\n- SDF generation now uses a two-pass squared Euclidean distance transform rather than a per-pixel neighbourhood search. This changes generation from radius-dependent neighbourhood work to linear work in glyph pixel count, at the cost of temporary buffers on cache misses.
- The PSP atlas backend must be connected to the active vector text path before PSP UI text benefits from these optimizations.

Update this document whenever an optimization is added, removed, or benchmarked. Distinguish measured results from estimates and architectural intentions.
