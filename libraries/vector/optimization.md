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

## Rendering modes: selection, optimization, and hybrid use

A rendering mode is a choice about where geometry is represented, how it is rasterized, and which hardware path submits it. Do not select one mode for the entire application merely for consistency. Choose per layer or workload, keep coordinate/layout semantics shared, and measure the complete frame (including uploads, compositing, and synchronization).

### 1. Immediate CPU-side vector drawing

**What it is:** The UI issues vector primitives (lines, paths, rectangles, circles, and text commands) directly to the active backend as it traverses the scene. Geometry is transformed and submitted as each command is encountered rather than accumulated into a large retained batch.

**Use it when**
- The scene is small, dynamic, or interaction-heavy.
- Draw order changes frequently and the simplest correct painter's order is important.
- Debug overlays, selection handles, cursors, and temporary drag previews need immediate updates.
- You are bringing up a new platform backend and need a straightforward correctness baseline.

**Why it works:** It minimizes retained command memory and makes invalidation simple. Small scenes may not have enough primitives to justify batch construction.

**Limitations and symptoms**
- CPU time or driver-call count grows with primitive count.
- Many tiny draw submissions cause frame-time spikes.
- Repeatedly rebuilding identical paths or text layout wastes CPU time.
- A low GPU utilization reading combined with high UI-thread time often indicates submission or CPU geometry overhead.

**Optimize it**
- Cull whole objects against the clip before constructing detailed geometry.
- Reuse path/vertex scratch storage; avoid per-frame heap allocations.
- Cache static path tessellation and text layout, but invalidate on geometry/style/font changes.
- Keep transient overlays small and draw them after the main scene.
- Profile submission count and CPU time before introducing more complicated batching.

**Switch away from immediate drawing when** many compatible primitives are submitted every frame, driver overhead dominates, or repeated static content is rebuilt. Batch stable geometry or render static content to a cache. Keep immediate drawing for small dynamic overlays.

### 2. Batched vector geometry

**What it is:** Commands or vertices are accumulated and submitted in groups. A batch normally shares backend, shader/pipeline, texture, blend state, and clipping state. The current vector API includes bounded text batching and an SDF batch callback; a backend may also batch compatible primitive geometry.

**Use it when**
- Many objects share the same rendering state.
- Scrolling lists, node graphs, grids, wire networks, or dense vector diagrams produce many small draws.
- GPU/driver submission overhead is a measurable bottleneck.
- A predictable upper bound on queue memory is important, especially on PSP.

**Why it works:** It amortizes state changes and draw submission overhead, and can improve locality in CPU-side command processing.

**Limitations and symptoms**
- Batches flush when capacity or state changes; too-small batches cause excess flushes.
- Large batches increase latency and temporary memory.
- Reordering translucent commands can change visual output; painter's order must be preserved unless independence is proven.
- Capturing stale transforms or clips in queued commands creates scrolling and clipping bugs.
- A batch can be slower for tiny scenes due to command construction and copying.

**Optimize it**
- Batch by compatible texture, shader, blend mode, and clip/scissor state.
- Set realistic bounded capacities from measured peak workloads and expose flush/overflow counters.
- Store compact commands; reserve storage before the frame and avoid temporary strings/arrays.
- Flush only on capacity or incompatible state changes.
- Preserve submission order for alpha-blended UI.
- Keep scroll transform and clip state attached to the commands for the same frame.
- On tile-based/mobile GPUs, measure the effect of frequent render-target and pipeline changes rather than assuming fewer draw calls always wins.

**Switch toward immediate drawing when** batches are tiny, mostly unique in state, or command-building overhead exceeds the saved submission cost. Consider cached layers when the same batch is rebuilt unchanged over many frames.

### 3. Signed distance field text (SDF)

**What it is:** Glyph outlines are represented by a sampled scalar distance field. A shader converts distance to coverage, allowing the same cached glyph field to be drawn at multiple sizes without rerasterizing for every displayed font size. This is a text representation, not a general replacement for vector paths or bitmap images.

**Use it when**
- The same glyphs appear at many UI sizes or zoom levels.
- Text is scaled smoothly during zoom/animation.
- Glyphs are reused across frames and atlas reuse is effective.
- Memory per glyph and shader support are constrained enough that a single-channel field is attractive.

**Why it works:** A glyph's field is generated once and reused; changing display size changes quad dimensions and shader scale/threshold parameters rather than regenerating the glyph.

**Limitations and symptoms**
- Magnification beyond the encoded distance range/resolution softens edges or distorts thin features.
- Tiny text can look softer than a native hinting-aware rasterizer.
- A poor SDF generator, cache key, atlas policy, or upload path can cost more CPU time than it saves.
- SDF does not remove shaping, layout, clipping, or glyph-cache lookup costs.
- A bitmap-derived SDF is still limited by the source raster's resolution and hinting.

**Optimize it**
- Generate from vector outlines where possible; use a stable key containing font face identity, glyph ID, field type, range, and generation parameters.
- Reuse fields across display sizes; never rebuild an atlas solely because the UI font size changed.
- Cull runs and glyphs before rasterization/SDF generation using metrics and effective clip bounds.
- Use a linear-time distance transform or outline-based generator, bounded cache, preallocated scratch memory, and dirty-region atlas uploads.
- Batch glyphs by atlas and compatible shader state; preserve painter's order.
- Select padding/range for the intended magnification interval and test at minimum, normal, and maximum sizes.
- Track cache hits/misses, SDF generations, atlas evictions, bytes uploaded, batch flushes, and GPU time separately.

**Switch to MSDF when** large magnification, sharp corners, or thin geometric details visibly degrade in single-channel SDF and the extra channels, atlas memory, shader work, and generator complexity are justified. **Switch to native/hinted raster text when** the workload is mostly small fixed-size text and crisp pixel alignment matters more than arbitrary scaling.

### 4. Multi-channel signed distance field text (MSDF)

**What it is:** Multiple distance channels encode edge information, commonly preserving sharp corners more faithfully than a conventional single-channel SDF at larger scales.

**Use it when**
- Text is enlarged substantially or used in zoomable diagrams.
- Typeface corners, narrow counters, or angular shapes must remain crisp.
- The target GPU and texture budget can support the additional channels.

**Optimize it**
- Use a reliable edge-coloring generator and validate difficult glyphs, not just rounded sans-serif samples.
- Cache by face/glyph/generator parameters; keep atlas pages bounded.
- Batch by MSDF atlas and shader; do not mix SDF and MSDF entries under an ambiguous cache key.
- Use a median-of-channels reconstruction shader and tune screen-space range/derivatives for the target backend.
- Measure texture bandwidth and shader cost against the visual benefit.

**Switch back to SDF when** text is mostly moderate-size UI labels and the extra texture bandwidth/memory produces no visible benefit. Use raster text for small fixed-size labels if MSDF's shader and atlas costs dominate.

### 5. Bitmap/raster rendering

**What it is:** Content is stored or rendered as pixels at a chosen resolution. This includes raster images, pre-rendered UI layers, and fixed-size bitmap glyphs. A raster cache of vector content is also a bitmap mode, even when the source was originally vector.

**Use it when**
- Content is photographic, textured, or inherently pixel-based.
- A complex static panel is expensive to redraw and changes infrequently.
- Pixel-perfect output at a known resolution is more important than arbitrary scaling.
- The target has efficient texture blitting but limited vector/path support.

**Why it works:** Once pixels are available, drawing a cached image can be a simple textured quad or blit.

**Limitations and symptoms**
- Enlarging beyond source resolution exposes pixels or blur.
- Multiple scale variants consume memory and cache bandwidth.
- Cache invalidation is required when any baked property changes (theme, text, state, DPI, scale, or content).
- Large transparent layers can increase memory bandwidth and overdraw.

**Optimize it**
- Cache only stable subtrees; keep rapidly changing controls and selection feedback live.
- Use resolution-aware cache buckets and regenerate only when scale crosses a meaningful threshold.
- Store tightly bounded surfaces, use appropriate pixel formats, and avoid unnecessary alpha where opaque content is possible.
- Dirty-rectangle update when only a small region changes.
- Avoid repeatedly uploading identical pixels; track dirty regions and bytes.
- Profile memory bandwidth, texture upload, cache hit rate, and compositing cost.

**Switch to vector when** zooming exposes blur, many scale variants consume excessive memory, or content changes too often to amortize rasterization. Switch to SDF/MSDF for scalable text rather than enlarging bitmap glyphs. Keep photos and detailed textures raster.

### 6. Native platform rendering

**What it is:** Use platform-native drawing or widgets (for example, Windows GDI/Direct2D, Android Canvas/View, or PSP GU/debug-screen facilities) for the parts best served by that platform. Native APIs are not interchangeable and may have different font metrics, clipping, and compositing behaviour.

**Use it when**
- Native accessibility, text input, IME, system menus, or platform conventions are required.
- A platform provides a substantially better fixed-size text rasterizer or hardware primitive path.
- Platform-specific integration matters more than identical pixels across devices.

**Limitations and symptoms**
- Visual differences in font metrics, line breaks, antialiasing, and input behaviour across platforms.
- Mixing native and custom surfaces can require synchronization, coordinate conversion, and extra compositing.
- Native widget trees can impose layout/overdraw costs or make cross-platform parity difficult.
- A debug text API is useful for diagnostics but is not a production scalable-font pipeline.

**Optimize it**
- Keep native calls at platform boundaries and share layout/input semantics in the common layer.
- Avoid recreating native objects every frame; reuse brushes, fonts, paths, and surfaces.
- Batch or invalidate native drawing where the API supports it.
- Measure UI-thread blocking, surface synchronization, and interop copies.
- Use native text for fixed-size platform UI when it is measurably better, while keeping graph geometry and interaction overlays in the shared renderer.

**Switch to the shared vector path when** cross-platform consistency, arbitrary zoom, shared clipping, or large custom diagrams become more important than native widget behaviour. Retain native controls for text entry, accessibility, and system integration where appropriate.

### 7. Hybrid rendering: combine modes deliberately

A hybrid renderer is usually the best choice for a complex simulator/editor. Use one shared coordinate, layout, hit-testing, and clipping model, then select the rendering representation per layer:

| UI/content layer | Preferred mode | Reason |
|---|---|---|
| Node bodies, sockets, wires, grids, selection outlines | Vector geometry; batch dense compatible primitives | Sharp at zoom, resolution independent, interactive |
| Scalable labels and annotations | SDF; MSDF for extreme zoom/corner fidelity | Reuse glyph fields while scaling |
| Small fixed-size status text and native dialogs | Native/hinted raster text | Crisp at fixed DPI; accessibility/platform integration |
| Photos, icons with complex texture, imported previews | Raster textures | Pixel content is naturally raster |
| Static complex panels or diagrams | Raster cache of a vector subtree | Amortize repeated tessellation/draw work |
| Cursor, drag preview, hover/selection halo, focus ring | Immediate vector overlay | Must respond in the current frame and remain crisp |
| Debug bounds, clip regions, overdraw heat maps | Diagnostic vector overlay | Easy to toggle without baking into content |

**How to mix safely**
1. Keep layout, hit testing, semantic state, and scroll offsets independent of the drawing backend. Rendering mode must not change where a control can be clicked.
2. Establish a single logical coordinate space and explicitly convert to device pixels at backend boundaries. Apply transforms exactly once.
3. Share the same effective clip rectangle across modes. Use CPU culling for expensive content and GPU/native scissor for final pixel clipping.
4. Define layer order explicitly: background/cache, vector scene, text, interaction overlay, then diagnostics. Do not reorder translucent layers merely to reduce state changes.
5. Keep color space, alpha convention (straight vs premultiplied), and blend mode consistent at interop boundaries.
6. Cache only stable content. Invalidate raster caches on content, theme, font, DPI, scale-bucket, or device-loss changes.
7. Choose fallback paths deliberately: if MSDF is unavailable, use SDF; if SDF is unavailable, use a native/raster text path. Log the selected path and reason in diagnostic builds.
8. Benchmark the whole hybrid frame. A fast vector pass can still lose overall if it forces expensive texture uploads or native-surface copies.

**When to change or mix modes:** switch only after a measurable limitation appears (frame-time spikes, poor glyph quality, memory pressure, upload bandwidth, overdraw, platform inconsistency, or missing accessibility). Change the smallest affected layer first. For example, do not replace all vector rendering because labels are blurry at high zoom: change only the text layer from SDF to MSDF. Do not rasterize the entire graph because a static background is expensive: cache only the background. Conversely, do not vectorize photographs or highly detailed pixel art.

### Decision workflow

1. Identify the bottleneck: CPU layout/shaping, CPU tessellation, draw submission, GPU fill/overdraw, texture bandwidth, memory, or visual quality.
2. Capture a representative trace and baseline frame-time percentiles on the actual target device.
3. Change one layer or technique at a time.
4. Re-run the same interaction, viewport, scale, and content workload.
5. Keep the change only if the measured improvement or quality gain outweighs memory, complexity, and portability costs.
6. Document device, build configuration, workload, frame-time percentiles, cache state, and visual trade-offs. Never describe an unbenchmarked mode as universally faster.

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
- Per-glyph visibility is checked before batching/backend submission; metrics-enabled faces can cull before glyph rasterization/SDF generation.
- Direct SDF draws now respect the active clip.
- Debug stats expose command and glyph visibility counts.
- The font cache and shaping scratch allocation are not yet fully bounded/allocation-free.
- Glyph visibility currently happens after the font system has obtained/generated the SDF. Pre-SDF metrics-based culling remains required for the strongest CPU saving.
- The current font-face rasterizer still supplies bitmap coverage at a fixed base pixel height; the metrics callback permits outline-derived bounds but does not itself provide vector outlines.\n- SDF generation now uses a two-pass squared Euclidean distance transform rather than a per-pixel neighbourhood search. This changes generation from radius-dependent neighbourhood work to linear work in glyph pixel count, at the cost of temporary buffers on cache misses.
- The PSP atlas backend must be connected to the active vector text path before PSP UI text benefits from these optimizations.

Update this document whenever an optimization is added, removed, or benchmarked. Distinguish measured results from estimates and architectural intentions.

## Width-constrained text and ellipsis

Ellipsis is a text-layout operation, not a control-specific decoration. Callers that know a text region's available width should use `cs_font_draw_utf8_ellipsis` or `cs_vector_text_ellipsis` rather than measuring and manually slicing strings.

- Full text is drawn unchanged when it fits.
- When it does not fit, the renderer reserves the measured width of U+2026; if that glyph is unavailable, it falls back to three periods.
- The retained prefix is selected at UTF-8 codepoint boundaries, and the suffix is never cut in the middle of a UTF-8 encoded codepoint.
- Vector text supports the same operation for immediate and deferred/batched text commands. Its maximum width is expressed in canvas-local units.
- The normal glyph visibility callback still culls each resulting glyph against the active clip, so ellipsis does not bypass scrolling or clipping.
- If even the ellipsis marker cannot fit, no glyphs are drawn.

The current truncation boundary is UTF-8-codepoint-safe; full Unicode grapheme-cluster segmentation (for example, emoji ZWJ sequences and combining-mark clusters) remains a future shaping/layout enhancement. Width measurement uses the configured shaping callback when present. Keep the available width in layout units and avoid pre-truncating strings in widgets, so resizing can naturally restore the full text.


### Unicode grapheme-safe text truncation

The font library vendors utf8proc (MIT-licensed) and uses its Unicode 18.0.0
extended grapheme segmentation implementation (UAX #29). The public
`cs_font_grapheme_next` API advances a UTF-8 byte offset by one extended
grapheme cluster. Width-constrained ellipsis uses these cluster boundaries,
so combining sequences, emoji modifiers, ZWJ emoji sequences, regional-
indicator flags, keycaps, Hangul syllables and other UAX #29 sequences are
kept intact. This is segmentation, not normalization: the original UTF-8
bytes are preserved. Shaping and glyph fallback remain the responsibility
of the configured text shaper and font faces.
