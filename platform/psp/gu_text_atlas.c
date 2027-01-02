#include "psp_text_atlas.h"
#include <pspgu.h>
#include <pspkernel.h>
#include <string.h>
#include <stdint.h>

#define ATLAS_W 256
#define ATLAS_H 256
#define CACHE_COUNT 128
#define MAX_BATCH 1024
#define MAX_GLYPH 62

typedef struct AtlasEntry { uint32_t hash; uint16_t x,y,w,h; uint32_t age; } AtlasEntry;
typedef struct AtlasVertex { unsigned int color; short u,v; short x,y,z; } AtlasVertex;
static unsigned char __attribute__((aligned(64))) atlas[ATLAS_W*ATLAS_H];
static unsigned int __attribute__((aligned(64))) clut[256];
static AtlasEntry entries[CACHE_COUNT];
static AtlasVertex __attribute__((aligned(64))) vertices[MAX_BATCH*2];
static uint32_t age_counter=1;
static unsigned int shelf_x=1,shelf_y=1,shelf_h=0;
static int ready=0;

static uint32_t hash_glyph(const CsVectorSdfGlyph*g){
 uint32_t h=2166136261u;
 for(int y=0;y<g->height;y++)for(int x=0;x<g->width;x++){h^=g->pixels[y*g->stride+x];h*=16777619u;}
 h^=(uint32_t)g->width;h*=16777619u;h^=(uint32_t)g->height;h*=16777619u;return h?h:1;
}
static void atlas_reset(void){
 memset(atlas,0,sizeof(atlas));memset(entries,0,sizeof(entries));
 shelf_x=shelf_y=1;shelf_h=0;
 sceKernelDcacheWritebackRange(atlas,sizeof(atlas));
}
int psp_text_atlas_init(void){
 for(unsigned int i=0;i<256;i++){
  unsigned int a=i<=112?0:(i>=144?255:(i-112)*255/32);
  clut[i]=(a<<24)|0x00ffffffu;
 }
 memset(vertices,0,sizeof(vertices));atlas_reset();
 sceKernelDcacheWritebackRange(clut,sizeof(clut));sceGuClutMode(GU_PSM_8888,0,0xff,0);sceGuClutLoad(32,clut);
 ready=1;return 1;
}
void psp_text_atlas_shutdown(void){ready=0;}
uint32_t psp_text_atlas_memory_bytes(void){return sizeof(atlas)+sizeof(clut)+sizeof(entries)+sizeof(vertices);}
static int place_glyph(const CsVectorSdfGlyph*g,AtlasEntry*out){
 uint32_t hash=hash_glyph(g);int slot=-1;uint32_t oldest=0xffffffffu;
 for(int i=0;i<CACHE_COUNT;i++){
  if(entries[i].hash==hash&&entries[i].w==g->width&&entries[i].h==g->height){entries[i].age=age_counter++;*out=entries[i];return 1;}
  if(!entries[i].hash){slot=i;break;}
  if(entries[i].age<oldest){oldest=entries[i].age;slot=i;}
 }
 if(g->width<=0||g->height<=0||g->width>MAX_GLYPH||g->height>MAX_GLYPH)return 0;
 if(shelf_x+(unsigned)g->width+1>ATLAS_W){shelf_x=1;shelf_y+=shelf_h+1;shelf_h=0;}
 if(shelf_y+(unsigned)g->height+1>ATLAS_H){atlas_reset();slot=0;}
 AtlasEntry e;e.hash=hash;e.x=(uint16_t)shelf_x;e.y=(uint16_t)shelf_y;e.w=(uint16_t)g->width;e.h=(uint16_t)g->height;e.age=age_counter++;
 for(int y=0;y<g->height;y++)memcpy(atlas+(e.y+y)*ATLAS_W+e.x,g->pixels+y*g->stride,(size_t)g->width);
 shelf_x+=(unsigned)g->width+1;if((unsigned)g->height>shelf_h)shelf_h=(unsigned)g->height;
 entries[slot]=e;*out=e;return 1;
}
static unsigned int pack_color(CsColor c){return ((unsigned int)c.a<<24)|((unsigned int)c.b<<16)|((unsigned int)c.g<<8)|c.r;}
void psp_text_atlas_draw_batch(void*user,const CsVectorSdfGlyph*g,uint32_t count){
 (void)user;if(!ready||!g||!count)return;
 if(count>MAX_BATCH)count=MAX_BATCH;
 uint32_t used=0;
 for(uint32_t i=0;i<count;i++){
  AtlasEntry e;if(!g[i].pixels||!place_glyph(&g[i],&e))continue;
  AtlasVertex*a=&vertices[used*2],*b=a+1;unsigned int color=pack_color(g[i].color);
  a->color=b->color=color;a->u=e.x;a->v=e.y;a->x=(short)g[i].x;a->y=(short)g[i].y;a->z=0;
  b->u=(short)(e.x+e.w);b->v=(short)(e.y+e.h);
  b->x=(short)(g[i].x+g[i].width_px);b->y=(short)(g[i].y+g[i].height_px);b->z=0;used++;
 }
 if(!used)return;
 sceKernelDcacheWritebackRange(atlas,sizeof(atlas));
 sceKernelDcacheWritebackRange(vertices,((used*2*sizeof(AtlasVertex)+63)&~63));
 sceGuClutMode(GU_PSM_8888,0,0xff,0);sceGuClutLoad(32,clut);
 sceGuEnable(GU_TEXTURE_2D);sceGuTexMode(GU_PSM_T8,0,0,0);
 sceGuTexImage(0,ATLAS_W,ATLAS_H,ATLAS_W,atlas);
 sceGuTexFunc(GU_TFX_MODULATE,GU_TCC_RGBA);sceGuTexFilter(GU_LINEAR,GU_LINEAR);
 sceGuEnable(GU_BLEND);sceGuBlendFunc(GU_ADD,GU_SRC_ALPHA,GU_ONE_MINUS_SRC_ALPHA,0,0);
 sceGuDrawArray(GU_SPRITES,GU_TEXTURE_16BIT|GU_COLOR_8888|GU_VERTEX_16BIT|GU_TRANSFORM_2D,(int)(used*2),0,vertices);
 sceGuDisable(GU_BLEND);sceGuDisable(GU_TEXTURE_2D);
}
