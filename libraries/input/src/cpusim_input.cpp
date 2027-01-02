#include "cpusim_input.h"
#include <new>
#include <cstring>
struct CsInputContext { CsInputEvent queue[CS_INPUT_QUEUE_CAPACITY]; uint32_t head,tail,count; CsInputState state; };
extern "C" CsInputContext* cs_input_create(void){CsInputContext*c=new(std::nothrow) CsInputContext();if(c)cs_input_reset(c);return c;}
extern "C" void cs_input_destroy(CsInputContext*c){delete c;}
extern "C" void cs_input_reset(CsInputContext*c){if(c){std::memset(c,0,sizeof(*c));c->state.focused=1;}}
extern "C" int cs_input_push(CsInputContext*c,const CsInputEvent*e){if(!c||!e)return 0;if(c->count==CS_INPUT_QUEUE_CAPACITY){c->state.dropped_events++;return 0;}c->queue[c->tail]=*e;c->tail=(c->tail+1)%CS_INPUT_QUEUE_CAPACITY;c->count++;return 1;}
extern "C" int cs_input_poll(CsInputContext*c,CsInputEvent*out){if(!c||!out||!c->count)return 0;*out=c->queue[c->head];c->head=(c->head+1)%CS_INPUT_QUEUE_CAPACITY;c->count--;return 1;}
extern "C" int cs_input_dispatch(CsInputContext*c,const CsInputEvent*e){if(!c||!e)return 0;CsInputState*s=&c->state;s->event_count++;switch(e->type){
case CS_INPUT_POINTER_MOVE:s->pointer_x=e->x;s->pointer_y=e->y;break;
case CS_INPUT_POINTER_DOWN:s->pointer_x=e->x;s->pointer_y=e->y;s->pointer_down=1;if(e->code<32)s->buttons|=1u<<e->code;break;
case CS_INPUT_POINTER_UP:case CS_INPUT_POINTER_CANCEL:s->pointer_x=e->x;s->pointer_y=e->y;s->pointer_down=0;if(e->code<32)s->buttons&=~(1u<<e->code);break;
case CS_INPUT_WHEEL:s->wheel_x+=e->dx;s->wheel_y+=e->dy;break;
case CS_INPUT_BUTTON_DOWN:if(e->code<32)s->buttons|=1u<<e->code;break;
case CS_INPUT_BUTTON_UP:if(e->code<32)s->buttons&=~(1u<<e->code);break;
case CS_INPUT_KEY_DOWN:case CS_INPUT_KEY_UP:if(e->code<256){uint32_t bit=1u<<(e->code&31);if(e->type==CS_INPUT_KEY_DOWN)s->keys[e->code>>5]|=bit;else s->keys[e->code>>5]&=~bit;}break;
case CS_INPUT_FOCUS:s->focused=e->value?1:0;if(!s->focused){s->pointer_down=0;s->buttons=0;std::memset(s->keys,0,sizeof(s->keys));}break;
case CS_INPUT_ROTATE:s->orientation=(uint8_t)(e->value&3);break;default:break;}return 1;}
extern "C" int cs_input_state(const CsInputContext*c,CsInputState*out){if(!c||!out)return 0;*out=c->state;return 1;}
extern "C" int cs_input_button_down(const CsInputContext*c,uint32_t b){return c&&b<32?((c->state.buttons>>b)&1u):0;}
