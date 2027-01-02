#include "cpusim_font.h"
#include "../third_party/utf8proc/utf8proc.h"
#include <vector>
#include <string>
#include <cmath>
#include <cstring>
#include <new>
#include <algorithm>
#include <limits>
struct Glyph {uint32_t id,cp;uint8_t face;int w,h;float advance,bx,by;std::vector<uint8_t>sdf;};
struct CsFontSystem {CsFontFace faces[CS_FONT_MAX_FALLBACKS+1];uint32_t count;int height,padding;std::vector<Glyph>cache;std::vector<CsFontShapedGlyph>shaped;CsFontShapeFn shaper;void*shape_user;};
static const size_t MAX_CACHED_GLYPHS=2048,MAX_SHAPED_GLYPHS=8192;
static int glyph_visible(CsFontSystem*s,uint8_t face,uint32_t id,float pen_x,float pen_y,float scale,CsFontGlyphVisibleFn visible,void*u){if(!visible)return 1;if(face>=s->count)return 1;CsFontGlyphMetrics m={};if(s->faces[face].metrics&&s->faces[face].metrics(s->faces[face].user,id,s->height,&m)&&m.width>0&&m.height>0){float pad=(float)s->padding;return visible(u,pen_x+(m.bearing_x-pad)*scale,pen_y-(m.bearing_y+pad)*scale,(m.width+2*pad)*scale,(m.height+2*pad)*scale);}for(size_t i=0;i<s->cache.size();i++){const Glyph&g=s->cache[i];if(g.id==id&&g.face==face)return visible(u,pen_x+g.bx*scale,pen_y-g.by*scale,g.w*scale,g.h*scale);}return 1;}
extern "C" int cs_font_utf8_next(const char*s,int n,int*o,uint32_t*out){
 if(!s||!o||!out||*o<0||*o>=n)return 0;const unsigned char*p=(const unsigned char*)s;int i=*o;uint32_t c=p[i++];int need=0;uint32_t min=0;
 if(c<0x80){}else if((c&0xe0)==0xc0){c&=0x1f;need=1;min=0x80;}else if((c&0xf0)==0xe0){c&=0x0f;need=2;min=0x800;}else if((c&0xf8)==0xf0){c&=7;need=3;min=0x10000;}else{*o=i;*out=0xfffd;return 1;}
 if(i+need>n){*o=i;*out=0xfffd;return 1;}for(int k=0;k<need;k++){unsigned char b=p[i++];if((b&0xc0)!=0x80){*o=i;*out=0xfffd;return 1;}c=(c<<6)|(b&0x3f);}
 if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))c=0xfffd;*o=i;*out=c;return 1;
}
static void edt_1d(const float*src,float*dst,int n,int*sites,float*cuts){
 const float inf=1.0e20f;int k=-1;
 for(int q=0;q<n;q++){if(src[q]>=inf*.5f)continue;float cut=-inf;
  while(k>=0){int p=sites[k];cut=((src[q]+(float)q*q)-(src[p]+(float)p*p))/(2.0f*(q-p));if(cut>cuts[k])break;k--;}
  ++k;sites[k]=q;cuts[k]=k==0?-inf:cut;cuts[k+1]=inf;
 }
 if(k<0){for(int q=0;q<n;q++)dst[q]=inf;return;}
 int site=0;for(int q=0;q<n;q++){while(site<k&&cuts[site+1]<(float)q)site++;float delta=(float)(q-sites[site]);dst[q]=delta*delta+src[sites[site]];}
}
static void distance_transform(const std::vector<uint8_t>&mask,int w,int h,bool feature_inside,std::vector<float>&out){
 const float inf=1.0e20f;size_t count=(size_t)w*h;std::vector<float>tmp(count,inf),src((size_t)std::max(w,h)),dst(src.size()),cuts(src.size()+1);std::vector<int>sites(src.size());
 for(int y=0;y<h;y++){for(int x=0;x<w;x++){bool inside=mask[(size_t)y*w+x]!=0;src[(size_t)x]=(inside==feature_inside)?0.0f:inf;}edt_1d(src.data(),dst.data(),w,sites.data(),cuts.data());for(int x=0;x<w;x++)tmp[(size_t)y*w+x]=dst[(size_t)x];}
 out.resize(count);for(int x=0;x<w;x++){for(int y=0;y<h;y++)src[(size_t)y]=tmp[(size_t)y*w+x];edt_1d(src.data(),dst.data(),h,sites.data(),cuts.data());for(int y=0;y<h;y++)out[(size_t)y*w+x]=dst[(size_t)y];}
}
static void make_sdf(Glyph&g,const CsFontBitmap&b,int pad){
 g.w=b.width+pad*2;g.h=b.height+pad*2;const size_t count=(size_t)g.w*g.h;std::vector<uint8_t>mask(count,0);
 for(int y=0;y<b.height;y++)for(int x=0;x<b.width;x++)if(b.pixels[(size_t)y*b.stride+x]>=128)mask[(size_t)(y+pad)*g.w+x+pad]=1;
 std::vector<float>to_inside,to_outside;distance_transform(mask,g.w,g.h,true,to_inside);distance_transform(mask,g.w,g.h,false,to_outside);
 g.sdf.resize(count);const float radius=(float)std::max(4,pad*2),limit=radius*radius;
 for(size_t i=0;i<count;i++){bool inside=mask[i]!=0;float d2=inside?to_outside[i]:to_inside[i];float d=std::sqrt(std::min(limit,d2));float signed_d=inside?d:-d;int value=(int)(128.0f+signed_d*(127.0f/radius));g.sdf[i]=(uint8_t)std::max(0,std::min(255,value));}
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

extern "C" int cs_font_grapheme_next(const char*t,int n,int*offset){
 if(!t||!offset||n<0||*offset<0||*offset>=n)return 0;
 int cursor=*offset,decode=cursor;uint32_t previous=0;
 if(!cs_font_utf8_next(t,n,&decode,&previous))return 0;
 cursor=decode;utf8proc_int32_t state=0;
 while(cursor<n){
  decode=cursor;uint32_t current=0;
  if(!cs_font_utf8_next(t,n,&decode,&current))break;
  if(utf8proc_grapheme_break_stateful((utf8proc_int32_t)previous,(utf8proc_int32_t)current,&state))break;
  previous=current;cursor=decode;
 }
 *offset=cursor;return 1;
}
extern "C" int cs_font_draw_utf8_ellipsis(CsFontSystem*s,const char*t,int n,float x,float baseline,float scale,float max_width,CsFontGlyphVisibleFn visible,CsFontDrawSdfFn draw,void*u){
 if(!s||!t||n<0||!draw||scale<=0||max_width<=0)return 0;
 float full=0;if(!cs_font_measure_utf8(s,t,n,&full))return 0;
 if(full<=max_width)return cs_font_draw_utf8_visible(s,t,n,x,baseline,scale,visible,draw,u);
 const char*ellipsis="\xe2\x80\xa6";int ellipsis_bytes=3;float ellipsis_width=0;uint32_t id=0;uint8_t face=0;
 if(!cs_font_resolve_glyph(s,0x2026,&id,&face)){ellipsis="...";ellipsis_bytes=3;}
 if(!cs_font_measure_utf8(s,ellipsis,ellipsis_bytes,&ellipsis_width))return 0;
 if(ellipsis_width>max_width)return 0;
 std::vector<int> boundaries;boundaries.reserve((size_t)n+1);boundaries.push_back(0);
 int offset=0;while(cs_font_grapheme_next(t,n,&offset))boundaries.push_back(offset);
 int lo=0,hi=(int)boundaries.size()-1,best=0;std::string candidate;candidate.reserve((size_t)n+(size_t)ellipsis_bytes);
 while(lo<=hi){
  int mid=lo+(hi-lo)/2;candidate.assign(t,(size_t)boundaries[(size_t)mid]);float prefix=0;
  if(!cs_font_measure_utf8(s,candidate.data(),(int)candidate.size(),&prefix))return 0;
  if(prefix+ellipsis_width<=max_width){best=mid;lo=mid+1;}else hi=mid-1;
 }
 candidate.assign(t,(size_t)boundaries[(size_t)best]);candidate.append(ellipsis,(size_t)ellipsis_bytes);
 return cs_font_draw_utf8_visible(s,candidate.data(),(int)candidate.size(),x,baseline,scale,visible,draw,u);
}
