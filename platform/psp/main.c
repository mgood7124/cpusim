#include <pspkernel.h>
#include <stdio.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <pspgu.h>
#include <pspctrl.h>
#include <pspdebug.h>
#include "psp_text_atlas.h"
#include <pspiofilemgr.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "../../core/sim.h"
#include "../../libraries/input/include/cpusim_input.h"
#include "../../core/ui_theme.h"
#include "../../core/help.h"
PSP_MODULE_INFO("CPUSim",0,1,0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
#define W 480
#define H 272
static unsigned short *fb=0;
#define FB_BYTES (W*H*sizeof(*fb))
/* PSP GU hardware renderer. The UI emits simple 2D primitives into a
   bounded direct-mode list; the debug font remains a CPU overlay. */
typedef struct GuVertex { unsigned int color; short x,y,z; } GuVertex;
static unsigned int __attribute__((aligned(16))) gu_list[32768];
static GuVertex __attribute__((aligned(64))) gu_points[2048];
static int gu_point_count=0,gu_frame_active=0,gu_geometry_flushed=0;
static unsigned int gu_color(unsigned short c,unsigned char alpha){
 unsigned int r=((c>>11)&31)*255/31,g=((c>>5)&63)*255/63,b=(c&31)*255/31;
 /* PSP GU 8888 vertex colors are packed ABGR. */
 return ((unsigned int)alpha<<24)|(b<<16)|(g<<8)|r;
}
static void gu_flush_points(void){
 if(!gu_point_count||!gu_frame_active)return;
 sceKernelDcacheWritebackRange(gu_points,(gu_point_count*sizeof(GuVertex)+63)&~63);
 sceGuDrawArray(GU_POINTS,GU_COLOR_8888|GU_VERTEX_16BIT|GU_TRANSFORM_2D,
                gu_point_count,0,gu_points);
 gu_point_count=0;
}
static void gu_begin_frame(void){
 sceKernelDcacheWritebackInvalidateRange(fb,FB_BYTES);
 sceGuStart(GU_DIRECT,gu_list);
 gu_frame_active=1;gu_geometry_flushed=0;gu_point_count=0;
 sceGuDisable(GU_BLEND);
 sceGuClearColor(0xff201811);
 sceGuClear(GU_COLOR_BUFFER_BIT);
}
static void gu_finish_geometry(void){
 if(!gu_frame_active||gu_geometry_flushed)return;
 gu_flush_points();
 sceGuFinish();sceGuSync(0,0);
 sceKernelDcacheInvalidateRange(fb,FB_BYTES);
 gu_frame_active=0;gu_geometry_flushed=1;
}
static void gu_draw_pair(int primitive,int x0,int y0,int x1,int y1,
                         unsigned short color,unsigned char alpha){
 GuVertex *v;
 if(!gu_frame_active||gu_geometry_flushed)return;
 gu_flush_points();
 v=(GuVertex*)sceGuGetMemory(2*sizeof(GuVertex));
 if(!v)return;
 v[0].color=gu_color(color,alpha);v[0].x=(short)x0;v[0].y=(short)y0;v[0].z=0;
 v[1].color=gu_color(color,alpha);v[1].x=(short)x1;v[1].y=(short)y1;v[1].z=0;
 if(alpha<255){sceGuEnable(GU_BLEND);sceGuBlendFunc(GU_ADD,GU_SRC_ALPHA,GU_ONE_MINUS_SRC_ALPHA,0,0);}
 else sceGuDisable(GU_BLEND);
 sceGuDrawArray(primitive,GU_COLOR_8888|GU_VERTEX_16BIT|GU_TRANSFORM_2D,2,0,v);
 if(alpha<255)sceGuDisable(GU_BLEND);
}
/* Persistent startup breadcrumbs for PSP black-screen diagnosis. */
static const char *psp_boot_log_path="ms0:/PSP/GAME/cpusim/cpusim-boot.log";
static int psp_boot_log_error=0;
static void psp_boot_stage(const char *stage){
 /* The packaged directory may exist, but create each level so diagnostics
    also work when the user has copied only EBOOT.PBP into a fresh folder. */
 sceIoMkdir("ms0:/PSP",0777);
 sceIoMkdir("ms0:/PSP/GAME",0777);
 sceIoMkdir("ms0:/PSP/GAME/cpusim",0777);
 SceUID fd=sceIoOpen(psp_boot_log_path,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_APPEND,0777);
 if(fd>=0){sceIoWrite(fd,stage,(int)strlen(stage));sceIoWrite(fd,"\r\n",2);sceIoClose(fd);psp_boot_log_error=0;}
 else psp_boot_log_error=(int)fd;
 if(fb){
  memset(fb,0,FB_BYTES);
  pspDebugScreenSetTextColor(0xffffffff);
  pspDebugScreenSetXY(1,1);pspDebugScreenPrintf("CPUSim PSP STARTUP");
  pspDebugScreenSetXY(1,4);pspDebugScreenPrintf("Stage: %s",stage);
  pspDebugScreenSetXY(1,8);pspDebugScreenPrintf("Boot log: PSP/GAME/cpusim/cpusim-boot.log");
  pspDebugScreenSetXY(1,10);if(psp_boot_log_error<0)pspDebugScreenPrintf("Log open error: %d",psp_boot_log_error);else pspDebugScreenPrintf("Log: writable");
  gu_finish_geometry();
  sceKernelDcacheWritebackRange(fb,FB_BYTES);
  sceDisplaySetFrameBuf(fb,W,PSP_DISPLAY_PIXEL_FORMAT_565,PSP_DISPLAY_SETBUF_NEXTFRAME);
  sceDisplayWaitVblankStart();
 }
}
static CsSim sim; static CsRenderSnapshot render_snapshot; static unsigned int psp_memory_baseline_free=0,psp_memory_peak_estimate=0; static int selected=-1,running=0,keyboard=0,key_selected=0,add_type=CS_AND,wire_pin=0;
static int cursor_x=200,cursor_y=140,placement_valid=1;
static int selected_set[CS_MAX_GATES],area_anchor=0,area_x=0,area_y=0,trace_root=-1,selected_wire=-1,selected_wire_from=-1,selected_wire_to=-1,selected_wire_pin=-1;
static int ui_gate_ids[CS_MAX_GATES],ui_gate_outputs[CS_MAX_GATES],ui_gate_map[CS_MAX_GATES];
static CsGate clip_gates[CS_MAX_GATES];static unsigned char clip_break[CS_MAX_GATES],clip_watch[CS_MAX_GATES],clip_watch_value[CS_MAX_GATES];static int clip_from[CS_MAX_WIRES],clip_to[CS_MAX_WIRES],clip_pin[CS_MAX_WIRES],clip_count=0,clip_wires=0;
static float view_x=0,view_y=0,view_zoom=1.0f;
static unsigned long long fps_window_start=0;static unsigned int fps_frame_count=0,fps_display_value=0;
static int vx(int x){return (int)(x*view_zoom+view_x);}
static int vy(int y){return (int)(y*view_zoom+view_y);}
static int snap20(int v){return v>=0?((v+10)/20)*20:-(((-v+10)/20)*20);}
static unsigned int previous_buttons=0;
static CsInputContext *psp_input=0;
static unsigned long long psp_input_timestamp(void){return (unsigned long long)sceKernelGetSystemTimeWide()/1000ull;}
static void psp_input_button(unsigned int buttons,unsigned int mask,unsigned int logical){
 if(!psp_input||!((buttons^previous_buttons)&mask))return;
 cs_input_gamepad_button(psp_input,logical,(buttons&mask)!=0,psp_input_timestamp());
}
static void psp_input_pointer(void){
 if(!psp_input)return;
 CsInputEvent e={};e.type=CS_INPUT_POINTER_MOVE;e.device=CS_DEVICE_GAMEPAD;
 e.source=CS_SOURCE_KEYBOARD;e.x=vx(cursor_x);e.y=vy(cursor_y);e.timestamp=psp_input_timestamp();
 cs_input_dispatch(psp_input,&e);
}
static int menu=0, menu_page=0, menu_cursor=0, help_detail=-1, help_scroll_line=0, help_filter=-1, help_search_keyboard=0;
static char help_query[CS_NAME];
static int help_topic_at_visible(int ordinal);
static int help_visible_count(void);
static const char *menu_roots[]={"Simulation","Edit circuit","Debugger","Project files","Help and feature information","Engine Configuration"};
static int optimizer_detail=0,optimizer_scroll=0;static char optimizer_text[4096];
/* Cooperative PSP benchmark state: work is sliced across display frames so input and rendering keep running. */
static CsSim *psp_bench=0;static int psp_bench_level=0,psp_bench_phase=0,psp_bench_done=0;static unsigned long long psp_bench_begin=0,psp_bench_elapsed[2]={0,0};static double psp_bench_rate[2]={0,0},psp_bench_gates[2]={0,0};static int pending_chip_edit=-1,pending_bind_instance=-1,pending_bind_source=-1,chip_bind_keyboard=0;
static const char *menu_items[6][20]={
 {"Run / pause","Step once","Reverse one step","Reset simulation",0},
 {"Select gate at cursor","Add gate","Cycle gate type","Connect selected to next","Toggle selected input","Rename selected gate","Copy selection","Cut selection","Paste","Area select: set/finish","Group selected gates","Ungroup selected group","Create reusable chip","Duplicate chip instance","Replace chip definition","Remap chip input from selection","Trace selected gate","Trace wire at cursor","Cycle selected input mode"},
 {"Toggle breakpoint","Toggle watchpoint","Optimization analysis","Toggle profiling","View profiling counters","Reset profile counters","Run performance benchmark",0},
 {"Save project","Load project",0,0,0},
 {0},
 {"Optimization level: Minimal / Advanced",0}
};

static const char *menu_summary(void){
 if(menu_page==2&&menu_cursor==18)return "Switch the selected INPUT between Toggle and Pulse. Toggle is the default; Pulse stays high for one simulation tick.";
 if(menu_page==2&&menu_cursor==4)return "Activate the selected INPUT. Toggle changes its stored state; Pulse sends one high tick and automatically returns low.";
 if(menu_page==2&&menu_cursor==16)return "Highlight upstream sources and downstream consumers; choose again to clear.";if(menu_page==2&&menu_cursor==17)return "Find the nearest wire to the cursor and trace its path.";
 if(menu_page==6&&menu_cursor==0)return "Switch between Minimal and Advanced execution plans. The active circuit remains unchanged; the cached plan is rebuilt as needed.";
 if(menu_page==1){static const char *d[]={"Start or pause continuous simulation ticks.","Advance exactly one simulation tick.","Restore the previous recorded state.","Reset signal values and reverse history."};return menu_cursor<4?d[menu_cursor]:"";}
 if(menu_page==2){static const char *d[]={"Select the gate under the cursor.","Place the chosen gate at the cursor if space is clear.","Cycle through available gate types.","Connect the selected source to the next gate's input.","Activate a selected INPUT: Toggle changes state; Pulse emits one high tick.","Rename the selected gate using the PSP keyboard.","Copy selected gates and their internal wires.","Copy then remove the selected gates.","Paste a clipboard copy at the cursor.","Set or finish a rectangular area selection.","Create a visual group; this is not a reusable chip definition.","Remove the visual group while retaining its gates.","Create a reusable combinational chip from selected INPUT/logic/OUTPUT gates; source gates remain editable.","Duplicate the selected chip output proxy using the same shared template.","Replace only the selected instance's template with the selected region, preserving other instances.","Reconnect one selected chip input to the last-selected source gate."};return menu_cursor<16?d[menu_cursor]:"";}
 if(menu_page==3){if(menu_cursor==0)return "Toggle a pause-on-evaluation marker for the selected gate.";if(menu_cursor==1)return "Toggle a pause-on-value-change marker for the selected gate.";if(menu_cursor==2)return "Read-only report of Advanced optimizer rewrites and remaining limitations.";if(menu_cursor==3)return "Toggle optional engine counters; enabled profiling adds small measurement overhead.";if(menu_cursor==4)return "View measured ticks, gates, operations and optimizer reductions.";if(menu_cursor==5)return "Reset profiling counters.";return "Run 10,000 warmed-up ticks at each optimization level on isolated copies; the open circuit is not modified.";}
 if(menu_page==4){return menu_cursor==0?"Save the current circuit to the PSP memory-stick project path.":"Load the saved circuit, replacing the current design.";}
 if(menu_page==6)return "Configure the simulation engine. Optimization changes rebuild the cached execution plan; profiling remains in Debugger.";

 if(menu_page==0)return "Choose a category. Help opens explanations and device availability.";
 if(menu_page==1){switch(menu_cursor){case 0:return cs_help_entries[0].summary;case 1:return cs_help_entries[1].summary;case 2:return cs_help_entries[2].summary;default:return "Reset clears simulation progress and restores initial gate values.";}}
 if(menu_page==2){if(menu_cursor==10)return cs_help_entries[6].summary;if(menu_cursor==1)return cs_help_entries[8].summary;return "Edit the selected gates and connections. The authoring circuit remains the source of truth.";}
 if(menu_page==3){return menu_cursor==0?cs_help_entries[3].summary:cs_help_entries[4].summary;}
 if(menu_page==4)return cs_help_entries[7].summary;
 if(menu_page==5){int topic=help_topic_at_visible(menu_cursor);return topic>=0?cs_help_entries[topic].summary:"No matching topics. Edit search or clear filters.";}
 return "";
}
static int help_contains(const char *text,const char *query){
 if(!query[0])return 1;
 for(;*text;text++){
  const char *a=text,*b=query;
  while(*a&&*b){
   char ca=*a>='A'&&*a<='Z'?(char)(*a-'A'+'a'):*a;
   char cb=*b>='A'&&*b<='Z'?(char)(*b-'A'+'a'):*b;
   if(ca!=cb)break;
   ++a;++b;
  }
  if(!*b)return 1;
 }
 return 0;
}
static int help_entry_matches(int i){
 const CsHelpEntry *e=&cs_help_entries[i];
 if(help_filter>=0&&(unsigned char)e->title[0]!=help_filter)return 0;
 if(!help_query[0])return 1;
 return help_contains(e->title,help_query)||help_contains(e->summary,help_query)||
        help_contains(e->details,help_query)||help_contains(e->android_status,help_query)||
        help_contains(e->psp_status,help_query);
}
static int help_topic_at_visible(int ordinal){
 int seen=0;
 for(int i=0;i<CS_HELP_COUNT;i++)if(help_entry_matches(i)){
  if(seen++==ordinal)return i;
 }
 return -1;
}
static int help_visible_count(void){
 int count=0;
 for(int i=0;i<CS_HELP_COUNT;i++)if(help_entry_matches(i))count++;
 return count;
}
static const char *project_path="ms0:/PSP/GAME/cpusim/circuit.cps";
static char edit_name[CS_NAME];
static const char *keys[4]={"ABCDEFGHIJ","KLMNOPQRST","UVWXYZ0123","456789-_ ."};
static unsigned short blend565(unsigned short dst,unsigned short src,int alpha){
 int dr=(dst>>11)&31,dg=(dst>>5)&63,db=dst&31;
 int sr=(src>>11)&31,sg=(src>>5)&63,sb=src&31;
 return (unsigned short)((((dr*(255-alpha)+sr*alpha)/255)<<11)|(((dg*(255-alpha)+sg*alpha)/255)<<5)|((db*(255-alpha)+sb*alpha)/255));
}
static void ghost_block(int x,int y,int w,int h,unsigned short c,int alpha){
 if(w<=0||h<=0)return;
 gu_draw_pair(GU_SPRITES,x,y,x+w,y+h,c,(unsigned char)(alpha<0?0:alpha>255?255:alpha));
}
static int gate_input_count(int type){return type==CS_AND||type==CS_OR||type==CS_XOR||type==CS_NAND||type==CS_NOR||type==CS_CUSTOM?2:(type==CS_NOT||type==CS_OUTPUT?1:0);}
static int can_place(int x,int y){
 if(sim.gate_count>=CS_MAX_GATES)return 0;
 for(int i=0;i<sim.gate_count;i++){
  CsGate *g=&sim.gates[i];
  if(x<g->x+CS_UI_GATE_HALF_WIDTH*2&&x>g->x-CS_UI_GATE_HALF_WIDTH*2&&y<g->y+CS_UI_GATE_HALF_HEIGHT*2&&y>g->y-CS_UI_GATE_HALF_HEIGHT*2)return 0;
 }
 return 1;
}
static void pixel(int x,int y,unsigned short c){
 if(!gu_frame_active||gu_geometry_flushed||x<0||x>=W||y<0||y>=H)return;
 if(gu_point_count>=2048)gu_flush_points();
 gu_points[gu_point_count].color=gu_color(c,255);
 gu_points[gu_point_count].x=(short)x;gu_points[gu_point_count].y=(short)y;gu_points[gu_point_count].z=0;
 gu_point_count++;
}
static void line(int x0,int y0,int x1,int y1,unsigned short c){
 gu_draw_pair(GU_LINES,x0,y0,x1,y1,c,255);
}
static void block(int x,int y,int w,int h,unsigned short c){
 if(w<=0||h<=0)return;
 gu_draw_pair(GU_SPRITES,x,y,x+w,y+h,c,255);
}
static int pressed(unsigned int buttons,unsigned int mask){return (buttons&mask)&&!(previous_buttons&mask);}
static void draw_text(int x,int y,const char *s){pspDebugScreenSetXY(x,y);pspDebugScreenPrintf("%s",s);}
/* Return one PSP-width documentation row, wrapping at word boundaries. */
static int help_next_wrapped_line(const char **cursor,char *out,int capacity){
 const char *p=*cursor;int n=0,last_space=-1;
 if(!p||!*p)return 0;
 while(*p&&*p!='\n'&&n<capacity-1){out[n]=*p;if(*p==' ')last_space=n;n++;p++;}
 if(*p&&*p!='\n'&&n==capacity-1&&last_space>0){p-=n-last_space-1;n=last_space;}
 if(*p=='\n')p++;
 out[n]=0;*cursor=p;return 1;
}
static int help_wrapped_line_count(const char *details){
 const char *p=details;char row[61];int count=0;
 while(help_next_wrapped_line(&p,row,sizeof(row)))count++;
 return count;
}
static unsigned int psp_memory_used_estimate(void){unsigned int free_now=(unsigned int)sceKernelTotalFreeMemSize();unsigned int heap_used=psp_memory_baseline_free>free_now?psp_memory_baseline_free-free_now:0;unsigned int estimate=heap_used+(unsigned int)sizeof(sim)+(unsigned int)sizeof(render_snapshot)+(unsigned int)sizeof(gu_list)+(unsigned int)sizeof(gu_points);if(estimate>psp_memory_peak_estimate)psp_memory_peak_estimate=estimate;return estimate;}
static void render(void){
 gu_begin_frame();
 if(keyboard){
  block(0,0,W,H,0x1082);block(8,8,464,256,0x2104);
  gu_finish_geometry();
  pspDebugScreenSetTextColor(0xffffffff);
  draw_text(1,1,help_search_keyboard?"CPUSim - HELP SEARCH":chip_bind_keyboard?"CPUSim - CHIP INPUT PIN":"CPUSim - CUSTOM NAME KEYBOARD");
  pspDebugScreenSetXY(1,3);pspDebugScreenPrintf("%s: %s_",help_search_keyboard?"Search":chip_bind_keyboard?"Input pin":"Name",help_search_keyboard?help_query:edit_name);
  draw_text(1,5,"D-pad moves  CROSS inserts  CIRCLE deletes  START accepts  TRIANGLE cancels");
  for(int r=0;r<4;r++)for(int c=0;c<10;c++){
   int idx=r*10+c,x=12+c*45,y=64+r*34;
   block(x,y,40,27,idx==key_selected?0xffe0:0x7bef);
   pspDebugScreenSetTextColor(idx==key_selected?0x000000ff:0xffffffff);
   pspDebugScreenSetXY((x/8)+2,(y/8)+1);pspDebugScreenPrintf("%c",keys[r][c]);
  }
  block(12,205,88,30,key_selected==40?0xffe0:0x7bef);
  block(108,205,88,30,key_selected==41?0xffe0:0x7bef);
  block(204,205,88,30,key_selected==42?0xffe0:0x7bef);
  block(300,205,88,30,key_selected==43?0xffe0:0x7bef);
  pspDebugScreenSetTextColor(0xffffffff);
  draw_text(2,26,"SPACE");draw_text(14,26,"BKSP");draw_text(26,26,"OK");draw_text(38,26,"CANCEL");
  }else if(optimizer_detail){
  block(0,0,W,H,0x1082);block(8,8,464,256,0x2104);gu_finish_geometry();pspDebugScreenSetTextColor(0xffffffff);draw_text(2,1,"CPUSim OPTIMIZER ANALYSIS");
  {const char *q=optimizer_text;char row[61];int line=0,shown=0;while(help_next_wrapped_line(&q,row,sizeof(row))&&shown<21){if(line++<optimizer_scroll)continue;pspDebugScreenSetXY(2,3+shown);pspDebugScreenPrintf("%s",row);shown++;}}
  pspDebugScreenSetXY(2,27);pspDebugScreenPrintf("Row %d | UP/DOWN scroll | CIRCLE/CROSS back",optimizer_scroll+1);
 }else if(help_detail>=0){
  block(0,0,W,H,0x1082);block(8,8,464,256,0x2104);
  gu_finish_geometry();
  pspDebugScreenSetTextColor(0xffffffff);
  pspDebugScreenSetXY(2,1);pspDebugScreenPrintf("CPUSim HELP: %s",cs_help_entries[help_detail].title);
  const char *line=cs_help_entries[help_detail].details;
  int current=0,shown=0;char row[61];
  while(help_next_wrapped_line(&line,row,sizeof(row))&&shown<18){
   if(current++<help_scroll_line)continue;
   pspDebugScreenSetXY(2,3+shown);pspDebugScreenPrintf("%s",row);shown++;
  }
  pspDebugScreenSetXY(2,23);pspDebugScreenPrintf("Text row %d/%d | UP/DOWN scroll",help_scroll_line+1,help_wrapped_line_count(cs_help_entries[help_detail].details));
  pspDebugScreenSetXY(2,25);pspDebugScreenPrintf("Android: %s",cs_help_entries[help_detail].android_status);
  pspDebugScreenSetXY(2,26);pspDebugScreenPrintf("PSP: %s",cs_help_entries[help_detail].psp_status);
  pspDebugScreenSetXY(2,28);pspDebugScreenPrintf("CIRCLE/CROSS: back to help topics");
 }else if(!keyboard&&!menu){
  /* Only the interactive workspace consumes gate/wire snapshots. Menus,
     help and keyboard screens avoid copying the full simulator every frame. */
  if(!cs_render_snapshot_capture_with_trace(&sim,&render_snapshot,trace_root,selected_wire)){
   gu_finish_geometry();
   pspDebugScreenSetTextColor(0xff8080ff);
   draw_text(2,2,"RENDER SNAPSHOT INVALID - simulation paused");
   running=0;
   sceKernelDcacheWritebackRange(fb,FB_BYTES);
   sceDisplaySetFrameBuf(fb,W,PSP_DISPLAY_PIXEL_FORMAT_565,PSP_DISPLAY_SETBUF_NEXTFRAME);
   sceDisplayWaitVblankStart();
   return;
  }
  /* Draw only grid intersections visible in the 480x272 viewport. */
  int world_left=(int)((0.0f-view_x)/view_zoom)-CS_UI_GRID_SPACING;
  int world_right=(int)((W-view_x)/view_zoom)+CS_UI_GRID_SPACING;
  int world_top=(int)((0.0f-view_y)/view_zoom)-CS_UI_GRID_SPACING;
  int world_bottom=(int)((H-view_y)/view_zoom)+CS_UI_GRID_SPACING;
  int grid_x=(world_left/CS_UI_GRID_SPACING)*CS_UI_GRID_SPACING;
  int grid_y=(world_top/CS_UI_GRID_SPACING)*CS_UI_GRID_SPACING;
  if(world_left<0 && world_left%CS_UI_GRID_SPACING)grid_x-=CS_UI_GRID_SPACING;
  if(world_top<0 && world_top%CS_UI_GRID_SPACING)grid_y-=CS_UI_GRID_SPACING;
  for(int wx=grid_x;wx<=world_right;wx+=CS_UI_GRID_SPACING)
   line(vx(wx),0,vx(wx),H,CS_UI_RGB565(CS_UI_GRID_R,CS_UI_GRID_G,CS_UI_GRID_B));
  for(int wy=grid_y;wy<=world_bottom;wy+=CS_UI_GRID_SPACING)
   line(0,vy(wy),W,vy(wy),CS_UI_RGB565(CS_UI_GRID_R,CS_UI_GRID_G,CS_UI_GRID_B));
  if(area_anchor){
   int l=area_x<cursor_x?area_x:cursor_x,r=area_x>cursor_x?area_x:cursor_x;
   int t=area_y<cursor_y?area_y:cursor_y,b=area_y>cursor_y?area_y:cursor_y;
   int sx=vx(l),ex=vx(r),sy=vy(t),ey=vy(b);
   ghost_block(sx,sy,ex-sx+1,ey-sy+1,0x07ff,48);
   for(int wx=((l+CS_UI_GRID_SPACING-1)/CS_UI_GRID_SPACING)*CS_UI_GRID_SPACING;wx<r;wx+=CS_UI_GRID_SPACING)line(vx(wx),sy,vx(wx),ey,0x3dff);
   for(int wy=((t+CS_UI_GRID_SPACING-1)/CS_UI_GRID_SPACING)*CS_UI_GRID_SPACING;wy<b;wy+=CS_UI_GRID_SPACING)line(sx,vy(wy),ex,vy(wy),0x3dff);
   line(sx,sy,ex,sy,0x07ff);line(ex,sy,ex,ey,0x07ff);
   line(ex,ey,sx,ey,0x07ff);line(sx,ey,sx,sy,0x07ff);
  }
  for(int gi=0;gi<render_snapshot.group_count;gi++)if(render_snapshot.groups[gi].active&&render_snapshot.group_bounds_valid[gi]){int l=render_snapshot.group_bounds[gi][0],t=render_snapshot.group_bounds[gi][1],r=render_snapshot.group_bounds[gi][2],b=render_snapshot.group_bounds[gi][3];int x0=vx(l),y0=vy(t),x1=vx(r),y1=vy(b);line(x0,y0,x1,y0,0x9d7f);line(x1,y0,x1,y1,0x9d7f);line(x1,y1,x0,y1,0x9d7f);line(x0,y1,x0,y0,0x9d7f);}
  if(selected_wire>=0&&(selected_wire>=render_snapshot.wire_count||render_snapshot.wires[selected_wire].from!=selected_wire_from||render_snapshot.wires[selected_wire].to!=selected_wire_to||render_snapshot.wires[selected_wire].input!=selected_wire_pin)){selected_wire=-1;selected_wire_from=selected_wire_to=selected_wire_pin=-1;}
  for(int i=0;i<render_snapshot.wire_count;i++){CsWire*w=&render_snapshot.wires[i];if(w->from<0||w->from>=render_snapshot.gate_count||w->to<0||w->to>=render_snapshot.gate_count)continue;CsGate*a=&render_snapshot.gates[w->from],*b=&render_snapshot.gates[w->to];int f=render_snapshot.trace_wires[i];unsigned short c=(f&4)?0xf81f:((f&1)?0x7dff:((f&2)?0xfd20:(a->value?0x07e0:0x7bef)));CsWireRoute route={0};if(cs_wire_route(&render_snapshot,i,&route)&&route.count>=2){
    for(int ri=1;ri<route.count;ri++)line(vx(route.points[ri-1].x),vy(route.points[ri-1].y),vx(route.points[ri].x),vy(route.points[ri].y),c);
   }}
  for(int i=0;i<render_snapshot.gate_count;i++){CsGate*g=&render_snapshot.gates[i];int f=render_snapshot.trace_gates[i];unsigned short palette[]={CS_UI_RGB565(40,115,190),CS_UI_RGB565(45,155,105),CS_UI_RGB565(120,85,180),CS_UI_RGB565(195,115,35),CS_UI_RGB565(170,145,45),CS_UI_RGB565(180,75,75),CS_UI_RGB565(85,100,180),CS_UI_RGB565(35,135,130),CS_UI_RGB565(65,125,145),CS_UI_RGB565(90,100,110)};unsigned short c=selected_set[i]?CS_UI_RGB565(CS_UI_SELECT_R,CS_UI_SELECT_G,CS_UI_SELECT_B):((f&4)?CS_UI_RGB565(CS_UI_TRACE_ORIGIN_R,CS_UI_TRACE_ORIGIN_G,CS_UI_TRACE_ORIGIN_B):((f&1)?CS_UI_RGB565(CS_UI_TRACE_UP_R,CS_UI_TRACE_UP_G,CS_UI_TRACE_UP_B):((f&2)?CS_UI_RGB565(CS_UI_TRACE_DOWN_R,CS_UI_TRACE_DOWN_G,CS_UI_TRACE_DOWN_B):(g->value?CS_UI_RGB565(34,145,91):palette[g->type>=0&&g->type<=9?g->type:0]))));int left=vx(g->x-CS_UI_GATE_HALF_WIDTH),top=vy(g->y-CS_UI_GATE_HALF_HEIGHT),right=vx(g->x+CS_UI_GATE_HALF_WIDTH),bottom=vy(g->y+CS_UI_GATE_HALF_HEIGHT);
   block(left,top,right-left,bottom-top,c);
   unsigned short edge=selected_set[i]?CS_UI_RGB565(CS_UI_SELECT_R,CS_UI_SELECT_G,CS_UI_SELECT_B):CS_UI_RGB565(CS_UI_MUTED_R,CS_UI_MUTED_G,CS_UI_MUTED_B);
   line(left,top,right,top,edge);line(right,top,right,bottom,edge);line(right,bottom,left,bottom,edge);line(left,bottom,left,top,edge);
   /* Pin sockets use the same blue-input/orange-output convention as Windows. */
   for(int pin=0;pin<gate_input_count(g->type);pin++){int py=g->y+16+(gate_input_count(g->type)>1?(pin==0?-8:8):0);block(vx(g->x-CS_UI_GATE_HALF_WIDTH-6),vy(py-3),6,6,CS_UI_RGB565(CS_UI_INPUT_PIN_R,CS_UI_INPUT_PIN_G,CS_UI_INPUT_PIN_B));}
   if(g->type!=CS_OUTPUT)block(vx(g->x+CS_UI_GATE_HALF_WIDTH),vy(g->y-3),6,6,CS_UI_RGB565(CS_UI_OUTPUT_PIN_R,CS_UI_OUTPUT_PIN_G,CS_UI_OUTPUT_PIN_B));
  }
  placement_valid=can_place(cursor_x,cursor_y);
  ghost_block(vx(cursor_x-CS_UI_GATE_HALF_WIDTH),vy(cursor_y-CS_UI_GATE_HALF_HEIGHT),(int)(60*view_zoom),(int)(32*view_zoom),placement_valid?0x07e0:0xf800,96);
  line(vx(cursor_x),vy(cursor_y-21),vx(cursor_x),vy(cursor_y+21),0xffff);
  line(vx(cursor_x-35),vy(cursor_y),vx(cursor_x+35),vy(cursor_y),0xffff);
  /* Flush the GPU scene before the CPU debug-font overlay. */
  gu_finish_geometry();
  for(int gi=0;gi<render_snapshot.group_count;gi++)if(render_snapshot.groups[gi].active&&render_snapshot.group_bounds_valid[gi]){
   int x0=vx(render_snapshot.group_bounds[gi][0]),y0=vy(render_snapshot.group_bounds[gi][1]);
   if(x0>=0&&x0<W&&y0>=0&&y0<H){pspDebugScreenSetXY(x0/8,y0/8);pspDebugScreenSetTextColor(0xffbfffff);pspDebugScreenPrintf("%s",render_snapshot.groups[gi].name);}
  }
  for(int i=0;i<render_snapshot.gate_count;i++){
   CsGate*g=&render_snapshot.gates[i];int tx=vx(g->x),ty=vy(g->y);
   if(tx>=0&&tx<W&&ty>=0&&ty<H){pspDebugScreenSetXY((tx-(int)strlen(g->name)*4)/8,ty/8);pspDebugScreenSetTextColor(0xffffffff);pspDebugScreenPrintf("%s",g->name);}
  }
  /* Keep the workspace unobstructed: controls live in the menu/help pages,
     while the canvas gets nearly the full PSP viewport. */
  pspDebugScreenSetTextColor(0xffffffff);
  {unsigned long long now=sceKernelGetSystemTimeWide();
   if(!fps_window_start)fps_window_start=now;
   fps_frame_count++;
   if(now-fps_window_start>=1000000ULL){fps_display_value=(unsigned int)((unsigned long long)fps_frame_count*1000000ULL/(now-fps_window_start));fps_frame_count=0;fps_window_start=now;}
   pspDebugScreenSetXY(0,0);pspDebugScreenSetTextColor(0xffffffff);
   pspDebugScreenPrintf("CPUSim FPS:%u | SELECT+START: MENU",fps_display_value);
  }
  pspDebugScreenSetXY(0,1);
  pspDebugScreenPrintf("%s  %s  ADD:%d",running?"RUNNING":"PAUSED",
      selected>=0&&selected<sim.gate_count?sim.gates[selected].name:"NO SELECTION",add_type);
  /* Status is anchored at the bottom instead of covering the circuit. */
  pspDebugScreenSetXY(0,31);
  pspDebugScreenPrintf("T:%llu  CUR:%d,%d  %s",render_snapshot.ticks,cursor_x,cursor_y,
      placement_valid?"READY":"BLOCKED");
  {unsigned int used=psp_memory_used_estimate(),budget=CS_MEMORY_BUDGET_BYTES;
   CsMemoryStats ms;cs_memory_stats_get(&ms);
   pspDebugScreenSetXY(0,32);
   pspDebugScreenSetTextColor(used>=CS_MEMORY_WARNING_BYTES?0xff8080ff:
       (used>=CS_MEMORY_TARGET_BYTES?0xff80c0ff:0xff80ff80));
   pspDebugScreenPrintf("MEM %u.%02u/%u MiB  CORE %uK/%uK  REJ %u",
       used/(1024u*1024u),(used%(1024u*1024u))*100u/(1024u*1024u),
       budget/(1024u*1024u),(unsigned int)(ms.current_bytes/1024u),
       (unsigned int)(ms.peak_bytes/1024u),(unsigned int)ms.limit_rejections);
   pspDebugScreenSetTextColor(0xffffffff);
  }
  if(selected_wire>=0||trace_root>=0){draw_text(0,12,"TRACE: purple=origin | blue=upstream");draw_text(0,13,"orange=downstream consumers");}
 }else if(menu){
  block(0,0,W,H,0x1082);block(8,8,464,256,0x2104);
  gu_finish_geometry();
  pspDebugScreenSetTextColor(0xffffffff);
  draw_text(2,1,"CPUSim - CONTROL MENU");
  draw_text(2,3,"D-pad: navigate | CROSS: choose | TRIANGLE: more info | CIRCLE: back");
  if(menu_page==0){
   for(int i=0;i<6;i++){pspDebugScreenSetTextColor(i==menu_cursor?0xffe0:0xffffffff);pspDebugScreenSetXY(4,5+i*2);pspDebugScreenPrintf("%c %s",i==menu_cursor?'>':' ',menu_roots[i]);}
  }else if(menu_page==5){
   int visible=help_visible_count();
   int first=menu_cursor>8?menu_cursor-8:0;
   pspDebugScreenSetXY(4,3);
   pspDebugScreenPrintf("Search: %s | SQUARE: edit | START: clear",help_query[0]?help_query:"(all)");
   pspDebugScreenSetXY(4,4);
   if(help_filter<0)pspDebugScreenPrintf("Letter: ALL | L/R: change letter");
   else pspDebugScreenPrintf("Letter: %c | L/R: change letter",help_filter);
   for(int row=0;row<10&&first+row<visible;row++){
    int topic=help_topic_at_visible(first+row);
    if(topic<0)continue;
    pspDebugScreenSetTextColor(first+row==menu_cursor?0xffe0:0xffffffff);
    pspDebugScreenSetXY(4,6+row*2);
    pspDebugScreenPrintf("%c %s",first+row==menu_cursor?'>':' ',cs_help_entries[topic].title);
   }
  }else{
   for(int i=0;i<20&&menu_items[menu_page-1][i];i++){pspDebugScreenSetTextColor(i==menu_cursor?0xffe0:0xffffffff);pspDebugScreenSetXY(4,6+i*3);pspDebugScreenPrintf("%c %s",i==menu_cursor?'>':' ',menu_items[menu_page-1][i]);}
  }
  pspDebugScreenSetTextColor(0xffdfffff);
  pspDebugScreenSetXY(2,23);pspDebugScreenPrintf("%s",menu_summary());
  pspDebugScreenSetTextColor(0xffffffff);
  pspDebugScreenSetXY(2,28);if(selected>=0&&selected<sim.gate_count&&sim.gates[selected].type==CS_INPUT)pspDebugScreenPrintf("Gate %d: %s [%s]",selected,sim.gates[selected].name,cs_input_mode(&sim,selected)==CS_INPUT_PULSE?"PULSE":"TOGGLE");else pspDebugScreenPrintf("Gate %d: %s",selected,selected>=0&&selected<sim.gate_count?sim.gates[selected].name:"none");
 }else{
  block(0,0,W,H,0x1082);block(8,8,464,256,0x2104);
  gu_finish_geometry();
  pspDebugScreenSetTextColor(0xffffffff);draw_text(1,1,"CPUSim - CUSTOM NAME KEYBOARD");
  pspDebugScreenSetXY(1,3);pspDebugScreenPrintf("Name: %s_",edit_name);
  draw_text(1,5,"D-pad moves  CROSS inserts  CIRCLE deletes  START accepts  TRIANGLE cancels");
  for(int r=0;r<4;r++)for(int c=0;c<10;c++){
   int idx=r*10+c,x=12+c*45,y=64+r*34;
   block(x,y,40,27,idx==key_selected?0xffe0:0x7bef);
   pspDebugScreenSetTextColor(idx==key_selected?0x000000ff:0xffffffff);
   pspDebugScreenSetXY((x/8)+2,(y/8)+1);
   pspDebugScreenPrintf("%c",keys[r][c]);
  }
  block(12,205,88,30,key_selected==40?0xffe0:0x7bef);
  block(108,205,88,30,key_selected==41?0xffe0:0x7bef);
  block(204,205,88,30,key_selected==42?0xffe0:0x7bef);
  block(300,205,88,30,key_selected==43?0xffe0:0x7bef);
  pspDebugScreenSetTextColor(0xffffffff);
  draw_text(2,26,"SPACE");draw_text(14,26,"BKSP");draw_text(26,26,"OK");draw_text(38,26,"CANCEL");
 }
 sceKernelDcacheWritebackRange(fb,FB_BYTES);
 sceDisplaySetFrameBuf(fb,W,PSP_DISPLAY_PIXEL_FORMAT_565,PSP_DISPLAY_SETBUF_NEXTFRAME);
 sceDisplayWaitVblankStart();
}
static void begin_keyboard(void){if(selected<0||selected>=sim.gate_count)return;strncpy(edit_name,sim.gates[selected].name,CS_NAME-1);edit_name[CS_NAME-1]=0;key_selected=0;keyboard=1;}
static void add_char(char c){size_t n=strlen(edit_name);if(n<CS_NAME-1){edit_name[n]=c;edit_name[n+1]=0;}}
static void backspace(void){size_t n=strlen(edit_name);if(n)edit_name[n-1]=0;}
static void clear_selection(void){for(int i=0;i<CS_MAX_GATES;i++)selected_set[i]=0;selected=-1;}
static void select_at_cursor(void){
 clear_selection();
 for(int i=0;i<sim.gate_count;i++){CsGate*g=&sim.gates[i];if(cursor_x>=g->x-CS_UI_GATE_HALF_WIDTH&&cursor_x<g->x+CS_UI_GATE_HALF_WIDTH&&cursor_y>=g->y-CS_UI_GATE_HALF_HEIGHT&&cursor_y<g->y+CS_UI_GATE_HALF_HEIGHT){selected=i;selected_set[i]=1;break;}}
}
static void area_select(void){
 int l=area_x<cursor_x?area_x:cursor_x,r=area_x>cursor_x?area_x:cursor_x;
 int t=area_y<cursor_y?area_y:cursor_y,b=area_y>cursor_y?area_y:cursor_y;clear_selection();
 for(int i=0;i<sim.gate_count;i++){CsGate*g=&sim.gates[i];if(g->x-CS_UI_GATE_HALF_WIDTH>=l&&g->x+CS_UI_GATE_HALF_WIDTH<=r&&g->y-CS_UI_GATE_HALF_HEIGHT>=t&&g->y+CS_UI_GATE_HALF_HEIGHT<=b){selected_set[i]=1;selected=i;}}
}
static void copy_selection(void){
 int *map=ui_gate_map;int minx=0,miny=0,first=1;for(int i=0;i<CS_MAX_GATES;i++)map[i]=-1;clip_count=clip_wires=0;
 for(int i=0;i<sim.gate_count;i++)if(selected_set[i]){if(first){minx=sim.gates[i].x;miny=sim.gates[i].y;first=0;}if(sim.gates[i].x<minx)minx=sim.gates[i].x;if(sim.gates[i].y<miny)miny=sim.gates[i].y;map[i]=clip_count++;}
 if(!clip_count&&selected>=0&&selected<sim.gate_count){selected_set[selected]=1;copy_selection();return;}
 for(int i=0;i<sim.gate_count;i++)if(map[i]>=0){int k=map[i];clip_gates[k]=sim.gates[i];clip_gates[k].x-=minx;clip_gates[k].y-=miny;clip_break[k]=sim.breakpoints[i];clip_watch[k]=sim.watchpoints[i];clip_watch_value[k]=sim.watch_values[i];}
 for(int i=0;i<sim.wire_count;i++){CsWire*w=&sim.wires[i];if(map[w->from]>=0&&map[w->to]>=0){clip_from[clip_wires]=map[w->from];clip_to[clip_wires]=map[w->to];clip_pin[clip_wires++]=w->input;}}
}
static void cut_selection(void){for(int i=sim.gate_count-1;i>=0;i--)if(selected_set[i])cs_remove_gate(&sim,i);clear_selection();}
static void paste_selection(void){
 if(clip_count<=0||clip_count>CS_MAX_GATES||clip_wires<0||clip_wires>CS_MAX_WIRES||sim.gate_count+clip_count>CS_MAX_GATES||sim.wire_count+clip_wires>CS_MAX_WIRES)return;
 int *map=ui_gate_map;
 for(int i=0;i<clip_count;i++){
  int x=cursor_x+clip_gates[i].x,y=cursor_y+clip_gates[i].y,t=clip_gates[i].type;
  if(x<-32768||x>32767||y<-32768||y>32767||t<CS_INPUT||t>CS_CUSTOM||!can_place(x,y))return;
  for(int j=0;j<i;j++){int ox=cursor_x+clip_gates[j].x,oy=cursor_y+clip_gates[j].y;if(x<ox+CS_UI_GATE_HALF_WIDTH*2&&x>ox-CS_UI_GATE_HALF_WIDTH*2&&y<oy+CS_UI_GATE_HALF_HEIGHT*2&&y>oy-CS_UI_GATE_HALF_HEIGHT*2)return;}
 }
 for(int i=0;i<clip_wires;i++)if(clip_from[i]<0||clip_from[i]>=clip_count||clip_to[i]<0||clip_to[i]>=clip_count||(clip_pin[i]!=0&&clip_pin[i]!=1))return;
 clear_selection();
 for(int i=0;i<clip_count;i++){CsGate*g=&clip_gates[i];map[i]=cs_add_gate(&sim,(CsGateType)g->type,cursor_x+g->x,cursor_y+g->y,g->name);if(map[i]<0)return;sim.gates[map[i]].value=g->value;sim.gates[map[i]].enabled=g->enabled;sim.gates[map[i]].previous=g->previous;sim.breakpoints[map[i]]=clip_break[i];sim.watchpoints[map[i]]=clip_watch[i];sim.watch_values[map[i]]=clip_watch_value[i];selected_set[map[i]]=1;selected=map[i];}
 for(int i=0;i<clip_wires;i++)cs_connect(&sim,map[clip_from[i]],map[clip_to[i]],clip_pin[i]);
 cursor_x=snap20(cursor_x+60);cursor_y=snap20(cursor_y+60);
}
static void psp_boot_failure(const char*reason){
 pspDebugScreenSetTextColor(0xffffffff);
 pspDebugScreenSetXY(1,2);pspDebugScreenPrintf("CPUSim failed to initialize");
 pspDebugScreenSetXY(1,4);pspDebugScreenPrintf("%s",reason?reason:"Unknown startup error");
 pspDebugScreenSetXY(1,7);pspDebugScreenPrintf("Press CROSS to exit.");
 for(;;){SceCtrlData p;sceCtrlReadBufferPositive(&p,1);if(p.Buttons&PSP_CTRL_CROSS)break;sceDisplayWaitVblankStart();}
 sceKernelExitGame();
}
static int psp_initialize_demo_circuit(void){
 int a=cs_add_gate(&sim,CS_INPUT,35,90,"A");
 int b=cs_add_gate(&sim,CS_INPUT,35,150,"B");
 int g=cs_add_gate(&sim,CS_AND,190,120,"AND");
 int o=cs_add_gate(&sim,CS_OUTPUT,365,120,"OUT");
 if(a<0||b<0||g<0||o<0)return 0;
 return cs_connect(&sim,a,g,0)&&cs_connect(&sim,b,g,1)&&cs_connect(&sim,g,o,0);
}
int main(void){
 psp_boot_stage("entered main");
 sceCtrlSetSamplingCycle(0);sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
 psp_boot_stage("controller initialized");
 psp_memory_baseline_free=(unsigned int)sceKernelTotalFreeMemSize();
 fb=(unsigned short*)sceGeEdramGetAddr();
 if(!fb)psp_boot_failure("Unable to allocate the PSP video framebuffer.");
 memset(fb,0,FB_BYTES);
 sceKernelDcacheWritebackRange(fb,FB_BYTES);
 sceGuInit();
 sceGuStart(GU_DIRECT,gu_list);
 sceGuDrawBuffer(GU_PSM_5650,fb,W);
 sceGuOffset(2048-(W/2),2048-(H/2));
 sceGuViewport(2048,2048,W,H);
 sceGuScissor(0,0,W,H);
 sceGuEnable(GU_SCISSOR_TEST);
 sceGuDisable(GU_DEPTH_TEST);
 sceGuDisable(GU_TEXTURE_2D);
 sceGuFinish();sceGuSync(0,0);
 sceDisplaySetFrameBuf(fb,W,PSP_DISPLAY_PIXEL_FORMAT_565,PSP_DISPLAY_SETBUF_IMMEDIATE);
 pspDebugScreenInitEx(fb,PSP_DISPLAY_PIXEL_FORMAT_565,1);
 psp_boot_stage("EDRAM framebuffer and display initialized");
 cs_init(&sim);
 psp_boot_stage("simulation core initialized");
 psp_input=cs_input_create();
 if(!psp_input)psp_boot_failure("The shared input context could not be initialized.");
 cs_memory_account_static(sizeof(sim));
 /* Keep tracked core allocations below 20 MiB, reserving 4 MiB of the
    PSP-1000 working-memory budget for untracked platform/runtime use. */
 cs_memory_set_limit(CS_MEMORY_TARGET_BYTES);
 psp_boot_stage("memory budget configured");
 if(!psp_initialize_demo_circuit())psp_boot_failure("The initial circuit could not be created.");
 psp_boot_stage("demo circuit created; interactive loop entered");
 while(1){
  SceCtrlData p;sceCtrlReadBufferPositive(&p,1);unsigned int bts=p.Buttons;
  psp_input_button(bts,PSP_CTRL_UP,CS_BUTTON_DPAD_UP);
  psp_input_button(bts,PSP_CTRL_DOWN,CS_BUTTON_DPAD_DOWN);
  psp_input_button(bts,PSP_CTRL_LEFT,CS_BUTTON_DPAD_LEFT);
  psp_input_button(bts,PSP_CTRL_RIGHT,CS_BUTTON_DPAD_RIGHT);
  psp_input_button(bts,PSP_CTRL_CROSS,CS_BUTTON_ACCEPT);
  psp_input_button(bts,PSP_CTRL_CIRCLE,CS_BUTTON_BACK);
  psp_input_button(bts,PSP_CTRL_TRIANGLE,CS_BUTTON_TRIANGLE);
  psp_input_button(bts,PSP_CTRL_LTRIGGER,CS_BUTTON_SHOULDER_L);
  psp_input_button(bts,PSP_CTRL_RTRIGGER,CS_BUTTON_SHOULDER_R);
  psp_input_pointer();
  if(keyboard){
   if(pressed(bts,PSP_CTRL_LEFT)&&key_selected%10>0)key_selected--;
   if(pressed(bts,PSP_CTRL_RIGHT)&&key_selected%10<9)key_selected++;
   if(pressed(bts,PSP_CTRL_UP)&&key_selected>=10)key_selected-=10;
   if(pressed(bts,PSP_CTRL_DOWN)&&key_selected<40)key_selected+=10;
   if(pressed(bts,PSP_CTRL_CROSS)){
    if(key_selected<40){
     if(help_search_keyboard){size_t n=strlen(help_query);if(n<CS_NAME-1){help_query[n]=keys[key_selected/10][key_selected%10];help_query[n+1]=0;}}
     else add_char(keys[key_selected/10][key_selected%10]);
    }else if(key_selected==40){
     if(help_search_keyboard){size_t n=strlen(help_query);if(n<CS_NAME-1){help_query[n]=' ';help_query[n+1]=0;}}
     else add_char(' ');
    }else if(key_selected==41){if(help_search_keyboard){size_t n=strlen(help_query);if(n)help_query[n-1]=0;}else backspace();}
    else if(key_selected==42){
     if(help_search_keyboard){keyboard=0;help_search_keyboard=0;menu=1;menu_page=5;menu_cursor=0;}
     else if(chip_bind_keyboard){int pin=atoi(edit_name);int ok=cs_set_custom_chip_input_source(&sim,pending_bind_instance,pin,pending_bind_source);pspDebugScreenPrintf(ok?"Chip input reconnected.":"Invalid input pin or source.");keyboard=0;chip_bind_keyboard=0;pending_bind_instance=pending_bind_source=-1;}else if(selected>=0&&selected<sim.gate_count){strncpy(sim.gates[selected].name,edit_name,CS_NAME-1);sim.gates[selected].name[CS_NAME-1]=0;keyboard=0;}
    }else if(key_selected==43){
     keyboard=0;if(chip_bind_keyboard){chip_bind_keyboard=0;pending_bind_instance=pending_bind_source=-1;}if(help_search_keyboard){help_search_keyboard=0;menu=1;menu_page=5;menu_cursor=0;}
    }
   }
   if(pressed(bts,PSP_CTRL_CIRCLE)){if(help_search_keyboard){size_t n=strlen(help_query);if(n)help_query[n-1]=0;}else backspace();}
   if(pressed(bts,PSP_CTRL_START)){
    if(help_search_keyboard){keyboard=0;help_search_keyboard=0;menu=1;menu_page=5;menu_cursor=0;}
    else if(chip_bind_keyboard){int pin=atoi(edit_name);int ok=cs_set_custom_chip_input_source(&sim,pending_bind_instance,pin,pending_bind_source);pspDebugScreenPrintf(ok?"Chip input reconnected.":"Invalid input pin or source.");keyboard=0;chip_bind_keyboard=0;pending_bind_instance=pending_bind_source=-1;}
    else if(selected>=0&&selected<sim.gate_count){strncpy(sim.gates[selected].name,edit_name,CS_NAME-1);sim.gates[selected].name[CS_NAME-1]=0;keyboard=0;}
   }
   if(pressed(bts,PSP_CTRL_TRIANGLE)){keyboard=0;if(chip_bind_keyboard){chip_bind_keyboard=0;pending_bind_instance=pending_bind_source=-1;}if(help_search_keyboard){help_search_keyboard=0;menu=1;menu_page=5;menu_cursor=0;}}
  }else if(optimizer_detail){
   if(pressed(bts,PSP_CTRL_UP)&&optimizer_scroll>0)optimizer_scroll--;
   if(pressed(bts,PSP_CTRL_DOWN)&&optimizer_scroll<help_wrapped_line_count(optimizer_text)-20)optimizer_scroll++;
   if(pressed(bts,PSP_CTRL_CIRCLE)||pressed(bts,PSP_CTRL_CROSS)){optimizer_detail=0;menu=1;menu_page=3;menu_cursor=2;}
  }else if(help_detail>=0){
   {int max_scroll=help_wrapped_line_count(cs_help_entries[help_detail].details)-18;if(max_scroll<0)max_scroll=0;
    if(pressed(bts,PSP_CTRL_UP)&&help_scroll_line>0)help_scroll_line--;
    if(pressed(bts,PSP_CTRL_DOWN)&&help_scroll_line<max_scroll)help_scroll_line++;}
   if(pressed(bts,PSP_CTRL_CIRCLE)||pressed(bts,PSP_CTRL_CROSS)){help_detail=-1;help_scroll_line=0;menu=1;menu_page=5;menu_cursor=0;}
  }else if(menu){
   int count=0;
   if(menu_page==0)count=6;else if(menu_page==5)count=help_visible_count();else while(count<20&&menu_items[menu_page-1][count])count++;
   if(pressed(bts,PSP_CTRL_UP)&&menu_cursor>0)menu_cursor--;
   if(pressed(bts,PSP_CTRL_DOWN)&&menu_cursor<count-1)menu_cursor++;
   if(menu_page==5&&pressed(bts,PSP_CTRL_LTRIGGER)){help_filter=help_filter<0?'Z':(help_filter=='A'?-1:help_filter-1);menu_cursor=0;}
   if(menu_page==5&&pressed(bts,PSP_CTRL_RTRIGGER)){help_filter=help_filter<0?'A':(help_filter=='Z'?-1:help_filter+1);menu_cursor=0;}
   if(menu_page==5&&pressed(bts,PSP_CTRL_START)){help_filter=-1;help_query[0]=0;menu_cursor=0;}
   if(menu_page==5&&pressed(bts,PSP_CTRL_SQUARE)){help_search_keyboard=1;keyboard=1;key_selected=0;menu=0;}
   if(pressed(bts,PSP_CTRL_CIRCLE)){if(menu_page==0)menu=0;else{menu_page=0;menu_cursor=0;}}
   if(pressed(bts,PSP_CTRL_TRIANGLE)&&menu_page>0){
    int topic=-1;
    if(menu_page==1){static const int m[]={0,1,2,12};if(menu_cursor<4)topic=m[menu_cursor];}
    else if(menu_page==2){static const int m[]={13,9,9,14,9,13,10,10,10,13,6,6};if(menu_cursor<12)topic=m[menu_cursor];}
    else if(menu_page==3)topic=menu_cursor==0?3:4;
    else if(menu_page==6)topic=5;
    else if(menu_page==4)topic=7;
    if(topic>=0){help_detail=topic;help_scroll_line=0;menu=0;}
   }
   if(pressed(bts,PSP_CTRL_CROSS)){
    if(menu_page==0){menu_page=menu_cursor+1;menu_cursor=0;}
    else if(menu_page==1){
     if(menu_cursor==0)running=!running;
     else if(menu_cursor==1)cs_step(&sim);
     else if(menu_cursor==2)cs_reverse(&sim);
     else if(menu_cursor==3)cs_reset(&sim);
    }else if(menu_page==2){
     if(menu_cursor==0)select_at_cursor();
     else if(menu_cursor==1&&placement_valid){int id=cs_add_gate(&sim,(CsGateType)add_type,cursor_x,cursor_y,"GATE");if(id>=0){clear_selection();selected=id;selected_set[id]=1;cursor_x=snap20(cursor_x+60);cursor_y=snap20(cursor_y);}}
     else if(menu_cursor==2){static const int types[]={CS_AND,CS_OR,CS_XOR,CS_NOT,CS_NAND,CS_NOR,CS_CLOCK,CS_INPUT,CS_OUTPUT};int i=0;while(i<9&&types[i]!=add_type)i++;add_type=types[(i+1)%9];}
     else if(menu_cursor==3&&sim.gate_count>1){int target=(selected+1)%sim.gate_count;if(cs_connect(&sim,selected,target,wire_pin))wire_pin=1-wire_pin;}
     else if(menu_cursor==4&&selected>=0&&selected<sim.gate_count&&sim.gates[selected].type==CS_INPUT)cs_activate_input(&sim,selected);
     else if(menu_cursor==18&&selected>=0&&selected<sim.gate_count&&sim.gates[selected].type==CS_INPUT){int mode=cs_input_mode(&sim,selected);cs_set_input_mode(&sim,selected,mode==CS_INPUT_PULSE?CS_INPUT_TOGGLE:CS_INPUT_PULSE);}
      else if(menu_cursor==5)begin_keyboard();
     else if(menu_cursor==6)copy_selection();
     else if(menu_cursor==7){copy_selection();cut_selection();}
     else if(menu_cursor==8)paste_selection();
     else if(menu_cursor==9){if(!area_anchor){area_x=cursor_x;area_y=cursor_y;area_anchor=1;}else{area_select();area_anchor=0;}}
     else if(menu_cursor==10){int n=0;for(int i=0;i<sim.gate_count;i++)if(selected_set[i])ui_gate_ids[n++]=i;int id=cs_create_group(&sim,ui_gate_ids,n,"CHIP");if(id<0)pspDebugScreenPrintf("Cannot group mixed parent selections");}
     else if(menu_cursor==11&&selected>=0){int group=cs_gate_group(&sim,selected);if(group>=0)cs_ungroup(&sim,group);}
     else if(menu_cursor==12){
      int n=0;
      for(int i=0;i<sim.gate_count;i++)if(selected_set[i])ui_gate_ids[n++]=i;
      CsMemoryStats before,after;cs_memory_stats_get(&before);
      int made=cs_create_custom_chip_from_selection(&sim,ui_gate_ids,n,cursor_x,cursor_y,"CHIP",ui_gate_outputs,CS_MAX_GATES);
      cs_memory_stats_get(&after);
      if(made>0){memset(selected_set,0,sizeof(selected_set));for(int i=0;i<made;i++)selected_set[ui_gate_outputs[i]]=1;selected=ui_gate_outputs[0];}
      else pspDebugScreenPrintf(after.limit_rejections>before.limit_rejections?"Memory limit reached: chip was not created.":"Chip creation rejected: select ordered INPUT/logic/OUTPUT gates and include every child-chip input source.");
     }else if(menu_cursor==13){
      int iid=cs_gate_instance(&sim,selected);CsMemoryStats before,after;cs_memory_stats_get(&before);
      int made=iid>=0?cs_duplicate_custom_chip_instance(&sim,iid,cursor_x,cursor_y,"CHIP",ui_gate_outputs,CS_MAX_GATES):0;
      cs_memory_stats_get(&after);
      if(made>0){memset(selected_set,0,sizeof(selected_set));for(int i=0;i<made;i++)selected_set[ui_gate_outputs[i]]=1;selected=ui_gate_outputs[0];}
      else pspDebugScreenPrintf(after.limit_rejections>before.limit_rejections?"Memory limit reached: chip was not duplicated.":"Select a reusable chip output proxy first.");
     }else if(menu_cursor==14){
      if(pending_chip_edit<0){
       pending_chip_edit=cs_gate_instance(&sim,selected);
       if(pending_chip_edit<0)pspDebugScreenPrintf("Select a chip output proxy first.");
       else pspDebugScreenPrintf("Now area-select replacement INPUT/logic/OUTPUT gates (nested chips are allowed), then choose Replace chip definition again.");
      }else{
       int n=0;
       for(int i=0;i<sim.gate_count;i++)if(selected_set[i])ui_gate_ids[n++]=i;
       CsMemoryStats before,after;cs_memory_stats_get(&before);
       int ok=cs_update_custom_chip_instance_from_selection(&sim,pending_chip_edit,ui_gate_ids,n);
       cs_memory_stats_get(&after);pending_chip_edit=-1;
       if(!ok)pspDebugScreenPrintf(after.limit_rejections>before.limit_rejections?"Memory limit reached: chip definition was not changed.":"Replacement rejected: match interface pin counts and gate order.");
      }
     }else if(menu_cursor==15){
      int proxy=-1;
      for(int i=0;i<sim.gate_count;i++)if(selected_set[i]&&sim.gates[i].type==CS_CUSTOM){proxy=i;break;}
      int iid=proxy>=0?cs_gate_instance(&sim,proxy):-1;
      if(iid<0||selected<0||selected>=sim.gate_count||selected==proxy)pspDebugScreenPrintf("Select a chip proxy and a different source gate; last selected is source.");
      else if(cs_custom_chip_input_count(&sim,iid)<=0)pspDebugScreenPrintf("Chip has no input pins.");
      else{pending_bind_instance=iid;pending_bind_source=selected;strcpy(edit_name,"0");key_selected=0;chip_bind_keyboard=1;keyboard=1;menu=0;}
     }else if(menu_cursor==16){if(selected<0||selected>=sim.gate_count)pspDebugScreenPrintf("Select a gate to trace.");else{selected_wire=-1;trace_root=trace_root==selected?-1:selected;pspDebugScreenPrintf(trace_root<0?"Trace cleared.":"Dependency trace enabled.");}}else if(menu_cursor==17){int hit=-1;float best=18.0f;for(int wi=0;wi<sim.wire_count;wi++){CsWire*w=&sim.wires[wi];if(w->from<0||w->from>=sim.gate_count||w->to<0||w->to>=sim.gate_count)continue;CsGate*a=&sim.gates[w->from],*b=&sim.gates[w->to];float ax=a->x+34,ay=a->y+12,bx=b->x,by=b->y+12,dx=bx-ax,dy=by-ay,len=dx*dx+dy*dy,t=len>0?((cursor_x-ax)*dx+(cursor_y-ay)*dy)/len:0;if(t<0)t=0;if(t>1)t=1;float ex=ax+t*dx,ey=ay+t*dy,dist=sqrtf((cursor_x-ex)*(cursor_x-ex)+(cursor_y-ey)*(cursor_y-ey));if(dist<best){best=dist;hit=wi;}}if(hit<0)pspDebugScreenPrintf("No wire near cursor; move cursor onto a connection.");else{selected_wire=selected_wire==hit?-1:hit;if(selected_wire>=0){selected_wire_from=sim.wires[hit].from;selected_wire_to=sim.wires[hit].to;selected_wire_pin=sim.wires[hit].input;}else selected_wire_from=selected_wire_to=selected_wire_pin=-1;trace_root=-1;pspDebugScreenPrintf(selected_wire<0?"Wire trace cleared.":"Tracing selected wire path.");}}
    }else if(menu_page==3){
     if(menu_cursor==0&&selected>=0&&selected<sim.gate_count)cs_set_breakpoint(&sim,selected,!sim.breakpoints[selected]);
     else if(menu_cursor==1&&selected>=0&&selected<sim.gate_count)cs_set_watchpoint(&sim,selected,!sim.watchpoints[selected],sim.gates[selected].value);
     else if(menu_cursor==2){cs_optimizer_report(&sim,optimizer_text,sizeof(optimizer_text));optimizer_scroll=0;optimizer_detail=1;menu=0;}
     else if(menu_cursor==3){cs_set_profiling(&sim,!sim.profile_enabled);}
     else if(menu_cursor==4){CsProfile v;cs_profile_get(&sim,&v);snprintf(optimizer_text,sizeof(optimizer_text),"SIMULATION PROFILE\nProfiling: %s\nTicks: %llu\nGates evaluated: %llu\nLogic operations: %llu\nCustom-chip executions: %llu\nFused operations: %llu\nPlan rebuilds: %llu\nOptimized nodes: %llu\nConstant folds: %llu\nCoalesced nodes: %llu\nDeduplicated links: %llu\n\nUse Reset profile counters to start a fresh measurement.",sim.profile_enabled?"enabled":"disabled",(unsigned long long)v.ticks,(unsigned long long)v.gates_evaluated,(unsigned long long)v.logic_operations,(unsigned long long)v.instance_executions,(unsigned long long)v.fused_operations,(unsigned long long)v.plan_rebuilds,(unsigned long long)v.optimized_nodes,(unsigned long long)v.constant_folds,(unsigned long long)v.coalesced_nodes,(unsigned long long)v.links_deduplicated);optimizer_scroll=0;optimizer_detail=1;menu=0;}
     else if(menu_cursor==5){cs_profile_reset(&sim);}
     else if(menu_cursor==6){
      if(psp_bench){pspDebugScreenPrintf("Benchmark is already running.");}
      else{
       psp_bench=(CsSim*)cs_memory_alloc(sizeof(CsSim));
       if(!psp_bench){snprintf(optimizer_text,sizeof(optimizer_text),"Not enough memory for benchmark workspace.");optimizer_scroll=0;optimizer_detail=1;menu=0;}
       else{
        psp_bench_level=0;psp_bench_phase=0;psp_bench_done=0;
        psp_bench_elapsed[0]=psp_bench_elapsed[1]=0;
        psp_bench_rate[0]=psp_bench_rate[1]=0;
        psp_bench_gates[0]=psp_bench_gates[1]=0;
        *psp_bench=sim;memset(psp_bench->breakpoints,0,sizeof(psp_bench->breakpoints));
        memset(psp_bench->watchpoints,0,sizeof(psp_bench->watchpoints));
        psp_bench->stop_reason=0;psp_bench->stop_gate=-1;
        cs_set_optimization_level(psp_bench,CS_OPTIMIZE_MINIMAL);
        cs_set_profiling(psp_bench,1);cs_profile_reset(psp_bench);
        optimizer_text[0]=0;optimizer_scroll=0;optimizer_detail=1;menu=0;
       }
      }
     }
    }else if(menu_page==4){
     sceIoMkdir("ms0:/PSP/GAME",0777);sceIoMkdir("ms0:/PSP/GAME/cpusim",0777);
     if(menu_cursor==0){if(!cs_save(&sim,project_path))pspDebugScreenPrintf("Save failed: check memory-stick space and file access.");}
     else if(menu_cursor==1){CsMemoryStats before,after;cs_memory_stats_get(&before);int ok=cs_load(&sim,project_path);cs_memory_stats_get(&after);if(ok){selected=0;running=0;view_x=view_y=0;view_zoom=1.0f;}else pspDebugScreenPrintf(after.limit_rejections>before.limit_rejections?"Memory limit reached: project was not loaded; current circuit is unchanged.":"Load failed: missing/invalid project or file access error.");}
    }else if(menu_page==6){
     int level=cs_optimization_level(&sim)==CS_OPTIMIZE_ADVANCED?CS_OPTIMIZE_MINIMAL:CS_OPTIMIZE_ADVANCED;
     cs_set_optimization_level(&sim,level);
     pspDebugScreenPrintf("Optimization level: %s",level==CS_OPTIMIZE_ADVANCED?"Advanced":"Minimal");
    }else if(menu_page==5){
     {int topic=help_topic_at_visible(menu_cursor);if(topic>=0){help_detail=topic;help_scroll_line=0;menu=0;menu_page=0;menu_cursor=0;}}
    }
   }
  }else{
   if((bts&PSP_CTRL_SELECT)&&pressed(bts,PSP_CTRL_START)){menu=1;menu_page=0;menu_cursor=0;}
   if(p.Lx<112)view_x+=((112-p.Lx)/16.0f);
   if(p.Lx>144)view_x-=((p.Lx-144)/16.0f);
   if(p.Ly<112)view_y+=((112-p.Ly)/16.0f);
   if(p.Ly>144)view_y-=((p.Ly-144)/16.0f);
   /* Keep the PSP navigation selector fixed on screen while zooming.
      cursor_x/cursor_y are world coordinates; vx/vy give its current screen
      position. Recompute the view translation after changing the scale so
      the point under the selector remains stationary. */
   {
    float old_zoom=view_zoom;
    float zoom_delta=((bts&PSP_CTRL_RTRIGGER)?0.015f:0.0f)-
                     ((bts&PSP_CTRL_LTRIGGER)?0.015f:0.0f);
    float new_zoom=old_zoom+zoom_delta;
    if(new_zoom<0.4f)new_zoom=0.4f;
    if(new_zoom>2.5f)new_zoom=2.5f;
    if(new_zoom!=old_zoom){
     float selector_screen_x=cursor_x*old_zoom+view_x;
     float selector_screen_y=cursor_y*old_zoom+view_y;
     view_zoom=new_zoom;
     view_x=selector_screen_x-cursor_x*new_zoom;
     view_y=selector_screen_y-cursor_y*new_zoom;
    }
   }

   if(selected>=0&&selected<sim.gate_count){
    if(!selected_set[selected])selected_set[selected]=1;
    int dx=pressed(bts,PSP_CTRL_LEFT)?-20:(pressed(bts,PSP_CTRL_RIGHT)?20:0);
    int dy=pressed(bts,PSP_CTRL_UP)?-20:(pressed(bts,PSP_CTRL_DOWN)?20:0),ok=1;
    if(dx||dy){
     for(int i=0;i<sim.gate_count;i++)if(selected_set[i])for(int j=0;j<sim.gate_count;j++)if(!selected_set[j]){
      int nx=sim.gates[i].x+dx,ny=sim.gates[i].y+dy,gx=sim.gates[j].x,gy=sim.gates[j].y;
      if(nx<gx+CS_UI_GATE_HALF_WIDTH*2&&nx>gx-CS_UI_GATE_HALF_WIDTH*2&&ny<gy+CS_UI_GATE_HALF_HEIGHT*2&&ny>gy-CS_UI_GATE_HALF_HEIGHT*2)ok=0;
     }
     if(ok)for(int i=0;i<sim.gate_count;i++)if(selected_set[i])cs_move_gate(&sim,i,sim.gates[i].x+dx,sim.gates[i].y+dy);
     cursor_x+=dx;cursor_y+=dy;
    }
   }else{
    if(pressed(bts,PSP_CTRL_LEFT))cursor_x-=20;
    if(pressed(bts,PSP_CTRL_RIGHT))cursor_x+=20;
    if(pressed(bts,PSP_CTRL_UP))cursor_y-=20;
    if(pressed(bts,PSP_CTRL_DOWN))cursor_y+=20;
   }
   if(running){cs_step(&sim);if(cs_stop_reason(&sim))running=0;}
  }
  /* Run at most 256 benchmark ticks per display frame. The benchmark owns a
     private simulator copy and never touches the live circuit. */
  if(psp_bench){
   int ok=1;
   if(psp_bench_phase==0){
    ok=cs_run_ticks(psp_bench,128);
    if(ok){cs_profile_reset(psp_bench);psp_bench_begin=sceKernelGetSystemTimeWide();psp_bench_phase=1;}
   }else{
    int remaining=10000-psp_bench_done;
    int batch=remaining>256?256:remaining;
    ok=cs_run_ticks(psp_bench,(unsigned long long)batch);
    if(ok)psp_bench_done+=batch;
    if(ok&&psp_bench_done>=10000){
     unsigned long long finish=sceKernelGetSystemTimeWide();
     if(finish>=psp_bench_begin)psp_bench_elapsed[psp_bench_level]=finish-psp_bench_begin;
     {CsProfile prof;cs_profile_get(psp_bench,&prof);
      psp_bench_rate[psp_bench_level]=psp_bench_elapsed[psp_bench_level]?10000000000.0/(double)psp_bench_elapsed[psp_bench_level]:0;
      psp_bench_gates[psp_bench_level]=(double)prof.gates_evaluated/10000.0;}
     if(psp_bench_level==0){
      psp_bench_level=1;psp_bench_phase=0;psp_bench_done=0;
      *psp_bench=sim;memset(psp_bench->breakpoints,0,sizeof(psp_bench->breakpoints));
      memset(psp_bench->watchpoints,0,sizeof(psp_bench->watchpoints));
      psp_bench->stop_reason=0;psp_bench->stop_gate=-1;
      cs_set_optimization_level(psp_bench,CS_OPTIMIZE_ADVANCED);
      cs_set_profiling(psp_bench,1);cs_profile_reset(psp_bench);
     }else psp_bench_phase=2;
    }
   }
   if(!ok){psp_bench_phase=2;}
   if(psp_bench_phase==2){
    if(!ok)snprintf(optimizer_text,sizeof(optimizer_text),"Benchmark stopped: a simulation batch could not complete. The open circuit was not modified.");
    else snprintf(optimizer_text,sizeof(optimizer_text),"PERFORMANCE BENCHMARK\\nCircuit: %d gates, %d wires\\nTicks per level: 10,000 after 128 warm-up ticks\\n\\nMinimal: %llu us, %.1f ticks/s, %.2f evaluated gates/tick\\nAdvanced: %llu us, %.1f ticks/s, %.2f evaluated gates/tick\\n\\nRuns on a private copy in 256-tick frame slices. The open circuit is unchanged.",sim.gate_count,sim.wire_count,psp_bench_elapsed[0],psp_bench_rate[0],psp_bench_gates[0],psp_bench_elapsed[1],psp_bench_rate[1],psp_bench_gates[1]);
    cs_memory_free(psp_bench,sizeof(CsSim));psp_bench=0;optimizer_scroll=0;
   }else{
    snprintf(optimizer_text,sizeof(optimizer_text),"BENCHMARK RUNNING\\nLevel: %s\\nProgress: %d / 10,000 ticks\\n\\nThe UI remains responsive. The open circuit is not modified.\\nPress CIRCLE to close this report; benchmark continues safely.",psp_bench_level?"Advanced":"Minimal",psp_bench_phase==0?0:psp_bench_done);
   }
  }
  previous_buttons=bts;render();
  /* Pace the frontend to the display refresh. Without this yield the main
     loop can saturate the PSP CPU while polling input and redrawing, leaving
     no scheduling headroom for the OS and making input feel intermittently
     sticky. Continuous simulation remains bounded to one tick per frame. */
  sceDisplayWaitVblankStart();
 }
 return 0;
}
