#ifndef CPUSIM_VECTOR_H
#define CPUSIM_VECTOR_H
#include <stdint.h>
#include "cpusim_font.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct CsVec2 { float x,y; } CsVec2;
typedef struct CsRect { float x,y,width,height; } CsRect;
typedef struct CsColor { uint8_t r,g,b,a; } CsColor;
typedef struct CsVectorStyle { CsColor stroke,fill; float stroke_width; uint8_t filled; } CsVectorStyle;
typedef struct CsVectorSdfGlyph { const uint8_t* pixels; int width,height,stride; float x,y,width_px,height_px,smoothing; CsColor color; } CsVectorSdfGlyph;
typedef struct CsVectorBackend { void* user; void (*begin)(void*); void (*end)(void*); void (*line)(void*,CsVec2,CsVec2,CsColor,float); void (*rect)(void*,CsRect,CsVectorStyle); void (*circle)(void*,CsVec2,float,CsVectorStyle); void (*polyline)(void*,const CsVec2*,uint32_t,CsColor,float); void (*clip)(void*,CsRect,int); void (*sdf)(void*,const uint8_t*,int,int,int,float,float,float,float,float,CsColor);  } CsVectorBackend;
typedef struct CsVectorCanvas CsVectorCanvas;
typedef struct CsVectorTextMetrics { float width,ascent,descent; } CsVectorTextMetrics;
#define CS_VECTOR_DEBUG_MAX_LAYOUT_BOXES 256
#define CS_VECTOR_DEBUG_MAX_DRAWS 2048
typedef struct CsVectorDebugStats { uint32_t layout_boxes,draw_calls,overdraw_pairs; uint32_t text_commands,text_commands_culled,glyphs_considered,glyphs_culled,glyphs_submitted; } CsVectorDebugStats;
CsVectorCanvas* cs_vector_create(const CsVectorBackend*); void cs_vector_destroy(CsVectorCanvas*);
void cs_vector_set_transform(CsVectorCanvas*,float,float,float,float,float,float);
void cs_vector_begin(CsVectorCanvas*); void cs_vector_end(CsVectorCanvas*);
void cs_vector_line(CsVectorCanvas*,CsVec2,CsVec2,CsColor,float); void cs_vector_rect(CsVectorCanvas*,CsRect,CsVectorStyle);
void cs_vector_circle(CsVectorCanvas*,CsVec2,float,CsVectorStyle); void cs_vector_polyline(CsVectorCanvas*,const CsVec2*,uint32_t,CsColor,float);
void cs_vector_clip(CsVectorCanvas*,CsRect,int);
int cs_vector_push_clip(CsVectorCanvas*,CsRect); int cs_vector_pop_clip(CsVectorCanvas*);
void cs_vector_sdf(CsVectorCanvas*,const uint8_t*,int,int,int,float,float,float,float,float,CsColor);
void cs_vector_set_font(CsVectorCanvas*,CsFontSystem*);
int cs_vector_begin_text_batch(CsVectorCanvas*);
int cs_vector_end_text_batch(CsVectorCanvas*);
void cs_vector_set_sdf_batch_backend(CsVectorCanvas*,void (*)(void*,const CsVectorSdfGlyph*,uint32_t));
int cs_vector_text(CsVectorCanvas*,const char*,int,float,float,float,CsColor);
/* Width-constrained text; the font layer appends an ellipsis when truncation is required. max_width is in canvas-local units. */
int cs_vector_text_ellipsis(CsVectorCanvas*,const char*,int,float,float,float,float,CsColor);
int cs_vector_measure_text(CsVectorCanvas*,const char*,int,float,CsVectorTextMetrics*);
/* Layout inspection: boxes are in canvas-local coordinates and may be nested. */
void cs_vector_debug_reset(CsVectorCanvas*);
int cs_vector_debug_layout_box(CsVectorCanvas*,const char*name,CsRect bounds);
void cs_vector_debug_set_overlay(CsVectorCanvas*,int enabled);
void cs_vector_debug_get_stats(const CsVectorCanvas*,CsVectorDebugStats*);
void cs_vector_debug_draw_overlay(CsVectorCanvas*);
#ifdef __cplusplus
}
#endif
#endif
