#ifndef CPUSIM_UI_THEME_H
#define CPUSIM_UI_THEME_H
/* Shared CPUSim visual specification. Coordinates are logical editor units. */
#define CS_UI_CANVAS_R 17
#define CS_UI_CANVAS_G 24
#define CS_UI_CANVAS_B 32
#define CS_UI_GRID_R 29
#define CS_UI_GRID_G 39
#define CS_UI_GRID_B 50
#define CS_UI_PANEL_R 32
#define CS_UI_PANEL_G 40
#define CS_UI_PANEL_B 51
#define CS_UI_TEXT_R 225
#define CS_UI_TEXT_G 233
#define CS_UI_TEXT_B 242
#define CS_UI_MUTED_R 125
#define CS_UI_MUTED_G 145
#define CS_UI_MUTED_B 165
#define CS_UI_SIGNAL_HIGH_R 65
#define CS_UI_SIGNAL_HIGH_G 220
#define CS_UI_SIGNAL_HIGH_B 145
#define CS_UI_SIGNAL_LOW_R 83
#define CS_UI_SIGNAL_LOW_G 105
#define CS_UI_SIGNAL_LOW_B 125
#define CS_UI_TRACE_UP_R 65
#define CS_UI_TRACE_UP_G 170
#define CS_UI_TRACE_UP_B 255
#define CS_UI_TRACE_DOWN_R 255
#define CS_UI_TRACE_DOWN_G 145
#define CS_UI_TRACE_DOWN_B 55
#define CS_UI_TRACE_ORIGIN_R 235
#define CS_UI_TRACE_ORIGIN_G 70
#define CS_UI_TRACE_ORIGIN_B 220
#define CS_UI_SELECT_R 255
#define CS_UI_SELECT_G 215
#define CS_UI_SELECT_B 75
#define CS_UI_INPUT_PIN_R 55
#define CS_UI_INPUT_PIN_G 165
#define CS_UI_INPUT_PIN_B 235
#define CS_UI_OUTPUT_PIN_R 245
#define CS_UI_OUTPUT_PIN_G 165
#define CS_UI_OUTPUT_PIN_B 55
/* Gate bodies occupy whole 24-unit grid cells: 72x24 screen units. */
#define CS_UI_GATE_HALF_WIDTH 36
#define CS_UI_GATE_HALF_HEIGHT 12
#define CS_UI_GATE_CORNER_RADIUS 9
#define CS_UI_PIN_RADIUS 6
#define CS_UI_GRID_SPACING 24
#define CS_UI_RGB565(r,g,b) ((unsigned short)((((r)>>3)<<11)|(((g)>>2)<<5)|((b)>>3)))
#define CS_UI_COLOR565(r,g,b) CS_UI_RGB565(CS_UI_##r##_R,CS_UI_##r##_G,CS_UI_##r##_B)
#endif
