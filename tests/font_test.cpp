#include "cpusim_font.h"
#include <cassert>
#include <cstring>
static const uint8_t bitmap[]={0,0,0,0,255,255,0,0,0,0,0,0,255,255,0,0};
static uint32_t glyph(void*,uint32_t cp){return cp<128?cp:0;}
static int raster(void*,uint32_t id,int,CsFontBitmap*b){if(id=='A'||id=='.'){b->pixels=bitmap;b->width=id=='.'?2:4;b->height=4;b->stride=4;b->advance=id=='.'?2.0f:5.0f;b->bearing_x=0;b->bearing_y=4;return 1;}return 0;}
static int draws=0;static void draw(void*,const uint8_t*p,int w,int h,int stride,float,float,float,float,float){assert(p&&w>0&&h>0&&stride==w);draws++;}
struct FaceData { int rasterized; float advance; int metric_queries; };
static int face_metrics(void*user,uint32_t id,int,CsFontGlyphMetrics*m){FaceData*d=(FaceData*)user;d->metric_queries++;if(!id)return 0;m->width=4;m->height=4;m->advance=d->advance;m->bearing_x=0;m->bearing_y=4;return 1;}
struct Visibility { int visible; int calls; };
static int glyph_visible(void*user,float,float,float,float){Visibility*v=(Visibility*)user;v->calls++;return v->visible;}
static uint32_t ascii_only(void*,uint32_t cp){return cp<128?cp:0;}
static uint32_t korean_only(void*,uint32_t cp){return cp>=0xac00&&cp<=0xd7a3?1:(cp==0xfffd?2:0);}
static int raster_face(void*user,uint32_t id,int,CsFontBitmap*b){FaceData*d=(FaceData*)user;d->rasterized++;if(!id)return 0;b->pixels=bitmap;b->width=4;b->height=4;b->stride=4;b->advance=d->advance;b->bearing_x=0;b->bearing_y=4;return 1;}
int main(){
 int o=0;uint32_t cp=0;const char*u8="A\xe2\x82\xac";assert(cs_font_utf8_next(u8,4,&o,&cp)&&cp=='A');assert(cs_font_utf8_next(u8,4,&o,&cp)&&cp==0x20ac);
 // Mixed-script smoke corpus adapted from the supplied multilingual sample.
 const char*sample="Anglo-Saxon العربية سنڌي Azərbaycan Български বাংলা Català Česky Deutsch Ελληνικά English Esperanto Español فارسی Suomi Français ગુજરાતી עברית हिन्दी Bahasa Indonesia मराठी Italiano 日本語 한국어 Latviešu Lietuvių Bahasa Melayu Македонски مازِرونی नेपाल भाषा ਪੰਜਾਬੀ Polski پښتو Português Română Русский Svenska தமிழ் ไทย Türkçe Українська Tiếng Việt Yorùbá 中文";
 int offset=0,count=0;while(cs_font_utf8_next(sample,(int)std::strlen(sample),&offset,&cp))count++;assert(count>100);
 // Extended grapheme segmentation follows UAX #29: combining marks,
 // emoji modifiers/ZWJ families, regional-indicator flags, keycaps and
 // Hangul syllable sequences must remain indivisible.
 const char*combining="e\\xcc\\x81x";o=0;assert(cs_font_grapheme_next(combining,4,&o)&&o==3);assert(cs_font_grapheme_next(combining,4,&o)&&o==4);
 const char*family="\\xf0\\x9f\\x91\\xa8\\xe2\\x80\\x8d\\xf0\\x9f\\x91\\xa9\\xe2\\x80\\x8d\\xf0\\x9f\\x91\\xa7";o=0;assert(cs_font_grapheme_next(family,(int)std::strlen(family),&o)&&o==(int)std::strlen(family));
 const char*flag="\\xf0\\x9f\\x87\\xba\\xf0\\x9f\\x87\\xb8";o=0;assert(cs_font_grapheme_next(flag,8,&o)&&o==8);
 const char*keycap="1\\xef\\xb8\\x8f\\xe2\\x83\\xa3";o=0;assert(cs_font_grapheme_next(keycap,7,&o)&&o==7);
 CsFontFace face={};face.glyph_index=glyph;face.rasterize=raster;CsFontSystem*f=cs_font_create(&face,24,8);assert(f);
 assert(cs_font_draw_utf8(f,"A",1,0,24,1,draw,0)==1&&draws==1);
 float advance=0;assert(cs_font_measure_utf8(f,"A",1,&advance)&&advance==5.0f);
 draws=0;assert(cs_font_draw_utf8_ellipsis(f,"AAAA",4,0,24,1,11,nullptr,draw,nullptr)==4&&draws==4);
 assert(cs_font_draw_utf8_ellipsis(f,"A",1,0,24,1,20,nullptr,draw,nullptr)==1&&draws==5);\n // A combining sequence cannot be cut between its base and accent.\n const char*accented="A\\xcc\\x81A";draws=0;assert(cs_font_draw_utf8_ellipsis(f,accented,4,0,24,1,18,nullptr,draw,nullptr)==3&&draws==3);
 cs_font_destroy(f);
 // Automatic per-codepoint fallback: Latin comes from the primary face,
 // while Hangul is resolved and rasterized from the Korean fallback face.
 FaceData latin={0,5.0f,0},korean={0,12.0f,0};CsFontFace primary={};primary.user=&latin;primary.glyph_index=ascii_only;primary.rasterize=raster_face;
 CsFontFace fallback={};fallback.user=&korean;fallback.glyph_index=korean_only;fallback.rasterize=raster_face;
 f=cs_font_create(&primary,24,8);assert(f&&cs_font_add_fallback(f,&fallback));
 uint32_t glyph_id=0;uint8_t face_index=0;
 assert(cs_font_resolve_glyph(f,0x0041,&glyph_id,&face_index)&&glyph_id=='A'&&face_index==0);
 assert(cs_font_resolve_glyph(f,0xd55c,&glyph_id,&face_index)&&glyph_id==1&&face_index==1);
 const char*mixed="A한";assert(cs_font_draw_utf8(f,mixed,4,0,24,1,draw,0)==2);
 assert(latin.rasterized==1&&korean.rasterized==1);
 assert(cs_font_measure_utf8(f,mixed,4,&advance)&&advance==17.0f);
 // Unsupported script uses the configured replacement glyph rather than
 // silently emitting no draw call when no face covers the requested codepoint.
 const char*unsupported="\xd8\xa7";assert(cs_font_draw_utf8(f,unsupported,2,0,24,1,draw,0)==1);
 assert(cs_font_measure_utf8(f,unsupported,2,&advance)&&advance==12.0f);cs_font_destroy(f);
 // Metrics-driven visibility must reject an uncached glyph before rasterization,
 // then reuse the cached SDF when it becomes visible and cull it again on scroll.
 FaceData measured={0,5.0f,0};CsFontFace measured_face={};measured_face.user=&measured;measured_face.glyph_index=ascii_only;measured_face.rasterize=raster_face;measured_face.metrics=face_metrics;
 f=cs_font_create(&measured_face,24,8);assert(f);Visibility visibility={0,0};int before_draws=draws;
 assert(cs_font_draw_utf8_visible(f,"A",1,100,24,1,glyph_visible,draw,&visibility)==0);
 assert(visibility.calls==1&&measured.rasterized==0&&draws==before_draws);
 visibility.visible=1;
 assert(cs_font_draw_utf8_visible(f,"A",1,100,24,1,glyph_visible,draw,&visibility)==1);
 assert(measured.rasterized==1&&draws==before_draws+1);
 visibility.visible=0;
 assert(cs_font_draw_utf8_visible(f,"A",1,100,24,1,glyph_visible,draw,&visibility)==0);
 assert(measured.rasterized==1&&draws==before_draws+1&&visibility.calls==3);
 cs_font_destroy(f);return 0;
}
