#include "cpusim_vector.h"
#include <cstdint>
#include <new>
#include <cmath>
#include <algorithm>
struct CsVectorCanvas { CsVectorBackend backend; float m00,m01,m10,m11,tx,ty; CsFontSystem* font; CsColor text_color; };
static CsVec2 point(const CsVectorCanvas*c,CsVec2 p){return {p.x*c->m00+p.y*c->m01+c->tx,p.x*c->m10+p.y*c->m11+c->ty};}
static float scale(const CsVectorCanvas*c){return std::sqrt((c->m00*c->m00+c->m01*c->m01+c->m10*c->m10+c->m11*c->m11)*.5f);}
static CsRect rect(const CsVectorCanvas*c,CsRect r){CsVec2 a=point(c,{r.x,r.y}),b=point(c,{r.x+r.width,r.y}),d=point(c,{r.x,r.y+r.height}),e=point(c,{r.x+r.width,r.y+r.height});float l=std::min(std::min(a.x,b.x),std::min(d.x,e.x)),t=std::min(std::min(a.y,b.y),std::min(d.y,e.y)),rr=std::max(std::max(a.x,b.x),std::max(d.x,e.x)),bb=std::max(std::max(a.y,b.y),std::max(d.y,e.y));return {l,t,rr-l,bb-t};}
extern "C" CsVectorCanvas* cs_vector_create(const CsVectorBackend*b){if(!b)return 0;CsVectorCanvas*c=new(std::nothrow) CsVectorCanvas();if(c){c->backend=*b;c->m00=c->m11=1;c->m01=c->m10=0;c->tx=c->ty=0;c->font=0;c->text_color={255,255,255,255};}return c;}
extern "C" void cs_vector_destroy(CsVectorCanvas*c){delete c;}
extern "C" void cs_vector_set_transform(CsVectorCanvas*c,float m00,float m01,float m10,float m11,float tx,float ty){if(c){c->m00=m00;c->m01=m01;c->m10=m10;c->m11=m11;c->tx=tx;c->ty=ty;}}
extern "C" void cs_vector_begin(CsVectorCanvas*c){if(c&&c->backend.begin)c->backend.begin(c->backend.user);}
extern "C" void cs_vector_end(CsVectorCanvas*c){if(c&&c->backend.end)c->backend.end(c->backend.user);}
extern "C" void cs_vector_line(CsVectorCanvas*c,CsVec2 a,CsVec2 b,CsColor color,float w){if(c&&c->backend.line)c->backend.line(c->backend.user,point(c,a),point(c,b),color,w*scale(c));}
extern "C" void cs_vector_rect(CsVectorCanvas*c,CsRect r,CsVectorStyle s){if(c&&c->backend.rect){r=rect(c,r);s.stroke_width*=scale(c);c->backend.rect(c->backend.user,r,s);}}
extern "C" void cs_vector_circle(CsVectorCanvas*c,CsVec2 p,float radius,CsVectorStyle s){if(c&&c->backend.circle){p=point(c,p);s.stroke_width*=scale(c);c->backend.circle(c->backend.user,p,radius*scale(c),s);}}
extern "C" void cs_vector_polyline(CsVectorCanvas*c,const CsVec2*p,uint32_t n,CsColor color,float w){if(!c||!p||!n||!c->backend.polyline)return;CsVec2*tmp=new(std::nothrow) CsVec2[n];if(!tmp)return;for(uint32_t i=0;i<n;i++)tmp[i]=point(c,p[i]);c->backend.polyline(c->backend.user,tmp,n,color,w*scale(c));delete[]tmp;}
extern "C" void cs_vector_clip(CsVectorCanvas*c,CsRect r,int enabled){if(c&&c->backend.clip)c->backend.clip(c->backend.user,rect(c,r),enabled);}

extern "C" void cs_vector_sdf(CsVectorCanvas*c,const uint8_t*p,int w,int h,int stride,float x,float y,float dw,float dh,float smoothing,CsColor color){if(!c||!p||!c->backend.sdf)return;CsVec2 a=point(c,{x,y}),b=point(c,{x+dw,y+dh});c->backend.sdf(c->backend.user,p,w,h,stride,a.x,a.y,b.x-a.x,b.y-a.y,smoothing/scale(c),color);}
static void text_sdf(void*u,const uint8_t*p,int w,int h,int stride,float x,float y,float dw,float dh,float smoothing){
 CsVectorCanvas*c=(CsVectorCanvas*)u;if(!c||!c->backend.sdf)return;CsVec2 a=point(c,{x,y}),b=point(c,{x+dw,y+dh});
 c->backend.sdf(c->backend.user,p,w,h,stride,a.x,a.y,b.x-a.x,b.y-a.y,smoothing/scale(c),c->text_color);
}
extern "C" void cs_vector_set_font(CsVectorCanvas*c,CsFontSystem*f){if(c)c->font=f;}
extern "C" int cs_vector_text(CsVectorCanvas*c,const char*t,int n,float x,float baseline,float size,CsColor color){
 if(!c||!c->font||!c->backend.sdf||!t||n<0||size<=0)return 0;
 CsVec2 origin=point(c,{x,baseline});c->text_color=color;
 return cs_font_draw_utf8(c->font,t,n,origin.x,origin.y,size*scale(c),text_sdf,c);
}
extern "C" int cs_vector_measure_text(CsVectorCanvas*c,const char*t,int n,float size,CsVectorTextMetrics*m){
 if(!c||!c->font||!t||n<0||size<=0||!m)return 0;
 float width=0;if(!cs_font_measure_utf8(c->font,t,n,&width))return 0;
 m->width=width*size*scale(c);m->ascent=0.8f*size*scale(c);m->descent=0.2f*size*scale(c);return 1;
}
