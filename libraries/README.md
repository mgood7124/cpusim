# Portable UI libraries

## Input
The input library defines a platform-neutral event vocabulary and deterministic bounded event queue/state reducer. Frontends translate native mouse, touch, keyboard, controller, focus and orientation events into CsInputEvent. The same event stream can be replayed in automated tests. It has no windowing, Android, PSP, or simulator dependencies.

## Vector
The vector library defines a renderer-independent 2D drawing API. Projects provide a CsVectorBackend implementation for their target (GDI, Android Canvas/JNI, PSP GU, software rasterizer, or another renderer). Geometry, styles, clipping and transforms are independent of CPUSim. It has no simulator types or platform headers.

Both libraries expose C ABIs and are C/C++/JNI friendly. The implementation is C++11-compatible and has no external dependencies.
