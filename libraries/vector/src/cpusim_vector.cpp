#include "cpusim_vector.h"
#include <new>
struct CsVectorCanvas { CsVectorBackend backend; float sx,sy,tx,ty; };
static CsVec2 point(const CsVectorCanvas*c,CsVec2 p){return {p.x*c->sx+c->tx,p.y*c->sy+c->ty};}
static CsRect rect(const CsVectorCanvas*c,CsRect r){CsVec2 p=point(c,{r.x,r.y});return {p.x,p.y,r.width*c->sx,r.height*c->sy};}
extern "C" CsVectorCanvas* cs_vector_create(const CsVectorBackend*b){if(!b)return 0;CsVectorCanvas*c=new(std::nothrow) CsVectorCanvas();if(c){c->backend=*b;c->sx=c->sy=1;c->tx=c->ty=0;}return c;}
extern "C" void cs_vector_destroy(CsVectorCanvas*c){delete c;}
extern "C" void cs_vector_set_transform(CsVectorCanvas*c,float sx,float sy,float tx,float ty,float,float){if(c){c->sx=sx;c->sy=sy;c->tx=tx;c->ty=ty;}}
extern "C" void cs_vector_begin(CsVectorCanvas*c){if(c&&c->backend.begin)c->backend.begin(c->backend.user);}
extern "C" void cs_vector_end(CsVectorCanvas*c){if(c&&c->backend.end)c->backend.end(c->backend.user);}
extern "C" void cs_vector_line(CsVectorCanvas*c,CsVec2 a,CsVec2 b,CsColor color,float w){if(c&&c->backend.line)c->backend.line(c->backend.user,point(c,a),point(c,b),color,w*((c->sx+c->sy)*.5f));}
extern "C" void cs_vector_rect(CsVectorCanvas*c,CsRect r,CsVectorStyle s){if(c&&c->backend.rect){r=rect(c,r);s.stroke_width*=((c->sx+c->sy)*.5f);c->backend.rect(c->backend.user,r,s);}}
extern "C" void cs_vector_circle(CsVectorCanvas*c,CsVec2 p,float radius,CsVectorStyle s){if(c&&c->backend.circle){p=point(c,p);s.stroke_width*=((c->sx+c->sy)*.5f);c->backend.circle(c->backend.user,p,radius*((c->sx+c->sy)*.5f),s);}}
extern "C" void cs_vector_polyline(CsVectorCanvas*c,const CsVec2*p,uint32_t n,CsColor color,float w){if(!c||!p||!n||!c->backend.polyline)return;CsVec2*tmp=new(std::nothrow) CsVec2[n];if(!tmp)return;for(uint32_t i=0;i<n;i++)tmp[i]=point(c,p[i]);c->backend.polyline(c->backend.user,tmp,n,color,w*((c->sx+c->sy)*.5f));delete[]tmp;}
extern "C" void cs_vector_clip(CsVectorCanvas*c,CsRect r,int enabled){if(c&&c->backend.clip)c->backend.clip(c->backend.user,rect(c,r),enabled);}
