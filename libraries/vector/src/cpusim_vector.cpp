#include "cpusim_vector.h"
#include <cstdint>
#include <new>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>
struct DebugBox { char name[64]; CsRect bounds; };
struct TextCommand { std::string text; float x,baseline,size,max_width; CsColor color; CsFontSystem* font; float m00,m01,m10,m11,tx,ty; CsRect clip; uint32_t clip_depth; int clip_enabled; };
static const size_t MAX_TEXT_COMMANDS=128,MAX_TEXT_BYTES=16384,MAX_BATCH_GLYPHS=1024;
struct CsVectorCanvas { CsVectorBackend backend; CsRect clip_stack[16]; int clip_enabled_stack[16]; uint32_t clip_depth; int clip_enabled; float m00,m01,m10,m11,tx,ty; CsFontSystem* font; CsColor text_color; DebugBox boxes[CS_VECTOR_DEBUG_MAX_LAYOUT_BOXES]; CsRect draws[CS_VECTOR_DEBUG_MAX_DRAWS]; uint32_t box_count,draw_count; uint32_t text_command_count,text_commands_culled,glyphs_considered,glyphs_culled,glyphs_submitted; void (*sdf_batch)(void*,const CsVectorSdfGlyph*,uint32_t); int overlay,debug_drawing,text_batch,collecting_glyphs; size_t text_bytes; std::vector<TextCommand> text_commands; std::vector<CsVectorSdfGlyph> batch_glyphs; std::vector<CsVec2> point_scratch; };
static CsVec2 point(const CsVectorCanvas*c,CsVec2 p){return {p.x*c->m00+p.y*c->m01+c->tx,p.x*c->m10+p.y*c->m11+c->ty};}
static void record_draw(CsVectorCanvas*c,CsRect r){if(!c||c->debug_drawing||c->draw_count>=CS_VECTOR_DEBUG_MAX_DRAWS)return;c->draws[c->draw_count++]=r;}
static CsRect overlap_rect(CsRect a,CsRect b){float l=std::max(a.x,b.x),t=std::max(a.y,b.y),r=std::min(a.x+a.width,b.x+b.width),d=std::min(a.y+a.height,b.y+b.height);return {l,t,std::max(0.0f,r-l),std::max(0.0f,d-t)};}
static float overlap_area(CsRect a,CsRect b){CsRect r=overlap_rect(a,b);return r.width*r.height;}
static float scale(const CsVectorCanvas*c){return std::sqrt((c->m00*c->m00+c->m01*c->m01+c->m10*c->m10+c->m11*c->m11)*.5f);}
static CsRect rect(const CsVectorCanvas*c,CsRect r){CsVec2 a=point(c,{r.x,r.y}),b=point(c,{r.x+r.width,r.y}),d=point(c,{r.x,r.y+r.height}),e=point(c,{r.x+r.width,r.y+r.height});float l=std::min(std::min(a.x,b.x),std::min(d.x,e.x)),t=std::min(std::min(a.y,b.y),std::min(d.y,e.y)),rr=std::max(std::max(a.x,b.x),std::max(d.x,e.x)),bb=std::max(std::max(a.y,b.y),std::max(d.y,e.y));return {l,t,rr-l,bb-t};}
extern "C" CsVectorCanvas* cs_vector_create(const CsVectorBackend*b){if(!b)return 0;CsVectorCanvas*c=new(std::nothrow) CsVectorCanvas();if(c){c->backend=*b;c->m00=c->m11=1;c->m01=c->m10=0;c->tx=c->ty=0;c->font=0;c->text_color={255,255,255,255};c->box_count=c->draw_count=0;c->text_command_count=c->text_commands_culled=c->glyphs_considered=c->glyphs_culled=c->glyphs_submitted=0;c->overlay=0;c->debug_drawing=0;c->sdf_batch=0;c->text_batch=0;c->collecting_glyphs=0;c->text_bytes=0;c->clip_depth=0;c->clip_enabled=0;c->text_commands.reserve(32);c->batch_glyphs.reserve(256);c->point_scratch.reserve(256);}return c;}
extern "C" void cs_vector_destroy(CsVectorCanvas*c){delete c;}
extern "C" void cs_vector_set_transform(CsVectorCanvas*c,float m00,float m01,float m10,float m11,float tx,float ty){if(c){c->m00=m00;c->m01=m01;c->m10=m10;c->m11=m11;c->tx=tx;c->ty=ty;}}
extern "C" void cs_vector_begin(CsVectorCanvas*c){if(c&&c->backend.begin)c->backend.begin(c->backend.user);}
extern "C" void cs_vector_end(CsVectorCanvas*c){if(c&&c->backend.end)c->backend.end(c->backend.user);}
extern "C" void cs_vector_line(CsVectorCanvas*c,CsVec2 a,CsVec2 b,CsColor color,float w){if(c&&c->backend.line){CsVec2 pa=point(c,a),pb=point(c,b);float sw=w*scale(c);record_draw(c,{std::min(pa.x,pb.x)-sw*.5f,std::min(pa.y,pb.y)-sw*.5f,std::fabs(pb.x-pa.x)+sw,std::fabs(pb.y-pa.y)+sw});c->backend.line(c->backend.user,pa,pb,color,sw);}}
extern "C" void cs_vector_rect(CsVectorCanvas*c,CsRect r,CsVectorStyle s){if(c&&c->backend.rect){r=rect(c,r);record_draw(c,r);s.stroke_width*=scale(c);c->backend.rect(c->backend.user,r,s);}}
extern "C" void cs_vector_circle(CsVectorCanvas*c,CsVec2 p,float radius,CsVectorStyle s){if(c&&c->backend.circle){p=point(c,p);float r=radius*scale(c);record_draw(c,{p.x-r,p.y-r,2*r,2*r});s.stroke_width*=scale(c);c->backend.circle(c->backend.user,p,r,s);}}
extern "C" void cs_vector_polyline(CsVectorCanvas*c,const CsVec2*p,uint32_t n,CsColor color,float w){if(!c||!p||!n||!c->backend.polyline)return;c->point_scratch.resize(n);CsVec2*tmp=c->point_scratch.data();float l=0,t=0,r=0,b=0;for(uint32_t i=0;i<n;i++){tmp[i]=point(c,p[i]);if(!i)l=r=tmp[i].x,t=b=tmp[i].y;else{l=std::min(l,tmp[i].x);r=std::max(r,tmp[i].x);t=std::min(t,tmp[i].y);b=std::max(b,tmp[i].y);}}float sw=w*scale(c);record_draw(c,{l-sw*.5f,t-sw*.5f,r-l+sw,b-t+sw});c->backend.polyline(c->backend.user,tmp,n,color,sw);}
extern "C" void cs_vector_clip(CsVectorCanvas*c,CsRect r,int enabled){
 if(!c)return;c->clip_enabled=enabled!=0;
 if(c->clip_enabled)c->clip_stack[c->clip_depth]=rect(c,r);
 if(c->backend.clip)c->backend.clip(c->backend.user,c->clip_enabled?c->clip_stack[c->clip_depth]:CsRect{0,0,0,0},c->clip_enabled);
}
extern "C" int cs_vector_push_clip(CsVectorCanvas*c,CsRect r){
 if(!c||c->clip_depth>=15)return 0;CsRect next=rect(c,r);uint32_t depth=c->clip_depth+1;c->clip_enabled_stack[depth]=c->clip_enabled;
 if(c->clip_enabled)next=overlap_rect(c->clip_stack[c->clip_depth],next);
 c->clip_depth=depth;c->clip_stack[depth]=next;c->clip_enabled=1;
 if(c->backend.clip)c->backend.clip(c->backend.user,next,1);return 1;
}
extern "C" int cs_vector_pop_clip(CsVectorCanvas*c){
 if(!c||!c->clip_depth)return 0;--c->clip_depth;c->clip_enabled=c->clip_enabled_stack[c->clip_depth+1];
 if(c->backend.clip)c->backend.clip(c->backend.user,c->clip_enabled?c->clip_stack[c->clip_depth]:CsRect{0,0,0,0},c->clip_enabled);return 1;
}
static int visible_rect(const CsVectorCanvas*c,CsRect r){
 if(!c||!c->clip_enabled)return 1;CsRect v=overlap_rect(r,c->clip_stack[c->clip_depth]);return v.width>0.0f&&v.height>0.0f;
}

extern "C" void cs_vector_sdf(CsVectorCanvas*c,const uint8_t*p,int w,int h,int stride,float x,float y,float dw,float dh,float smoothing,CsColor color){if(!c||!p||!c->backend.sdf)return;CsVec2 a=point(c,{x,y}),b=point(c,{x+dw,y+dh});CsRect bounds={std::min(a.x,b.x),std::min(a.y,b.y),std::fabs(b.x-a.x),std::fabs(b.y-a.y)};if(!visible_rect(c,bounds))return;record_draw(c,bounds);c->backend.sdf(c->backend.user,p,w,h,stride,a.x,a.y,b.x-a.x,b.y-a.y,smoothing/scale(c),color);}
static int text_command_visible(CsVectorCanvas*c,CsFontSystem*f,const char*t,int n,float x,float baseline,float size,float max_width=0){if(!c||!f||!c->clip_enabled)return 1;float advance=0,ascent=0,descent=0;if(!cs_font_measure_utf8_metrics(f,t,n,&advance,&ascent,&descent))return 1;if(max_width>0)advance=std::min(advance,max_width/size);float margin=8.0f;CsRect local={x-margin*size,baseline-(ascent+margin)*size,(advance+2.0f*margin)*size,(ascent+descent+2.0f*margin)*size};return visible_rect(c,rect(c,local));}
static int text_glyph_visible(void*u,float x,float y,float w,float h){CsVectorCanvas*c=(CsVectorCanvas*)u;if(!c)return 0;c->glyphs_considered++;CsVec2 a=point(c,{x,y}),b=point(c,{x+w,y+h});CsRect bounds={std::min(a.x,b.x),std::min(a.y,b.y),std::fabs(b.x-a.x),std::fabs(b.y-a.y)};if(!visible_rect(c,bounds)){c->glyphs_culled++;return 0;}return 1;}
static void text_sdf(void*u,const uint8_t*p,int w,int h,int stride,float x,float y,float dw,float dh,float smoothing){
 CsVectorCanvas*c=(CsVectorCanvas*)u;if(!c||(!c->backend.sdf&&!c->sdf_batch))return;CsVec2 a=point(c,{x,y}),b=point(c,{x+dw,y+dh});CsRect bounds={std::min(a.x,b.x),std::min(a.y,b.y),std::fabs(b.x-a.x),std::fabs(b.y-a.y)};if(!visible_rect(c,bounds)){c->glyphs_culled++;return;}c->glyphs_submitted++;record_draw(c,bounds);
 CsVectorSdfGlyph g={p,w,h,stride,a.x,a.y,b.x-a.x,b.y-a.y,smoothing/scale(c),c->text_color};
 if(c->collecting_glyphs){if(c->batch_glyphs.size()>=MAX_BATCH_GLYPHS){if(c->sdf_batch)c->sdf_batch(c->backend.user,c->batch_glyphs.data(),(uint32_t)c->batch_glyphs.size());else if(c->backend.sdf)for(size_t i=0;i<c->batch_glyphs.size();++i){const CsVectorSdfGlyph&q=c->batch_glyphs[i];c->backend.sdf(c->backend.user,q.pixels,q.width,q.height,q.stride,q.x,q.y,q.width_px,q.height_px,q.smoothing,q.color);}c->batch_glyphs.clear();}c->batch_glyphs.push_back(g);return;}
 if(c->backend.sdf)c->backend.sdf(c->backend.user,p,w,h,stride,a.x,a.y,b.x-a.x,b.y-a.y,smoothing/scale(c),c->text_color);
}
extern "C" void cs_vector_set_font(CsVectorCanvas*c,CsFontSystem*f){if(c)c->font=f;}
static int vector_text_impl(CsVectorCanvas*c,const char*t,int n,float x,float baseline,float size,float max_width,CsColor color){
 if(!c||!c->font||(!c->backend.sdf&&!c->sdf_batch)||!t||n<0||size<=0||max_width<0)return 0;
 if(c->text_batch){if(c->text_commands.size()>=MAX_TEXT_COMMANDS||(size_t)n>MAX_TEXT_BYTES-c->text_bytes)return 0;TextCommand cmd;cmd.text.assign(t,(size_t)n);c->text_bytes+=(size_t)n;cmd.x=x;cmd.baseline=baseline;cmd.size=size;cmd.max_width=max_width;cmd.color=color;cmd.font=c->font;cmd.m00=c->m00;cmd.m01=c->m01;cmd.m10=c->m10;cmd.m11=c->m11;cmd.tx=c->tx;cmd.ty=c->ty;cmd.clip_depth=c->clip_depth;cmd.clip_enabled=c->clip_enabled;cmd.clip=c->clip_enabled?c->clip_stack[c->clip_depth]:CsRect{0,0,0,0};c->text_commands.push_back(cmd);c->text_command_count++;return 1;}
 c->text_color=color;c->text_command_count++;if(!text_command_visible(c,c->font,t,n,x,baseline,size,max_width)){c->text_commands_culled++;return 0;}
 return max_width>0?cs_font_draw_utf8_ellipsis(c->font,t,n,x,baseline,size,max_width/size,text_glyph_visible,text_sdf,c):cs_font_draw_utf8_visible(c->font,t,n,x,baseline,size,text_glyph_visible,text_sdf,c);
}
extern "C" int cs_vector_text(CsVectorCanvas*c,const char*t,int n,float x,float baseline,float size,CsColor color){return vector_text_impl(c,t,n,x,baseline,size,0,color);}
extern "C" int cs_vector_text_ellipsis(CsVectorCanvas*c,const char*t,int n,float x,float baseline,float size,float max_width,CsColor color){if(max_width<=0)return 0;return vector_text_impl(c,t,n,x,baseline,size,max_width,color);}
extern "C" void cs_vector_set_sdf_batch_backend(CsVectorCanvas*c,void(*fn)(void*,const CsVectorSdfGlyph*,uint32_t)){if(c)c->sdf_batch=fn;}
extern "C" int cs_vector_begin_text_batch(CsVectorCanvas*c){if(!c||c->text_batch)return 0;c->text_commands.clear();c->batch_glyphs.clear();c->text_bytes=0;c->text_batch=1;return 1;}
extern "C" int cs_vector_end_text_batch(CsVectorCanvas*c){
 if(!c||!c->text_batch)return 0;
 const float m00=c->m00,m01=c->m01,m10=c->m10,m11=c->m11,tx=c->tx,ty=c->ty;CsFontSystem*font=c->font;CsColor color=c->text_color;const int clip_enabled=c->clip_enabled;const uint32_t clip_depth=c->clip_depth;const CsRect active_clip=c->clip_stack[c->clip_depth];
 c->text_batch=0;c->collecting_glyphs=1;
 for(size_t i=0;i<c->text_commands.size();++i){const TextCommand&cmd=c->text_commands[i];c->m00=cmd.m00;c->m01=cmd.m01;c->m10=cmd.m10;c->m11=cmd.m11;c->tx=cmd.tx;c->ty=cmd.ty;c->font=cmd.font;c->text_color=cmd.color;c->clip_depth=cmd.clip_depth;c->clip_enabled=cmd.clip_enabled;if(cmd.clip_enabled)c->clip_stack[c->clip_depth]=cmd.clip;if(!text_command_visible(c,c->font,cmd.text.data(),(int)cmd.text.size(),cmd.x,cmd.baseline,cmd.size,cmd.max_width)){c->text_commands_culled++;continue;}if(cmd.max_width>0)cs_font_draw_utf8_ellipsis(c->font,cmd.text.data(),(int)cmd.text.size(),cmd.x,cmd.baseline,cmd.size,cmd.max_width/cmd.size,text_glyph_visible,text_sdf,c);else cs_font_draw_utf8_visible(c->font,cmd.text.data(),(int)cmd.text.size(),cmd.x,cmd.baseline,cmd.size,text_glyph_visible,text_sdf,c);}
 c->collecting_glyphs=0;
 if(!c->batch_glyphs.empty()){if(c->sdf_batch)c->sdf_batch(c->backend.user,c->batch_glyphs.data(),(uint32_t)c->batch_glyphs.size());else if(c->backend.sdf)for(size_t i=0;i<c->batch_glyphs.size();++i){const CsVectorSdfGlyph&g=c->batch_glyphs[i];c->backend.sdf(c->backend.user,g.pixels,g.width,g.height,g.stride,g.x,g.y,g.width_px,g.height_px,g.smoothing,g.color);}}
 c->m00=m00;c->m01=m01;c->m10=m10;c->m11=m11;c->tx=tx;c->ty=ty;c->font=font;c->text_color=color;c->clip_enabled=clip_enabled;c->clip_depth=clip_depth;c->clip_stack[clip_depth]=active_clip;c->text_commands.clear();c->batch_glyphs.clear();c->text_bytes=0;return 1;
}
extern "C" int cs_vector_measure_text(CsVectorCanvas*c,const char*t,int n,float size,CsVectorTextMetrics*m){
 if(!c||!c->font||!t||n<0||size<=0||!m)return 0;
 float width=0;if(!cs_font_measure_utf8(c->font,t,n,&width))return 0;
 m->width=width*size*scale(c);m->ascent=0.8f*size*scale(c);m->descent=0.2f*size*scale(c);return 1;
}

extern "C" void cs_vector_debug_reset(CsVectorCanvas*c){if(c){c->box_count=0;c->draw_count=0;c->text_command_count=0;c->text_commands_culled=0;c->glyphs_considered=0;c->glyphs_culled=0;c->glyphs_submitted=0;}}
extern "C" int cs_vector_debug_layout_box(CsVectorCanvas*c,const char*name,CsRect bounds){if(!c||!name||c->box_count>=CS_VECTOR_DEBUG_MAX_LAYOUT_BOXES)return 0;DebugBox&b=c->boxes[c->box_count++];std::strncpy(b.name,name,sizeof(b.name)-1);b.name[sizeof(b.name)-1]=0;b.bounds=bounds;return 1;}
extern "C" void cs_vector_debug_set_overlay(CsVectorCanvas*c,int enabled){if(c)c->overlay=enabled!=0;}
extern "C" void cs_vector_debug_get_stats(const CsVectorCanvas*c,CsVectorDebugStats*out){if(!c||!out)return;uint32_t pairs=0;for(uint32_t i=0;i<c->draw_count;i++)for(uint32_t j=i+1;j<c->draw_count;j++)if(overlap_area(c->draws[i],c->draws[j])>0)pairs++;out->layout_boxes=c->box_count;out->draw_calls=c->draw_count;out->overdraw_pairs=pairs;out->text_commands=c->text_command_count;out->text_commands_culled=c->text_commands_culled;out->glyphs_considered=c->glyphs_considered;out->glyphs_culled=c->glyphs_culled;out->glyphs_submitted=c->glyphs_submitted;}
extern "C" void cs_vector_debug_draw_overlay(CsVectorCanvas*c){if(!c||!c->overlay||!c->backend.rect)return;c->debug_drawing=1;CsVectorStyle box={};box.stroke={40,170,255,230};box.fill={0,0,0,0};box.stroke_width=1;for(uint32_t i=0;i<c->box_count;i++){CsRect r=rect(c,c->boxes[i].bounds);c->backend.rect(c->backend.user,r,box);if(c->font&&c->backend.sdf&&c->boxes[i].name[0]){c->text_color={40,170,255,255};cs_font_draw_utf8(c->font,c->boxes[i].name,(int)std::strlen(c->boxes[i].name),c->boxes[i].bounds.x+2,c->boxes[i].bounds.y+12,1.0f,text_sdf,c);}}for(uint32_t i=0;i<c->draw_count;i++)for(uint32_t j=i+1;j<c->draw_count;j++)if(overlap_area(c->draws[i],c->draws[j])>0){CsVectorStyle heat={};heat.filled=1;heat.fill={255,40,40,42};heat.stroke={255,40,40,0};c->backend.rect(c->backend.user,overlap_rect(c->draws[i],c->draws[j]),heat);}c->debug_drawing=0;}
