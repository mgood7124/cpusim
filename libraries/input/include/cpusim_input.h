#ifndef CPUSIM_INPUT_H
#define CPUSIM_INPUT_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CS_INPUT_QUEUE_CAPACITY 128
#define CS_INPUT_MAX_FINGERS 10
#define CS_INPUT_MAX_HISTORY 8

typedef enum CsInputType {
 CS_INPUT_POINTER_MOVE=1,CS_INPUT_POINTER_DOWN,CS_INPUT_POINTER_UP,CS_INPUT_POINTER_CANCEL,
 CS_INPUT_WHEEL,CS_INPUT_KEY_DOWN,CS_INPUT_KEY_UP,CS_INPUT_BUTTON_DOWN,CS_INPUT_BUTTON_UP,
 CS_INPUT_AXIS,CS_INPUT_TEXT,CS_INPUT_FOCUS,CS_INPUT_ROTATE,CS_INPUT_GESTURE
} CsInputType;
/* Physical device is diagnostic information; logical source is the stable
   two-channel UI contract used by widgets and navigation. */
typedef enum CsInputDevice { CS_DEVICE_MOUSE=1,CS_DEVICE_TOUCH,CS_DEVICE_KEYBOARD,CS_DEVICE_GAMEPAD,CS_DEVICE_SYSTEM } CsInputDevice;
typedef enum CsInputSource { CS_SOURCE_NONE=0,CS_SOURCE_KEYBOARD=1,CS_SOURCE_FINGER=2 } CsInputSource;
typedef enum CsInputButton {
 CS_BUTTON_PRIMARY=1,CS_BUTTON_SECONDARY,CS_BUTTON_MIDDLE,CS_BUTTON_ACCEPT,CS_BUTTON_BACK,
 CS_BUTTON_MENU,CS_BUTTON_DPAD_UP,CS_BUTTON_DPAD_DOWN,CS_BUTTON_DPAD_LEFT,CS_BUTTON_DPAD_RIGHT,
 CS_BUTTON_SHOULDER_L,CS_BUTTON_SHOULDER_R,CS_BUTTON_START,CS_BUTTON_SELECT,CS_BUTTON_TRIANGLE
} CsInputButton;
typedef enum CsInputKey {
 CS_KEY_LEFT=37,CS_KEY_RIGHT=39,CS_KEY_UP=38,CS_KEY_DOWN=40,CS_KEY_ENTER=13,CS_KEY_ESCAPE=27,CS_KEY_SPACE=32,CS_KEY_BACKSPACE=8,CS_KEY_SLASH=191
} CsInputKey;
typedef enum CsInputGesture {
 CS_GESTURE_NONE=0,CS_GESTURE_TAP,CS_GESTURE_TWO_FINGER_TAP,CS_GESTURE_LONG_PRESS,
 CS_GESTURE_PAN,CS_GESTURE_PINCH,CS_GESTURE_ROTATE,CS_GESTURE_SWIPE
} CsInputGesture;
typedef struct CsInputSample { int32_t x,y; uint64_t timestamp; } CsInputSample;
typedef struct CsInputEvent {
 uint32_t type,device,code,modifiers;
 int32_t x,y,dx,dy,value;
 uint64_t timestamp;
 uint32_t pointer_id;
 char text[8];
 uint32_t source,gesture,contact_count;
 float scale,rotation;
 uint32_t history_count;
 CsInputSample history[CS_INPUT_MAX_HISTORY];
} CsInputEvent;
typedef struct CsInputState {
 int32_t pointer_x,pointer_y,wheel_x,wheel_y;
 uint32_t buttons,keys[8];
 uint8_t pointer_down,focused,orientation,quit;
 uint64_t event_count,dropped_events;
 uint32_t active_fingers,last_source,last_gesture,last_contact_count;
 int32_t gesture_dx,gesture_dy;
 float gesture_scale,gesture_rotation;
 uint32_t finger_buttons;
 uint64_t enter_down_timestamp;
 uint8_t enter_long_press_fired;
} CsInputState;
typedef struct CsInputContext CsInputContext;
CsInputContext* cs_input_create(void);
void cs_input_destroy(CsInputContext*);
void cs_input_reset(CsInputContext*);
int cs_input_push(CsInputContext*,const CsInputEvent*);
int cs_input_push_batch(CsInputContext*,const CsInputEvent*,uint32_t count);
int cs_input_poll(CsInputContext*,CsInputEvent*);
int cs_input_dispatch(CsInputContext*,const CsInputEvent*);
int cs_input_state(const CsInputContext*,CsInputState*);
int cs_input_button_down(const CsInputContext*,uint32_t);
/* Normalize controller navigation into the same two logical inputs:
   D-pad -> keyboard arrows; Cross/Accept -> finger primary; Circle/Back ->
   finger back. Other physical buttons retain their ordinary button events. */
int cs_input_gamepad_button(CsInputContext*,uint32_t button,int down,uint64_t timestamp);
/* Convenience constructors for platform adapters. */
int cs_input_finger_gesture(CsInputContext*,uint32_t gesture,uint32_t contacts,
 int32_t x,int32_t y,int32_t dx,int32_t dy,float scale,float rotation,uint64_t timestamp);
/* Call from the platform event loop to recognize a held Enter as a long press.
   The default threshold is CS_INPUT_LONG_PRESS_MS. */
#define CS_INPUT_LONG_PRESS_MS 500
int cs_input_advance_time(CsInputContext*,uint64_t timestamp);
#ifdef __cplusplus
}
#endif
#endif
