#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <string.h>
#include "../../core/sim.h"
PSP_MODULE_INFO("CPUSim",0,1,0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
#define W 480
#define H 272
static unsigned short __attribute__((aligned(64))) fb[W*H];
static CsSim sim; static int selected=0,running=0;
static void pixel(int x,int y,unsigned short c){if(x>=0&&x<W&&y>=0&&y<H)fb[y*W+x]=c;}
static void line(int x0,int y0,int x1,int y1,unsigned short c){int dx=x1-x0,dy=y1-y0,n=dx<0?-dx:dx;if((dy<0?-dy:dy)>n)n=dy<0?-dy:dy;if(!n){pixel(x0,y0,c);return;}for(int i=0;i<=n;i++)pixel(x0+dx*i/n,y0+dy*i/n,c);}
static void block(int x,int y,int w,int h,unsigned short c){for(int j=0;j<h;j++)for(int i=0;i<w;i++)pixel(x+i,y+j,c);}
static void render(void){memset(fb,0,sizeof(fb));for(int i=0;i<sim.wire_count;i++){CsWire*w=&sim.wires[i];CsGate*a=&sim.gates[w->from],*b=&sim.gates[w->to];line(a->x+34,a->y+12,b->x,b->y+12,a->value?0x07e0:0x7bef);}for(int i=0;i<sim.gate_count;i++){CsGate*g=&sim.gates[i];unsigned short c=i==selected?0xffe0:(g->value?0x07e0:0x39e7);block(g->x,g->y,34,24,c);}sceDisplaySetFrameBuf(fb,W,PSP_DISPLAY_PIXEL_FORMAT_565,PSP_DISPLAY_SETBUF_NEXTFRAME);sceDisplayWaitVblankStart();}
int main(void){sceCtrlSetSamplingCycle(0);sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);cs_init(&sim);int a=cs_add_gate(&sim,CS_INPUT,35,90,"A"),b=cs_add_gate(&sim,CS_INPUT,35,150,"B"),g=cs_add_gate(&sim,CS_AND,190,120,"AND"),o=cs_add_gate(&sim,CS_OUTPUT,365,120,"OUT");cs_connect(&sim,a,g,0);cs_connect(&sim,b,g,1);cs_connect(&sim,g,o,0);while(1){SceCtrlData p;sceCtrlReadBufferPositive(&p,1);if(p.Buttons&PSP_CTRL_START)running=!running;if(p.Buttons&PSP_CTRL_CROSS)cs_step(&sim);if(p.Buttons&PSP_CTRL_CIRCLE)cs_reverse(&sim);if(p.Buttons&PSP_CTRL_SQUARE)cs_reset(&sim);if((p.Buttons&PSP_CTRL_LEFT)&&selected>0)selected--;if((p.Buttons&PSP_CTRL_RIGHT)&&selected<sim.gate_count-1)selected++;if((p.Buttons&PSP_CTRL_UP)&&sim.gates[selected].type==CS_INPUT)cs_set_input(&sim,selected,1);if((p.Buttons&PSP_CTRL_DOWN)&&sim.gates[selected].type==CS_INPUT)cs_set_input(&sim,selected,0);if(running)cs_step(&sim);render();}return 0;}
