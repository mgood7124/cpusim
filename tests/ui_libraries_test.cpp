#include "cpusim_input.h"
#include "cpusim_vector.h"
#include "cpusim_components.h"
#include <cassert>
#include <cstring>
struct DrawCount { int lines,rects,circles,clips,sdfs,batches,glyphs; CsVec2 last; };
static const uint8_t test_glyph_pixels[16]={0,0,0,0,255,255,0,0,0,0,0,0,255,255,0,0};
static uint32_t test_glyph_index(void*,uint32_t cp){return cp=='A'?'A':0;}
static int test_glyph_raster(void*,uint32_t id,int,CsFontBitmap*b){if(id!='A')return 0;b->pixels=test_glyph_pixels;b->width=4;b->height=4;b->stride=4;b->advance=5;b->bearing_x=0;b->bearing_y=4;return 1;}
static int test_glyph_metrics(void*,uint32_t id,int,CsFontGlyphMetrics*m){if(id!='A')return 0;m->width=4;m->height=4;m->advance=5;m->bearing_x=0;m->bearing_y=4;return 1;}
static void line(void*u,CsVec2 a,CsVec2,CsColor,float){DrawCount*d=(DrawCount*)u;d->lines++;d->last=a;}
static void rect_cb(void*u,CsRect,CsVectorStyle){((DrawCount*)u)->rects++;}
static void circle_cb(void*u,CsVec2,float,CsVectorStyle){((DrawCount*)u)->circles++;}
static void clip_cb(void*u,CsRect,int){((DrawCount*)u)->clips++;}
static void sdf_cb(void*u,const uint8_t*p,int,int,int,float,float,float,float,float,CsColor color){DrawCount*d=(DrawCount*)u;assert(p&&color.a==255);d->sdfs++;}
static void sdf_batch_cb(void*u,const CsVectorSdfGlyph*g,uint32_t n){DrawCount*d=(DrawCount*)u;assert(g&&n);d->batches++;d->glyphs+=(int)n;}
int main(){
 assert(cs_components_count()==9);
 const CsComponentDescriptor* component=cs_components_get(2);assert(component&&component->gate_type==2&&std::strcmp(component->name,"AND")==0);
 CsComponentItem palette[16]={};int palette_count=cs_components_layout({0,0,320,220},40,8,palette,16);assert(palette_count==9);
 assert(palette[0].bounds.x==0&&palette[1].bounds.x>palette[0].bounds.x);
 assert(palette[0].bounds.y==palette[1].bounds.y&&palette[2].bounds.y>palette[0].bounds.y);
 CsInputContext*in=cs_input_create();assert(in);
 CsInputEvent e={};e.type=CS_INPUT_POINTER_DOWN;e.device=CS_DEVICE_TOUCH;e.code=CS_BUTTON_PRIMARY;e.x=23;e.y=42;
 assert(cs_input_push(in,&e));CsInputEvent out={};assert(cs_input_poll(in,&out));assert(cs_input_dispatch(in,&out));
 CsInputState state={};assert(cs_input_state(in,&state));
 CsInputEvent moves[4]={};
 for(int i=0;i<4;i++){moves[i].type=CS_INPUT_POINTER_MOVE;moves[i].device=CS_DEVICE_TOUCH;moves[i].source=CS_SOURCE_FINGER;moves[i].pointer_id=7;moves[i].x=10+i*5;moves[i].y=20+i*3;moves[i].timestamp=100+i;moves[i].dx=5;moves[i].dy=3;}
 assert(cs_input_push_batch(in,moves,4));assert(cs_input_poll(in,&out));assert(out.type==CS_INPUT_POINTER_MOVE&&out.x==25&&out.y==29&&out.history_count==3&&out.history[0].x==10&&out.history[2].x==20);
 assert(cs_input_dispatch(in,&out));assert(cs_input_state(in,&state)&&state.pointer_x==25&&state.pointer_y==29);
 CsInputEvent boundaries[3]={};boundaries[0].type=CS_INPUT_POINTER_MOVE;boundaries[0].device=CS_DEVICE_TOUCH;boundaries[0].pointer_id=9;boundaries[0].x=1;
 boundaries[1].type=CS_INPUT_POINTER_UP;boundaries[1].device=CS_DEVICE_TOUCH;boundaries[1].pointer_id=9;
 boundaries[2]=boundaries[0];boundaries[2].x=2;
 assert(cs_input_push_batch(in,boundaries,3));assert(cs_input_poll(in,&out)&&out.type==CS_INPUT_POINTER_MOVE);assert(cs_input_poll(in,&out)&&out.type==CS_INPUT_POINTER_UP);assert(cs_input_poll(in,&out)&&out.type==CS_INPUT_POINTER_MOVE);assert(state.pointer_down&&state.pointer_x==23&&state.pointer_y==42);
 e={};e.type=CS_INPUT_FOCUS;e.value=0;assert(cs_input_dispatch(in,&e));assert(cs_input_state(in,&state));assert(!state.focused&&!state.pointer_down);
 e={};e.type=CS_INPUT_ROTATE;e.value=1;assert(cs_input_dispatch(in,&e));assert(cs_input_state(in,&state)&&state.orientation==1);
 assert(cs_input_gamepad_button(in,CS_BUTTON_DPAD_LEFT,1,10));assert(cs_input_state(in,&state));assert(state.last_source==CS_SOURCE_KEYBOARD&&(state.keys[CS_KEY_LEFT>>5]&(1u<<(CS_KEY_LEFT&31))));
 assert(cs_input_gamepad_button(in,CS_BUTTON_DPAD_LEFT,0,11));assert(cs_input_state(in,&state));assert(!(state.keys[CS_KEY_LEFT>>5]&(1u<<(CS_KEY_LEFT&31))));
 assert(cs_input_gamepad_button(in,CS_BUTTON_ACCEPT,1,12));assert(cs_input_state(in,&state));assert(state.last_source==CS_SOURCE_FINGER&&(state.finger_buttons&(1u<<CS_BUTTON_PRIMARY)));
 assert(cs_input_gamepad_button(in,CS_BUTTON_ACCEPT,0,13));assert(cs_input_gamepad_button(in,CS_BUTTON_BACK,1,14));assert(cs_input_state(in,&state));assert(state.last_source==CS_SOURCE_FINGER&&(state.finger_buttons&(1u<<CS_BUTTON_BACK)));
 assert(cs_input_gamepad_button(in,CS_BUTTON_BACK,0,15));
 e={};e.type=CS_INPUT_KEY_DOWN;e.device=CS_DEVICE_KEYBOARD;e.code=CS_KEY_ENTER;assert(cs_input_dispatch(in,&e));assert(cs_input_state(in,&state));assert((state.keys[CS_KEY_ENTER>>5]&(1u<<(CS_KEY_ENTER&31)))&&(state.finger_buttons&(1u<<CS_BUTTON_PRIMARY))&&(state.buttons&(1u<<CS_BUTTON_PRIMARY)));
 e.type=CS_INPUT_KEY_UP;assert(cs_input_dispatch(in,&e));assert(cs_input_state(in,&state));assert(!(state.finger_buttons&(1u<<CS_BUTTON_PRIMARY))&&!(state.buttons&(1u<<CS_BUTTON_PRIMARY)));
 e={};e.type=CS_INPUT_KEY_DOWN;e.device=CS_DEVICE_KEYBOARD;e.code=CS_KEY_BACKSPACE;assert(cs_input_dispatch(in,&e));assert(cs_input_state(in,&state));assert((state.finger_buttons&(1u<<CS_BUTTON_BACK))&&(state.buttons&(1u<<CS_BUTTON_BACK)));
 e.type=CS_INPUT_KEY_UP;assert(cs_input_dispatch(in,&e));assert(cs_input_state(in,&state));assert(!(state.finger_buttons&(1u<<CS_BUTTON_BACK))&&!(state.buttons&(1u<<CS_BUTTON_BACK)));
 e={};e.type=CS_INPUT_KEY_DOWN;e.device=CS_DEVICE_KEYBOARD;e.code=CS_KEY_SLASH;e.timestamp=30;assert(cs_input_dispatch(in,&e));assert(cs_input_state(in,&state));assert(state.last_gesture==CS_GESTURE_LONG_PRESS&&(state.finger_buttons&(1u<<CS_BUTTON_TRIANGLE)));
 e.type=CS_INPUT_KEY_UP;assert(cs_input_dispatch(in,&e));assert(cs_input_state(in,&state));assert(!(state.finger_buttons&(1u<<CS_BUTTON_TRIANGLE)));
 e={};e.type=CS_INPUT_KEY_DOWN;e.device=CS_DEVICE_KEYBOARD;e.code=CS_KEY_ENTER;e.timestamp=100;assert(cs_input_dispatch(in,&e));assert(cs_input_advance_time(in,599));assert(cs_input_state(in,&state));assert(!state.enter_long_press_fired);assert(cs_input_advance_time(in,600));assert(cs_input_state(in,&state));assert(state.last_gesture==CS_GESTURE_LONG_PRESS&&state.enter_long_press_fired&&(state.finger_buttons&(1u<<CS_BUTTON_TRIANGLE)));
 e.type=CS_INPUT_KEY_UP;e.timestamp=610;assert(cs_input_dispatch(in,&e));assert(cs_input_state(in,&state));assert(!(state.finger_buttons&(1u<<CS_BUTTON_PRIMARY))&&!(state.finger_buttons&(1u<<CS_BUTTON_TRIANGLE)));

 e={};e.type=CS_INPUT_POINTER_DOWN;e.device=CS_DEVICE_TOUCH;e.source=CS_SOURCE_FINGER;e.pointer_id=3;e.code=CS_BUTTON_PRIMARY;assert(cs_input_dispatch(in,&e));
 e.pointer_id=4;e.x=40;assert(cs_input_dispatch(in,&e));assert(cs_input_state(in,&state)&&state.active_fingers==2);
 assert(cs_input_finger_gesture(in,CS_GESTURE_TWO_FINGER_TAP,2,20,30,0,0,1.0f,0.0f,20));assert(cs_input_state(in,&state));assert(state.last_source==CS_SOURCE_FINGER&&state.last_gesture==CS_GESTURE_LONG_PRESS&&state.last_contact_count==2);
 assert(cs_input_finger_gesture(in,CS_GESTURE_PAN,2,25,35,5,5,1.0f,0.0f,21));assert(cs_input_state(in,&state)&&state.gesture_dx==5&&state.gesture_dy==5);
 e={};e.type=CS_INPUT_POINTER_UP;e.device=CS_DEVICE_TOUCH;e.source=CS_SOURCE_FINGER;e.pointer_id=3;e.code=CS_BUTTON_PRIMARY;assert(cs_input_dispatch(in,&e));e.pointer_id=4;assert(cs_input_dispatch(in,&e));assert(cs_input_state(in,&state)&&state.active_fingers==0&&!state.pointer_down);
 cs_input_destroy(in);
 DrawCount count={};CsVectorBackend backend={};backend.user=&count;backend.line=line;backend.rect=rect_cb;backend.circle=circle_cb;backend.clip=clip_cb;backend.sdf=sdf_cb;
 CsVectorCanvas*v=cs_vector_create(&backend);assert(v);cs_vector_set_sdf_batch_backend(v,sdf_batch_cb);cs_vector_set_transform(v,2,3,10,20,0,0);
 CsColor color={255,255,255,255};cs_vector_line(v,{1,2},{3,4},color,1);assert(count.lines==1&&count.last.x==12&&count.last.y==26);
 CsVectorStyle style={};cs_vector_rect(v,{0,0,10,10},style);cs_vector_circle(v,{2,3},4,style);cs_vector_clip(v,{0,0,5,5},1);
 assert(count.rects==1&&count.circles==1&&count.clips==1);
 cs_vector_debug_reset(v);assert(cs_vector_debug_layout_box(v,"root",{0,0,100,80}));assert(cs_vector_debug_layout_box(v,"child",{10,10,30,20}));
 cs_vector_rect(v,{0,0,20,20},style);cs_vector_rect(v,{10,10,20,20},style);
 CsVectorDebugStats stats={};cs_vector_debug_get_stats(v,&stats);assert(stats.layout_boxes==2&&stats.draw_calls==2&&stats.overdraw_pairs==1);
 cs_vector_debug_set_overlay(v,1);cs_vector_debug_draw_overlay(v);assert(count.rects==6); // three content rects, two layout bounds, one overlap heatmap
 cs_vector_debug_set_overlay(v,0);CsFontFace face={};face.glyph_index=test_glyph_index;face.rasterize=test_glyph_raster;face.metrics=test_glyph_metrics;CsFontSystem*font=cs_font_create(&face,16,4);assert(font);cs_vector_set_font(v,font);cs_vector_debug_reset(v);assert(cs_vector_text(v,"A",1,100,100,1,color)==0);CsVectorDebugStats text_stats={};cs_vector_debug_get_stats(v,&text_stats);assert(text_stats.text_commands==1&&text_stats.text_commands_culled==1&&text_stats.glyphs_submitted==0&&count.sdfs==0);cs_font_destroy(font);assert(cs_vector_begin_text_batch(v));assert(!cs_vector_begin_text_batch(v));assert(cs_vector_end_text_batch(v));assert(!cs_vector_end_text_batch(v));cs_vector_destroy(v);
 return 0;
}
