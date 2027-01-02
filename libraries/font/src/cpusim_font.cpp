#include "cpusim_font.h"
#include <vector>
#include <cmath>
#include <cstring>
#include <new>
#include <algorithm>
#include <limits>
struct Glyph {uint32_t id,cp;uint8_t face;int w,h;float advance,bx,by;std::vector<uint8_t>sdf;};
struct CsFontSystem {CsFontFace faces[CS_FONT_MAX_FALLBACKS+1];uint32_t count;int height,padding;std::vector<Glyph>cache;std::vector<CsFontShapedGlyph>shaped;CsFontShapeFn shaper;void*shape_user;};
static const size_t MAX_CACHED_GLYPHS=2048,MAX_SHAPED_GLYPHS=8192;
static int glyph_visible(CsFontSystem*s,uint8_t face,uint32_t id,float pen_x,float pen_y,float scale,CsFontGlyphVisibleFn visible,void*u){if(!visible)return 1;if(face>=s->count||!s->faces[face].metrics)return 1;CsFontGlyphMetrics m={};if(!s->faces[face].metrics(s->faces[face].user,id,s->height,&m)||m.width<=0||m.height<=0)return 1;float pad=(float)s->padding;return visible(u,pen_x+(m.bearing_x-pad)*scale,pen_y-(m.bearing_y+pad)*scale,(m.width+2*pad)*scale,(m.height+2*pad)*scale);}
extern "C" int cs_font_utf8_next(const char*s,int n,int*o,uint32_t*out){
 if(!s||!o||!out||*o<0||*o>=n)return 0;const unsigned char*p=(const unsigned char*)s;int i=*o;uint32_t c=p[i++];int need=0;uint32_t min=0;
 if(c<0x80){}else if((c&0xe0)==0xc0){c&=0x1f;need=1;min=0x80;}else if((c&0xf0)==0xe0){c&=0x0f;need=2;min=0x800;}else if((c&0xf8)==0xf0){c&=7;need=3;min=0x10000;}else{*o=i;*out=0xfffd;return 1;}
 if(i+need>n){*o=i;*out=0xfffd;return 1;}for(int k=0;k<need;k++){unsigned char b=p[i++];if((b&0xc0)!=0x80){*o=i;*out=0xfffd;return 1;}c=(c<<6)|(b&0x3f);}
 if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))c=0xfffd;*o=i;*out=c;return 1;
}
static void make_sdf(Glyph&g,const CsFontBitmap&b,int pad){
 g.w=b.width+pad*2;g.h=b.height+pad*2;g.sdf.resize((size_t)g.w*g.h);
 const float radius=(float)std::max(4,pad*2);for(int y=0;y<g.h;y++)for(int x=0;x<g.w;x++){
  int sx=x-pad,sy=y-pad;bool inside=sx>=0&&sy>=0&&sx<b.width&&sy<b.height&&b.pixels[sy*b.stride+sx]>=128;
  float best=radius;int reach=(int)radius;
  for(int yy=std::max(0,sy-reach);yy<std::min(b.height,sy+reach+1);yy++)for(int xx=std::max(0,sx-reach);xx<std::min(b.width,sx+reach+1);xx++){
   bool other=b.pixels[yy*b.stride+xx]>=128;if(other==inside)continue;float dx=(float)(xx-sx),dy=(float)(yy-sy),d=std::sqrt(dx*dx+dy*dy);if(d<best)best=d;
  }
  float signed_d=inside?best:-best;int value=(int)(128.0f+signed_d*(127.0f/radius));g.sdf[(size_t)y*g.w+x]=(uint8_t)std::max(0,std::min(255,value));
 }
 g.advance=b.advance;g.bx=b.bearing_x-(float)pad;g.by=b.bearing_y+(float)pad;
}
extern "C" CsFontSystem*cs_font_create(const CsFontFace*f,int h,int p){if(!f||!f->glyph_index||!f->rasterize||h<=0)return 0;CsFontSystem*s=new(std::nothrow)CsFontSystem();if(!s)return 0;s->faces[0]=*f;s->count=1;s->height=h;s->padding=std::max(2,p);s->shaper=0;s->shape_user=0;s->cache.reserve(MAX_CACHED_GLYPHS);s->shaped.resize(MAX_SHAPED_GLYPHS);return s;}
extern "C" void cs_font_destroy(CsFontSystem*s){delete s;}
extern "C" int cs_font_add_fallback(CsFontSystem*s,const CsFontFace*f){if(!s||!f||!f->glyph_index||!f->rasterize||s->count>=CS_FONT_MAX_FALLBACKS+1)return 0;s->faces[s->count++]=*f;return 1;}
extern "C" void cs_font_set_shaper(CsFontSystem*s,CsFontShapeFn fn,void*u){if(s){s->shaper=fn;s->shape_user=u;}}
extern "C" int cs_font_resolve_glyph(CsFontSystem*s,uint32_t cp,uint32_t*out_id,uint8_t*out_face){if(!s||!out_id||!out_face)return 0;for(uint8_t fi=0;fi<s->count;fi++){uint32_t id=s->faces[fi].glyph_index(s->faces[fi].user,cp);if(id){*out_id=id;*out_face=fi;return 1;}}return 0;}
static Glyph*get_glyph(CsFontSystem*s,uint32_t cp,uint8_t*face_out){
 for(uint8_t fi=0;fi<s->count;fi++){uint32_t id=s->faces[fi].glyph_index(s->faces[fi].user,cp);if(!id)continue;
  for(size_t k=0;k<s->cache.size();k++)if(s->cache[k].cp==cp&&s->cache[k].face==fi){*face_out=fi;return &s->cache[k];}
  CsFontBitmap b={};if(!s->faces[fi].rasterize(s->faces[fi].user,id,s->height,&b)||!b.pixels||b.width<=0||b.height<=0){if(s->faces[fi].release_bitmap)s->faces[fi].release_bitmap(s->faces[fi].user,&b);continue;}
  Glyph g={};g.id=id;g.cp=cp;g.face=fi;make_sdf(g,b,s->padding);if(s->faces[fi].release_bitmap)s->faces[fi].release_bitmap(s->faces[fi].user,&b);if(s->cache.size()>=MAX_CACHED_GLYPHS)s->cache.erase(s->cache.begin());s->cache.push_back(g);*face_out=fi;return &s->cache.back();
 }return 0;
}
static Glyph*get_glyph_id(CsFontSystem*s,uint32_t id,uint8_t face){
 if(face>=s->count||!id)return 0;
 for(size_t k=0;k<s->cache.size();k++)if(s->cache[k].id==id&&s->cache[k].face==face)return &s->cache[k];
 CsFontBitmap b={};if(!s->faces[face].rasterize(s->faces[face].user,id,s->height,&b)||!b.pixels||b.width<=0||b.height<=0){if(s->faces[face].release_bitmap)s->faces[face].release_bitmap(s->faces[face].user,&b);return 0;}
 Glyph g={};g.id=id;g.cp=0xffffffffu;g.face=face;make_sdf(g,b,s->padding);if(s->faces[face].release_bitmap)s->faces[face].release_bitmap(s->faces[face].user,&b);if(s->cache.size()>=MAX_CACHED_GLYPHS)s->cache.erase(s->cache.begin());s->cache.push_back(g);return &s->cache.back();
}
extern "C" int cs_font_draw_utf8_visible(CsFontSystem*s,const char*t,int n,float x,float baseline,float scale,CsFontGlyphVisibleFn visible,CsFontDrawSdfFn draw,void*u){
 if(!s||!t||n<0||!draw||scale<=0)return 0;int count=0;
 if(s->shaper){int total=s->shaper(s->shape_user,t,n,s->faces,s->count,s->shaped.data(),(uint32_t)s->shaped.capacity());if(total<0||total>(int)s->shaped.capacity())return 0;
  for(int i=0;i<total;i++){const CsFontShapedGlyph&sg=s->shaped[(size_t)i];if(sg.face_index>=s->count){x+=sg.advance_x*scale;baseline-=sg.advance_y*scale;continue;}
   if(!glyph_visible(s,sg.face_index,sg.glyph_id,x+sg.offset_x*scale,baseline-sg.offset_y*scale,scale,visible,u)){x+=sg.advance_x*scale;baseline-=sg.advance_y*scale;continue;}
   Glyph*g=get_glyph_id(s,sg.glyph_id,sg.face_index);if(g){float w=g->w*scale,h=g->h*scale;draw(u,g->sdf.data(),g->w,g->h,g->w,x+(g->bx+sg.offset_x)*scale,baseline-(g->by+sg.offset_y)*scale,w,h,0.08f*scale);count++;}
   x+=sg.advance_x*scale;baseline-=sg.advance_y*scale;
  }return count;
 }
 int offset=0;uint32_t cp;while(cs_font_utf8_next(t,n,&offset,&cp)){uint8_t face=0;uint32_t id=0;int found=cs_font_resolve_glyph(s,cp,&id,&face);if(!found&&cp!=0xfffdu)found=cs_font_resolve_glyph(s,0xfffdu,&id,&face);
  if(!found){x+=s->height*.5f*scale;continue;}
  if(!glyph_visible(s,face,id,x,baseline,scale,visible,u)){CsFontGlyphMetrics m={};if(s->faces[face].metrics&&s->faces[face].metrics(s->faces[face].user,id,s->height,&m))x+=m.advance*scale;else x+=s->height*.5f*scale;continue;}
  Glyph*g=get_glyph(s,cp,&face);if(!g&&cp!=0xfffdu)g=get_glyph(s,0xfffdu,&face);if(!g){x+=s->height*.5f*scale;continue;}
  float w=g->w*scale,h=g->h*scale;draw(u,g->sdf.data(),g->w,g->h,g->w,x+g->bx*scale,baseline-g->by*scale,w,h,0.08f*scale);x+=g->advance*scale;count++;
 }return count;
}
extern "C" int cs_font_draw_utf8(CsFontSystem*s,const char*t,int n,float x,float baseline,float scale,CsFontDrawSdfFn draw,void*u){return cs_font_draw_utf8_visible(s,t,n,x,baseline,scale,0,draw,u);}

extern "C" int cs_font_measure_utf8_metrics(CsFontSystem*s,const char*t,int n,float*out,float*ascent,float*descent){
 if(!s||!t||n<0||!out||!ascent||!descent)return 0;float width=0,up=0,down=0;
 if(s->shaper){int total=s->shaper(s->shape_user,t,n,s->faces,s->count,s->shaped.data(),(uint32_t)s->shaped.capacity());if(total<0||total>(int)s->shaped.capacity())return 0;
  for(int i=0;i<total;i++){const CsFontShapedGlyph&g=s->shaped[(size_t)i];if(g.face_index>=s->count||!s->faces[g.face_index].metrics)return 0;CsFontGlyphMetrics m={};if(!s->faces[g.face_index].metrics(s->faces[g.face_index].user,g.glyph_id,s->height,&m))return 0;width+=g.advance_x;up=std::max(up,m.bearing_y+(float)s->padding+std::fabs(g.offset_y));down=std::max(down,(float)m.height-m.bearing_y+(float)s->padding+std::fabs(g.offset_y));}
 }else{
  int offset=0;uint32_t cp;while(cs_font_utf8_next(t,n,&offset,&cp)){uint32_t id=0;uint8_t face=0;if(!cs_font_resolve_glyph(s,cp,&id,&face)&&cp!=0xfffdu)cs_font_resolve_glyph(s,0xfffdu,&id,&face);if(!id){width+=(float)s->height*.5f;continue;}if(!s->faces[face].metrics)return 0;CsFontGlyphMetrics m={};if(!s->faces[face].metrics(s->faces[face].user,id,s->height,&m))return 0;width+=m.advance;up=std::max(up,m.bearing_y+(float)s->padding);down=std::max(down,(float)m.height-m.bearing_y+(float)s->padding);}
 }
 *out=width;*ascent=up;*descent=down;return 1;
}
extern "C" int cs_font_measure_utf8(CsFontSystem*s,const char*t,int n,float*out){
 if(!s||!t||n<0||!out)return 0;float width=0;
 if(s->shaper){int total=s->shaper(s->shape_user,t,n,s->faces,s->count,s->shaped.data(),(uint32_t)s->shaped.capacity());if(total<0||total>(int)s->shaped.capacity())return 0;for(int i=0;i<total;i++)width+=s->shaped[(size_t)i].advance_x;*out=width;return 1;}
 int offset=0;uint32_t cp;while(cs_font_utf8_next(t,n,&offset,&cp)){uint8_t face=0;Glyph*g=get_glyph(s,cp,&face);if(!g&&cp!=0xfffdu)g=get_glyph(s,0xfffdu,&face);width+=g?g->advance:(float)s->height*.5f;}*out=width;return 1;
}
