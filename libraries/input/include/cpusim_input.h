#ifndef CPUSIM_INPUT_H
#define CPUSIM_INPUT_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CS_INPUT_QUEUE_CAPACITY 128
typedef enum CsInputType { CS_INPUT_POINTER_MOVE=1,CS_INPUT_POINTER_DOWN,CS_INPUT_POINTER_UP,CS_INPUT_POINTER_CANCEL,CS_INPUT_WHEEL,CS_INPUT_KEY_DOWN,CS_INPUT_KEY_UP,CS_INPUT_BUTTON_DOWN,CS_INPUT_BUTTON_UP,CS_INPUT_AXIS,CS_INPUT_TEXT,CS_INPUT_FOCUS,CS_INPUT_ROTATE } CsInputType;
typedef enum CsInputDevice { CS_DEVICE_MOUSE=1,CS_DEVICE_TOUCH,CS_DEVICE_KEYBOARD,CS_DEVICE_GAMEPAD,CS_DEVICE_SYSTEM } CsInputDevice;
typedef enum CsInputButton { CS_BUTTON_PRIMARY=1,CS_BUTTON_SECONDARY,CS_BUTTON_MIDDLE,CS_BUTTON_ACCEPT,CS_BUTTON_BACK,CS_BUTTON_MENU,CS_BUTTON_DPAD_UP,CS_BUTTON_DPAD_DOWN,CS_BUTTON_DPAD_LEFT,CS_BUTTON_DPAD_RIGHT,CS_BUTTON_SHOULDER_L,CS_BUTTON_SHOULDER_R,CS_BUTTON_START,CS_BUTTON_SELECT } CsInputButton;
typedef struct CsInputEvent { uint32_t type,device,code,modifiers; int32_t x,y,dx,dy,value; uint64_t timestamp; uint32_t pointer_id; char text[8]; } CsInputEvent;
typedef struct CsInputState { int32_t pointer_x,pointer_y,wheel_x,wheel_y; uint32_t buttons,keys[8]; uint8_t pointer_down,focused,orientation,quit; uint64_t event_count,dropped_events; } CsInputState;
typedef struct CsInputContext CsInputContext;
CsInputContext* cs_input_create(void); void cs_input_destroy(CsInputContext*); void cs_input_reset(CsInputContext*);
int cs_input_push(CsInputContext*,const CsInputEvent*); int cs_input_poll(CsInputContext*,CsInputEvent*); int cs_input_dispatch(CsInputContext*,const CsInputEvent*);
int cs_input_state(const CsInputContext*,CsInputState*); int cs_input_button_down(const CsInputContext*,uint32_t);
#ifdef __cplusplus
}
#endif
#endif
