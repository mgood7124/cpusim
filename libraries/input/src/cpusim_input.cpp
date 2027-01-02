#include "cpusim_input.h"
#include <new>
#include <cstring>
struct CsInputContext {
 CsInputEvent queue[CS_INPUT_QUEUE_CAPACITY];
 uint32_t head,tail,count;
 CsInputState state;
 uint32_t finger_ids[CS_INPUT_MAX_FINGERS];
};
extern "C" CsInputContext* cs_input_create(void){CsInputContext*c=new(std::nothrow) CsInputContext();if(c)cs_input_reset(c);return c;}
extern "C" void cs_input_destroy(CsInputContext*c){delete c;}
extern "C" void cs_input_reset(CsInputContext*c){if(c){std::memset(c,0,sizeof(*c));c->state.focused=1;c->state.gesture_scale=1.0f;}}
extern "C" int cs_input_push(CsInputContext*c,const CsInputEvent*e){
 if(!c||!e)return 0;
 /* Merge only adjacent moves for the same contact; transitions are barriers. */
 if(e->type==CS_INPUT_POINTER_MOVE&&c->count){
  uint32_t last=(c->tail+CS_INPUT_QUEUE_CAPACITY-1)%CS_INPUT_QUEUE_CAPACITY;
  CsInputEvent*p=&c->queue[last];
  if(p->type==CS_INPUT_POINTER_MOVE&&p->device==e->device&&p->pointer_id==e->pointer_id){
   if(p->history_count>CS_INPUT_MAX_HISTORY)p->history_count=CS_INPUT_MAX_HISTORY;
   if(p->history_count<CS_INPUT_MAX_HISTORY)p->history[p->history_count++]={p->x,p->y,p->timestamp};
   else{for(uint32_t i=1;i<CS_INPUT_MAX_HISTORY;i++)p->history[i-1]=p->history[i];p->history[CS_INPUT_MAX_HISTORY-1]={p->x,p->y,p->timestamp};}
   uint32_t incoming_history=e->history_count<CS_INPUT_MAX_HISTORY?e->history_count:CS_INPUT_MAX_HISTORY;
   for(uint32_t i=0;i<incoming_history;i++){
    if(p->history_count<CS_INPUT_MAX_HISTORY)p->history[p->history_count++]=e->history[i];
    else{for(uint32_t j=1;j<CS_INPUT_MAX_HISTORY;j++)p->history[j-1]=p->history[j];p->history[CS_INPUT_MAX_HISTORY-1]=e->history[i];}
   }
   p->x=e->x;p->y=e->y;p->timestamp=e->timestamp;p->dx+=e->dx;p->dy+=e->dy;return 1;
  }
 }
 if(c->count==CS_INPUT_QUEUE_CAPACITY){c->state.dropped_events++;return 0;}
 c->queue[c->tail]=*e;c->tail=(c->tail+1)%CS_INPUT_QUEUE_CAPACITY;c->count++;return 1;
}
extern "C" int cs_input_push_batch(CsInputContext*c,const CsInputEvent*events,uint32_t count){
 if(!c||(!events&&count))return 0;int accepted=1;
 for(uint32_t i=0;i<count;i++)if(!cs_input_push(c,&events[i]))accepted=0;
 return accepted;
}
extern "C" int cs_input_poll(CsInputContext*c,CsInputEvent*out){if(!c||!out||!c->count)return 0;*out=c->queue[c->head];c->head=(c->head+1)%CS_INPUT_QUEUE_CAPACITY;c->count--;return 1;}
static void set_button(CsInputState*s,uint32_t button,int down){if(button<32){uint32_t bit=1u<<button;if(down)s->buttons|=bit;else s->buttons&=~bit;}}
static void set_key(CsInputState*s,uint32_t key,int down){if(key<256){uint32_t bit=1u<<(key&31);if(down)s->keys[key>>5]|=bit;else s->keys[key>>5]&=~bit;}}
extern "C" int cs_input_dispatch(CsInputContext*c,const CsInputEvent*e){
 if(!c||!e)return 0;CsInputState*s=&c->state;s->event_count++;
 uint32_t source=e->source;
 if(!source){source=e->device==CS_DEVICE_KEYBOARD||e->device==CS_DEVICE_GAMEPAD?CS_SOURCE_KEYBOARD:
  (e->device==CS_DEVICE_TOUCH||e->device==CS_DEVICE_MOUSE?CS_SOURCE_FINGER:CS_SOURCE_NONE);}
 if(source)s->last_source=source;
 switch(e->type){
 case CS_INPUT_POINTER_MOVE:s->pointer_x=e->x;s->pointer_y=e->y;break;
 case CS_INPUT_POINTER_DOWN:{
  s->pointer_x=e->x;s->pointer_y=e->y;s->pointer_down=1;
  if(e->device==CS_DEVICE_TOUCH||source==CS_SOURCE_FINGER){
   int found=0,free_slot=-1;for(uint32_t i=0;i<CS_INPUT_MAX_FINGERS;i++){if(c->finger_ids[i]==e->pointer_id+1)found=1;if(!c->finger_ids[i]&&free_slot<0)free_slot=(int)i;}
   if(!found&&free_slot>=0){c->finger_ids[free_slot]=e->pointer_id+1;s->active_fingers++;}
  }
  set_button(s,e->code,1);if(source==CS_SOURCE_FINGER&&e->code<32)s->finger_buttons|=1u<<e->code;break;
 }
 case CS_INPUT_POINTER_UP:case CS_INPUT_POINTER_CANCEL:{
  s->pointer_x=e->x;s->pointer_y=e->y;
  if(e->device==CS_DEVICE_TOUCH||source==CS_SOURCE_FINGER){for(uint32_t i=0;i<CS_INPUT_MAX_FINGERS;i++)if(c->finger_ids[i]==e->pointer_id+1){c->finger_ids[i]=0;if(s->active_fingers)s->active_fingers--;break;}}
  s->pointer_down=s->active_fingers?1:0;set_button(s,e->code,0);if(source==CS_SOURCE_FINGER&&e->code<32)s->finger_buttons&=~(1u<<e->code);break;
 }
 case CS_INPUT_WHEEL:s->wheel_x+=e->dx;s->wheel_y+=e->dy;break;
 case CS_INPUT_BUTTON_DOWN:case CS_INPUT_BUTTON_UP:{int down=e->type==CS_INPUT_BUTTON_DOWN;set_button(s,e->code,down);if(source==CS_SOURCE_FINGER&&e->code<32){if(down)s->finger_buttons|=1u<<e->code;else s->finger_buttons&=~(1u<<e->code);}break;}
 case CS_INPUT_KEY_DOWN:case CS_INPUT_KEY_UP:{
  int down=e->type==CS_INPUT_KEY_DOWN;set_key(s,e->code,down);
  if(e->code==CS_KEY_ENTER){
   set_button(s,CS_BUTTON_PRIMARY,down);
   if(down){s->finger_buttons|=1u<<CS_BUTTON_PRIMARY;if(!s->enter_down_timestamp){s->enter_down_timestamp=e->timestamp;s->enter_long_press_fired=0;}}
   else{s->finger_buttons&=~(1u<<CS_BUTTON_PRIMARY);if(s->enter_long_press_fired){set_button(s,CS_BUTTON_TRIANGLE,0);s->finger_buttons&=~(1u<<CS_BUTTON_TRIANGLE);}if(!s->enter_long_press_fired&&s->enter_down_timestamp&&e->timestamp>=s->enter_down_timestamp&&e->timestamp-s->enter_down_timestamp>=CS_INPUT_LONG_PRESS_MS){s->last_gesture=CS_GESTURE_LONG_PRESS;s->last_contact_count=1;s->last_source=CS_SOURCE_FINGER;}s->enter_down_timestamp=0;s->enter_long_press_fired=0;}
   s->last_source=CS_SOURCE_FINGER;
  }else if(e->code==CS_KEY_BACKSPACE){
   set_button(s,CS_BUTTON_BACK,down);if(down)s->finger_buttons|=1u<<CS_BUTTON_BACK;else s->finger_buttons&=~(1u<<CS_BUTTON_BACK);s->last_source=CS_SOURCE_FINGER;
  }else if(e->code==CS_KEY_SLASH&&down){
   s->last_gesture=CS_GESTURE_LONG_PRESS;s->last_contact_count=1;s->last_source=CS_SOURCE_FINGER;
   set_button(s,CS_BUTTON_TRIANGLE,1);s->finger_buttons|=1u<<CS_BUTTON_TRIANGLE;
  }else if(e->code==CS_KEY_SLASH&&!down){
   set_button(s,CS_BUTTON_TRIANGLE,0);s->finger_buttons&=~(1u<<CS_BUTTON_TRIANGLE);
  }
  break;
 }
 case CS_INPUT_GESTURE:
  s->last_gesture=(e->gesture==CS_GESTURE_TWO_FINGER_TAP)?CS_GESTURE_LONG_PRESS:e->gesture;
  s->last_contact_count=e->contact_count;s->gesture_dx=e->dx;s->gesture_dy=e->dy;s->gesture_scale=e->scale>0?e->scale:1.0f;s->gesture_rotation=e->rotation;
  if(e->gesture==CS_GESTURE_TWO_FINGER_TAP){s->last_source=CS_SOURCE_FINGER;}
  break;
 case CS_INPUT_FOCUS:s->focused=e->value?1:0;if(!s->focused){s->pointer_down=0;s->active_fingers=0;s->buttons=0;s->finger_buttons=0;s->enter_down_timestamp=0;s->enter_long_press_fired=0;std::memset(s->keys,0,sizeof(s->keys));std::memset(c->finger_ids,0,sizeof(c->finger_ids));}break;
 case CS_INPUT_ROTATE:s->orientation=(uint8_t)(e->value&3);break;default:break;
 }
 return 1;
}
extern "C" int cs_input_state(const CsInputContext*c,CsInputState*out){if(!c||!out)return 0;*out=c->state;return 1;}
extern "C" int cs_input_button_down(const CsInputContext*c,uint32_t b){return c&&b<32?((c->state.buttons>>b)&1u):0;}
extern "C" int cs_input_gamepad_button(CsInputContext*c,uint32_t button,int down,uint64_t timestamp){
 if(!c)return 0;CsInputEvent e={};e.timestamp=timestamp;e.device=CS_DEVICE_GAMEPAD;
 if(button==CS_BUTTON_DPAD_UP||button==CS_BUTTON_DPAD_DOWN||button==CS_BUTTON_DPAD_LEFT||button==CS_BUTTON_DPAD_RIGHT){
  e.type=down?CS_INPUT_KEY_DOWN:CS_INPUT_KEY_UP;e.source=CS_SOURCE_KEYBOARD;
  e.code=button==CS_BUTTON_DPAD_UP?CS_KEY_UP:button==CS_BUTTON_DPAD_DOWN?CS_KEY_DOWN:button==CS_BUTTON_DPAD_LEFT?CS_KEY_LEFT:CS_KEY_RIGHT;
 }else{
  e.type=down?CS_INPUT_BUTTON_DOWN:CS_INPUT_BUTTON_UP;
  if(button==CS_BUTTON_ACCEPT)e.code=CS_BUTTON_PRIMARY;
  else if(button==CS_BUTTON_BACK)e.code=CS_BUTTON_BACK;
  else e.code=button;
  e.source=(button==CS_BUTTON_ACCEPT||button==CS_BUTTON_BACK)?CS_SOURCE_FINGER:CS_SOURCE_KEYBOARD;
 }
 return cs_input_dispatch(c,&e);
}
extern "C" int cs_input_finger_gesture(CsInputContext*c,uint32_t gesture,uint32_t contacts,int32_t x,int32_t y,int32_t dx,int32_t dy,float scale,float rotation,uint64_t timestamp){
 if(!c)return 0;CsInputEvent e={};e.type=CS_INPUT_GESTURE;e.device=CS_DEVICE_TOUCH;e.source=CS_SOURCE_FINGER;e.gesture=gesture;e.contact_count=contacts;e.x=x;e.y=y;e.dx=dx;e.dy=dy;e.scale=scale;e.rotation=rotation;e.timestamp=timestamp;return cs_input_dispatch(c,&e);
}

extern "C" int cs_input_advance_time(CsInputContext*c,uint64_t timestamp){
 if(!c)return 0;CsInputState*s=&c->state;
 if(s->enter_down_timestamp&&!s->enter_long_press_fired&&timestamp>=s->enter_down_timestamp&&timestamp-s->enter_down_timestamp>=CS_INPUT_LONG_PRESS_MS){
  s->enter_long_press_fired=1;s->last_gesture=CS_GESTURE_LONG_PRESS;s->last_contact_count=1;s->last_source=CS_SOURCE_FINGER;
  set_button(s,CS_BUTTON_TRIANGLE,1);s->finger_buttons|=1u<<CS_BUTTON_TRIANGLE;
 }
 return 1;
}
