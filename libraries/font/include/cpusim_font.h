#ifndef CPUSIM_FONT_H
#define CPUSIM_FONT_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CS_FONT_MAX_FALLBACKS 8
typedef struct CsFontBitmap { const uint8_t* pixels; int width,height,stride; float advance,bearing_x,bearing_y; } CsFontBitmap;
typedef struct CsFontGlyphMetrics { int width,height; float advance,bearing_x,bearing_y; } CsFontGlyphMetrics;
typedef int (*CsFontGlyphMetricsFn)(void*,uint32_t glyph_id,int pixel_height,CsFontGlyphMetrics*);
typedef int (*CsFontGlyphVisibleFn)(void*,float x,float y,float width,float height);
typedef struct CsFontFace {
 void* user;
 uint32_t (*glyph_index)(void*,uint32_t codepoint);
 int (*rasterize)(void*,uint32_t glyph_id,int pixel_height,CsFontBitmap*);
 void (*release_bitmap)(void*,CsFontBitmap*);
 /* Optional: return outline-derived metrics without rasterizing the glyph. */
 CsFontGlyphMetricsFn metrics;
} CsFontFace;
typedef struct CsFontShapedGlyph { uint32_t glyph_id; uint8_t face_index; float advance_x,advance_y,offset_x,offset_y; } CsFontShapedGlyph;
typedef int (*CsFontShapeFn)(void*,const char*utf8,int length,const CsFontFace*faces,uint32_t face_count,CsFontShapedGlyph*out,uint32_t capacity);
typedef void (*CsFontDrawSdfFn)(void*,const uint8_t*sdf,int width,int height,int stride,float x,float y,float width_px,float height_px,float smoothing);
typedef struct CsFontSystem CsFontSystem;
CsFontSystem* cs_font_create(const CsFontFace*primary,int pixel_height,int sdf_padding);
void cs_font_destroy(CsFontSystem*);
int cs_font_add_fallback(CsFontSystem*,const CsFontFace*);
void cs_font_set_shaper(CsFontSystem*,CsFontShapeFn,void*);
/* Resolve a Unicode codepoint to the first configured face containing it. */
int cs_font_resolve_glyph(CsFontSystem*,uint32_t codepoint,uint32_t*glyph_id,uint8_t*face_index);
int cs_font_draw_utf8(CsFontSystem*,const char*text,int length,float x,float baseline,float scale,CsFontDrawSdfFn,void*);
/* Visibility is tested from metrics before a cache miss can rasterize/generate SDF. */
int cs_font_draw_utf8_visible(CsFontSystem*,const char*text,int length,float x,float baseline,float scale,CsFontGlyphVisibleFn,CsFontDrawSdfFn,void*);
/* Return the next extended grapheme-cluster boundary; offset is advanced in UTF-8 bytes. Uses Unicode UAX #29. */
int cs_font_grapheme_next(const char*text,int length,int*offset);
/* Draw within max_width font-space units, replacing a truncated suffix with U+2026 (or three periods when unavailable). Truncation never splits an extended grapheme cluster. */
int cs_font_draw_utf8_ellipsis(CsFontSystem*,const char*text,int length,float x,float baseline,float scale,float max_width,CsFontGlyphVisibleFn,CsFontDrawSdfFn,void*);
int cs_font_measure_utf8(CsFontSystem*,const char*text,int length,float*advance);
/* Metrics-only measurement; returns 0 if a face cannot provide outline metrics. */
int cs_font_measure_utf8_metrics(CsFontSystem*,const char*text,int length,float*advance,float*ascent,float*descent);
int cs_font_utf8_next(const char*text,int length,int*offset,uint32_t*codepoint);
#ifdef __cplusplus
}
#endif
#endif
