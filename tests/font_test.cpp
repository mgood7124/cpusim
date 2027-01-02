#include "cpusim_font.h"
#include <cassert>
#include <cstring>
static const uint8_t bitmap[]={0,0,0,0,255,255,0,0,0,0,0,0,255,255,0,0};
static uint32_t glyph(void*,uint32_t cp){return cp<128?cp:0;}
static int raster(void*,uint32_t id,int,CsFontBitmap*b){if(id=='A'){b->pixels=bitmap;b->width=4;b->height=4;b->stride=4;b->advance=5;b->bearing_x=0;b->bearing_y=4;return 1;}return 0;}
static int draws=0;static void draw(void*,const uint8_t*p,int w,int h,int stride,float,float,float,float,float){assert(p&&w>0&&h>0&&stride==w);draws++;}
int main(){int o=0;uint32_t cp=0;const char*u8="A\xe2\x82\xac";assert(cs_font_utf8_next(u8,4,&o,&cp)&&cp=='A');assert(cs_font_utf8_next(u8,4,&o,&cp)&&cp==0x20ac);
 CsFontFace face={};face.glyph_index=glyph;face.rasterize=raster;CsFontSystem*f=cs_font_create(&face,24,8);assert(f);assert(cs_font_draw_utf8(f,"A",1,0,24,1,draw,0)==1&&draws==1);cs_font_destroy(f);return 0;}
