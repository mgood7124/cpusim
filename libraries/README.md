# Portable UI libraries

## Input
The input library defines a platform-neutral event vocabulary and deterministic bounded event queue/state reducer. Frontends translate native mouse, touch, keyboard, controller, focus and orientation events into CsInputEvent. The same event stream can be replayed in automated tests. It has no windowing, Android, PSP, or simulator dependencies.

## Vector
The vector library defines a renderer-independent 2D drawing API. Projects provide a CsVectorBackend implementation for their target (GDI, Android Canvas/JNI, PSP GU, software rasterizer, or another renderer). Geometry, styles, clipping and transforms are independent of CPUSim. It has no simulator types or platform headers.

Both libraries expose C ABIs and are C/C++/JNI friendly. The implementation is C++11-compatible and has no external dependencies.

## Font
The font library decodes UTF-8, resolves each codepoint through an ordered primary/fallback face list (not one font per string), builds cached single-channel signed-distance glyph images, and submits them through a renderer callback. `cs_font_resolve_glyph` exposes the same first-face-with-coverage lookup to shaping adapters. This allows a Latin primary face and a Korean fallback face, for example, to contribute glyphs to the same text. It accepts platform font rasterizers and an optional shaping callback (for HarfBuzz/DirectWrite/CoreText/Android shaping adapters), keeping font rendering independent of CPUSim and graphics APIs. The portable core does not bundle proprietary fonts or a heavyweight shaping engine; applications provide font faces and a shaping adapter appropriate to their platform and licensed font set.

## Text as a vector primitive
Text is part of the vector canvas API: attach a `CsFontSystem` with `cs_vector_set_font`, then use `cs_vector_text` and `cs_vector_measure_text`. Text uses the same canvas transform and clip state as other vector primitives and is rasterized through the backend's colored SDF glyph callback. The font system owns glyph fallback, shaping integration, SDF generation and glyph caching; the backend only composites the resulting SDF. A shaping adapter must perform script itemization, bidirectional ordering, cluster-aware font fallback, mark positioning and script shaping (for example with HarfBuzz or a native platform shaper). It should keep combining sequences and shaping clusters together, select a face that covers the whole cluster where possible, and only then shape that cluster; the codepoint fallback path is intended for simple scripts and missing-glyph fallback, not complex-script shaping. A plain UTF-8 codepoint walk is only a fallback for simple scripts, not a substitute for shaping.
