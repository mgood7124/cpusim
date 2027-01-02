#include "sim.h"
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include <vector>
#include <queue>
#include <algorithm>
#include <limits>

/* Gate centres sit on intersections of the shared 24-unit screen grid.
   The renderer maps one logical world unit to two screen units. */
static int cs_snap_node_coordinate(int value){int snapped=(int)lround((double)value/12.0)*12;return snapped>32760?32760:(snapped<-32760?-32760:snapped);}

/* Shared layout geometry is expressed in world units. The Windows renderer's
   60x32 screen-unit gate body maps to 30x16 world units. Centres stay on the
   12-unit grid, so adjacent occupied cells cannot overlap on any frontend. */
#define CS_LAYOUT_HALF_WIDTH 18
#define CS_LAYOUT_HALF_HEIGHT 6
static int cs_layout_overlap(int ax,int ay,int bx,int by){
 return abs(ax-bx)<CS_LAYOUT_HALF_WIDTH*2 && abs(ay-by)<CS_LAYOUT_HALF_HEIGHT*2;
}
static int cs_layout_position_clear(const CsSim*s,int x,int y,const uint8_t moving[CS_MAX_GATES]){
 for(int i=0;i<s->gate_count;i++){
  if(moving&&moving[i])continue;
  if(cs_layout_overlap(x,y,s->gates[i].x,s->gates[i].y))return 0;
 }
 return 1;
}
static int cs_layout_find_position(const CsSim*s,int* x,int* y){
 int ox=cs_snap_node_coordinate(*x),oy=cs_snap_node_coordinate(*y);
 if(cs_layout_position_clear(s,ox,oy,0)){*x=ox;*y=oy;return 1;}
 /* Search concentric Manhattan rings. The first free location is the nearest
    grid cell by Manhattan distance and is deterministic across platforms. */
 for(int radius=1;radius<=128;radius++){
  for(int dx=-radius;dx<=radius;dx++){
   int dy=radius-abs(dx);
   int candidates[2]={dy,-dy};
   for(int k=0;k<(dy?2:1);k++){
    int nx=ox+dx*12,ny=oy+candidates[k]*12;
    if(nx<-32760||nx>32760||ny<-32760||ny>32760)continue;
    if(cs_layout_position_clear(s,nx,ny,0)){*x=nx;*y=ny;return 1;}
   }
  }
 }
 return 0;
}

/* Account for large temporary simulator workspaces. This reports only
   allocations routed through this core allocator, not total process memory.
   Counters saturate instead of wrapping on long-running or unusual workloads. */
static CsMemoryStats cs_memory_stats={0,0,0,0,0,0};
static uint32_t cs_memory_counter_add(uint32_t value,uint64_t amount){
 return amount>(uint64_t)(UINT32_MAX-value)?UINT32_MAX:value+(uint32_t)amount;
}
/* Store the requested size beside each allocation so a mismatched free
   argument cannot corrupt accounting. The union preserves malloc alignment. */
typedef union { size_t bytes; long double align_long_double; void *align_pointer; } CsMemoryHeader;
void cs_memory_set_limit(uint32_t bytes){cs_memory_stats.limit_bytes=bytes;}
void *cs_memory_alloc(size_t bytes){
 if(bytes>(size_t)-1-sizeof(CsMemoryHeader)){
  cs_memory_stats.failed_allocations=cs_memory_counter_add(cs_memory_stats.failed_allocations,1);return 0;
 }
 if(cs_memory_stats.limit_bytes && (bytes>cs_memory_stats.limit_bytes || cs_memory_stats.current_bytes>cs_memory_stats.limit_bytes-(uint32_t)bytes)){
  cs_memory_stats.failed_allocations=cs_memory_counter_add(cs_memory_stats.failed_allocations,1);
  cs_memory_stats.limit_rejections=cs_memory_counter_add(cs_memory_stats.limit_rejections,1);return 0;
 }
 CsMemoryHeader *header=(CsMemoryHeader*)malloc(sizeof(CsMemoryHeader)+bytes);
 if(!header){cs_memory_stats.failed_allocations=cs_memory_counter_add(cs_memory_stats.failed_allocations,1);return 0;}
 header->bytes=bytes;
 cs_memory_stats.current_bytes=cs_memory_counter_add(cs_memory_stats.current_bytes,(uint64_t)bytes);
 if(cs_memory_stats.current_bytes>cs_memory_stats.peak_bytes)cs_memory_stats.peak_bytes=cs_memory_stats.current_bytes;
 cs_memory_stats.allocation_count=cs_memory_counter_add(cs_memory_stats.allocation_count,1);
 return (void*)(header+1);
}
void cs_memory_free(void *p,size_t bytes){
 (void)bytes;
 if(!p)return;
 CsMemoryHeader *header=((CsMemoryHeader*)p)-1;
 size_t actual=header->bytes;
 if((uint64_t)actual>=cs_memory_stats.current_bytes)cs_memory_stats.current_bytes=0;
 else cs_memory_stats.current_bytes-=(uint32_t)actual;
 free(header);
}
void cs_memory_account_static(size_t bytes){
 cs_memory_stats.current_bytes=cs_memory_counter_add(cs_memory_stats.current_bytes,(uint64_t)bytes);
 if(cs_memory_stats.current_bytes>cs_memory_stats.peak_bytes)cs_memory_stats.peak_bytes=cs_memory_stats.current_bytes;
 cs_memory_stats.allocation_count=cs_memory_counter_add(cs_memory_stats.allocation_count,1);
}
void cs_memory_stats_get(CsMemoryStats*out){if(out)*out=cs_memory_stats;}
void cs_memory_stats_reset_peak(void){cs_memory_stats.peak_bytes=cs_memory_stats.current_bytes;}
struct CsChipBuildScratch {
 int map[CS_MAX_GATES],expanded_ids[CS_MAX_GATES],nested_ready[CS_MAX_INSTANCES];
 int nested_outputs[CS_MAX_GATES];
 uint8_t included[CS_MAX_GATES];
 int child_inputs[CS_MAX_GATES],child_old_outputs[CS_MAX_GATES],mapped_inputs[CS_MAX_GATES],child_map[CS_MAX_GATES];
};
struct CsChipBuildWorkspace {
 CsChipBuildScratch *value;
 CsChipBuildWorkspace():value((CsChipBuildScratch*)cs_memory_alloc(sizeof(CsChipBuildScratch))){}
 ~CsChipBuildWorkspace(){cs_memory_free(value,sizeof(CsChipBuildScratch));}
 CsChipBuildScratch *get() const{return value;}
 operator bool() const{return value!=0;}
};
struct CsSimWorkspace {
 CsSim *value;
 CsSimWorkspace():value((CsSim*)cs_memory_alloc(sizeof(CsSim))){}
 ~CsSimWorkspace(){cs_memory_free(value,sizeof(CsSim));}
 CsSim *get() const{return value;}
 CsSim *operator->() const{return value;}
 operator bool() const{return value!=0;}
};
static int bit(int v){return v?1:0;}
static void history_set(unsigned char*row,int gate,unsigned char value){unsigned char mask=(unsigned char)(1u<<(gate&7));if(value)row[gate>>3]|=mask;else row[gate>>3]&=(unsigned char)~mask;}
static unsigned char history_get(const unsigned char*row,int gate){return (unsigned char)((row[gate>>3]>>(gate&7))&1u);}

/* Shared, immutable combinational templates. Instance inputs and output
   proxy gates are stored in a compact binding pool; internal values are
   recomputed each tick, so reverse history only needs the visible proxies. */
/* Graph equivalence ignores gate-array order, coordinates and names while
   preserving gate types, connectivity, interface pin order and fan-out. */
typedef struct { const CsGate *gates; const CsTemplateGate *template_gates; int gate_count; } CsGraphView;
static int graph_type(const CsGraphView*a,int id){return a->gates?a->gates[id].type:a->template_gates[id].type;}
static int graph_in_a(const CsGraphView*a,int id){return a->gates?a->gates[id].in_a:a->template_gates[id].in_a;}
static int graph_in_b(const CsGraphView*a,int id){return a->gates?a->gates[id].in_b:a->template_gates[id].in_b;}
static int graph_edge(const CsGraphView*a,int from,int to){
 int t=graph_type(a,to);(void)t;
 return (graph_in_a(a,to)==from)+(graph_in_b(a,to)==from);
}
static int graph_indegree(const CsGraphView*a,int id){return (graph_in_a(a,id)>=0)+(graph_in_b(a,id)>=0);}
static int graph_outdegree(const CsGraphView*a,int id){int n=0;for(int i=0;i<a->gate_count;i++)n+=graph_edge(a,id,i);return n;}
static int graph_candidate(const CsGraphView*a,const CsGraphView*b,const int*map,const int*reverse,int x,int y){
 if(graph_type(a,x)!=graph_type(b,y)||graph_indegree(a,x)!=graph_indegree(b,y)||graph_outdegree(a,x)!=graph_outdegree(b,y))return 0;
 for(int i=0;i<a->gate_count;i++)if(map[i]>=0){int j=map[i];if(graph_edge(a,x,i)!=graph_edge(b,y,j)||graph_edge(a,i,x)!=graph_edge(b,j,y))return 0;}
 /* Compare unmatched typed fan-in/fan-out signatures with scalar counters. */
 for(int type=0;type<=CS_CUSTOM;type++){
  int ap=0,bp=0,as=0,bs=0;
  for(int i=0;i<a->gate_count;i++)if(map[i]<0&&graph_type(a,i)==type){ap+=graph_edge(a,i,x);as+=graph_edge(a,x,i);}
  for(int i=0;i<b->gate_count;i++)if(reverse[i]<0&&graph_type(b,i)==type){bp+=graph_edge(b,i,y);bs+=graph_edge(b,y,i);}
  if(ap!=bp||as!=bs)return 0;
 }
 return 1;
}
/* Iterative matcher scratch is tracked against the simulator memory budget.
   A failed workspace allocation is distinct from a non-equivalent graph. */
struct CsGraphMatchScratch {
 int frame_x[CS_MAX_GATES],frame_next[CS_MAX_GATES],frame_choice[CS_MAX_GATES];
 int map[CS_MAX_GATES],reverse[CS_MAX_GATES];
};
struct CsGraphMatchWorkspace {
 CsGraphMatchScratch *value;
 CsGraphMatchWorkspace():value((CsGraphMatchScratch*)cs_memory_alloc(sizeof(CsGraphMatchScratch))){}
 ~CsGraphMatchWorkspace(){cs_memory_free(value,sizeof(CsGraphMatchScratch));}
 operator bool() const{return value!=0;}
};
static int graph_match_search(const CsGraphView*a,const CsGraphView*b,CsGraphMatchScratch*w,int mapped){
 int*map=w->map,*reverse=w->reverse,*frame_x=w->frame_x,*frame_next=w->frame_next,*frame_choice=w->frame_choice;
 int depth=mapped;
 for(int i=depth;i<CS_MAX_GATES;i++)frame_x[i]=-1;
 while(1){
  if(depth==a->gate_count)return 1;
  if(frame_x[depth]<0){
   int best=-1,best_count=CS_MAX_GATES+1;
   for(int x=0;x<a->gate_count;x++)if(map[x]<0){
    int count=0;
    for(int y=0;y<b->gate_count;y++)if(reverse[y]<0&&graph_candidate(a,b,map,reverse,x,y))count++;
    if(count<best_count){best=x;best_count=count;if(count<=1)break;}
   }
   if(best<0||best_count==0){
    if(depth==mapped)return 0;
    depth--;map[frame_x[depth]]=-1;reverse[frame_choice[depth]]=-1;
    continue;
   }
   frame_x[depth]=best;frame_next[depth]=0;frame_choice[depth]=-1;
  }
  int x=frame_x[depth],candidate=-1;
  for(int y=frame_next[depth];y<b->gate_count;y++)if(reverse[y]<0&&graph_candidate(a,b,map,reverse,x,y)){candidate=y;break;}
  if(candidate>=0){
   frame_next[depth]=candidate+1;frame_choice[depth]=candidate;
   map[x]=candidate;reverse[candidate]=x;depth++;
   if(depth<a->gate_count)frame_x[depth]=-1;
   continue;
  }
  frame_x[depth]=-1;
  if(depth==mapped)return 0;
  depth--;map[frame_x[depth]]=-1;reverse[frame_choice[depth]]=-1;
 }
}
static int graph_equivalent_views(const CsGraphView*a,const CsGraphView*b){
  if(!a||!b||a->gate_count!=b->gate_count)return 0;
  int ac[CS_CUSTOM+1]={0},bc[CS_CUSTOM+1]={0};
  for(int i=0;i<a->gate_count;i++){int t=graph_type(a,i);if(t<0||t>CS_CUSTOM)return 0;ac[t]++;}
  for(int i=0;i<b->gate_count;i++){int t=graph_type(b,i);if(t<0||t>CS_CUSTOM)return 0;bc[t]++;}
  for(int i=0;i<=CS_CUSTOM;i++)if(ac[i]!=bc[i])return 0;
  CsGraphMatchWorkspace workspace;if(!workspace)return -1;
  CsGraphMatchScratch*w=workspace.value;
  int *map=w->map,*reverse=w->reverse;
  for(int i=0;i<a->gate_count;i++){map[i]=-1;reverse[i]=-1;}
  int bi=0,ao=0;
  for(int i=0;i<a->gate_count;i++)if(graph_type(a,i)==CS_INPUT){while(bi<b->gate_count&&graph_type(b,bi)!=CS_INPUT)bi++;if(bi>=b->gate_count)return 0;map[i]=bi;reverse[bi]=i;bi++;}
  bi=0;
  for(int i=0;i<a->gate_count;i++)if(graph_type(a,i)==CS_OUTPUT){while(bi<b->gate_count&&graph_type(b,bi)!=CS_OUTPUT)bi++;if(bi>=b->gate_count)return 0;map[i]=bi;reverse[bi]=i;ao++;bi++;}
  for(int i=0;i<a->gate_count;i++)if(map[i]>=0){int j=map[i];if(graph_indegree(a,i)!=graph_indegree(b,j)||graph_outdegree(a,i)!=graph_outdegree(b,j))return 0;for(int q=0;q<a->gate_count;q++)if(map[q]>=0&&(graph_edge(a,i,q)!=graph_edge(b,j,map[q])||graph_edge(a,q,i)!=graph_edge(b,map[q],j)))return 0;}
  return graph_match_search(a,b,w,ao+ac[CS_INPUT]);
}
static uint32_t template_hash(const CsSim*d){
 uint32_t h=2166136261u;
 for(int i=0;i<=CS_CUSTOM;i++){uint32_t v=0;for(int q=0;q<d->gate_count;q++)v+=(uint8_t)d->gates[q].type==i;h=(h^v)*16777619u;}
 h=(h^(uint32_t)d->gate_count)*16777619u;return h;
}
static int template_equal(const CsSim*s,const CsSim*d,const CsTemplate*t){
 if(t->gate_count!=d->gate_count||t->gate_offset>s->template_gate_count||t->gate_count>s->template_gate_count-t->gate_offset)return 0;
 CsGraphView stored={0,&s->template_gates[t->gate_offset],t->gate_count},definition={d->gates,0,d->gate_count};
 return graph_equivalent_views(&stored,&definition);
}
static int validate_template(const CsSim*d,int*inputs,int*outputs){
 if(!d||d->gate_count<=0||d->gate_count>CS_MAX_TEMPLATE_GATES)return 0;
 *inputs=*outputs=0;
 for(int i=0;i<d->gate_count;i++){
  const CsGate*g=&d->gates[i];
  if(!g->enabled)return 0;
  if(g->type==CS_INPUT){if(g->in_a!=-1||g->in_b!=-1)return 0;(*inputs)++;continue;}
  if(g->type==CS_OUTPUT)(*outputs)++;
  else if(g->type!=CS_AND&&g->type!=CS_OR&&g->type!=CS_XOR&&g->type!=CS_NOT&&g->type!=CS_NAND&&g->type!=CS_NOR)return 0;
  if(g->in_a<0||g->in_a>=i)return 0;
  if(g->type==CS_AND||g->type==CS_OR||g->type==CS_XOR||g->type==CS_NAND||g->type==CS_NOR){if(g->in_b<0||g->in_b>=i)return 0;}
  else if(g->in_b!=-1)return 0;
 }
 return *outputs>0;
}
int cs_add_custom_chip(CsSim*dst,const CsSim*def,int x,int y,const char*name,
                       const int*input_sources,int input_count,int*output_ids,int output_capacity){
 if(!dst||!def||dst==def||input_count<0||output_capacity<0||(!input_sources&&input_count))return 0;
 int required_inputs=0,required_outputs=0;
 if(!validate_template(def,&required_inputs,&required_outputs)||required_inputs!=input_count||required_outputs>output_capacity||!output_ids||
    dst->gate_count+required_outputs>CS_MAX_GATES||dst->binding_count+input_count+required_outputs>CS_MAX_BINDINGS)return 0;
 for(int i=0;i<input_count;i++)if(input_sources[i]<0||input_sources[i]>=dst->gate_count)return 0;
 for(int i=0;i<def->gate_count;i++)if(def->gates[i].type==CS_OUTPUT){int64_t gx=(int64_t)x+def->gates[i].x,gy=(int64_t)y+def->gates[i].y;if(gx<-32768||gx>32767||gy<-32768||gy>32767)return 0;}
 int tid=-1;uint32_t hash=template_hash(def);
 for(int i=0;i<dst->template_count;i++)if(dst->templates[i].hash==hash){int equal=template_equal(dst,def,&dst->templates[i]);if(equal<0)return 0;if(equal){tid=i;break;}}
 int new_template=tid<0;
 if(new_template&&(dst->template_count>=CS_MAX_TEMPLATES||dst->template_gate_count+def->gate_count>CS_MAX_TEMPLATE_GATES))return 0;
 int iid=-1;for(int q=0;q<dst->instance_count;q++)if(!dst->instances[q].active){iid=q;break;}if(iid<0){if(dst->instance_count>=CS_MAX_INSTANCES)return 0;iid=dst->instance_count++;}int bind=dst->binding_count;
 if(new_template){
  tid=dst->template_count++;
  CsTemplate*t=&dst->templates[tid];t->gate_offset=dst->template_gate_count;t->gate_count=def->gate_count;t->hash=hash;
  for(int i=0;i<def->gate_count;i++){CsTemplateGate*g=&dst->template_gates[dst->template_gate_count++];g->type=def->gates[i].type;g->in_a=(int16_t)def->gates[i].in_a;g->in_b=(int16_t)def->gates[i].in_b;}
 }
 CsInstance*inst=&dst->instances[iid];memset(inst,0,sizeof(*inst));inst->template_id=(int16_t)tid;inst->active=1;inst->binding_offset=(uint16_t)bind;inst->input_count=(uint16_t)input_count;inst->output_count=(uint16_t)required_outputs;
 for(int i=0;i<input_count;i++){dst->bindings[dst->binding_count++].gate=(int16_t)input_sources[i];}
 int out=0;
 for(int i=0;i<def->gate_count;i++)if(def->gates[i].type==CS_OUTPUT){
  char label[CS_NAME];if(name&&name[0]){strncpy(label,name,CS_NAME-1);label[CS_NAME-1]=0;}else strncpy(label,"CHIP",CS_NAME-1);
  int gx=x+def->gates[i].x,gy=y+def->gates[i].y;
  int id=cs_add_gate(dst,CS_CUSTOM,gx,gy,label);
  if(id<0)return 0;
  dst->gates[id].instance=(int16_t)iid;dst->gates[id].pin=(int16_t)out;
  dst->bindings[dst->binding_count++].gate=(int16_t)id;output_ids[out++]=id;
 }
 (void)bind;
 return out;
}

/* Turn a selected, topologically ordered combinational subgraph into a shared
   template and place its first instance. Selected INPUT gates define the
   ordered interface; selected OUTPUT gates define the ordered outputs.
   Original gates and wires remain as the editable source circuit. */
static int build_chip_definition_from_selection(CsSim*s,const int*ids,int count,CsSim*def,int*input_sources,int*input_count,int output_capacity){
 if(!s||!ids||!def||!input_count||count<=0||count>CS_MAX_GATES)return 0;
 CsChipBuildWorkspace workspace;if(!workspace)return 0;
 CsChipBuildScratch*scratch=workspace.get();
 int*map=scratch->map,*expanded_ids=scratch->expanded_ids,*nested_ready=scratch->nested_ready;
 int*nested_outputs=scratch->nested_outputs,*child_inputs=scratch->child_inputs;
 int*child_old_outputs=scratch->child_old_outputs,*mapped_inputs=scratch->mapped_inputs,*child_map=scratch->child_map;
 uint8_t*included=scratch->included;
 memset(nested_ready,0,sizeof(scratch->nested_ready));memset(included,0,sizeof(scratch->included));
 for(int n=0;n<count;n++){int id=ids[n];if(id<0||id>=s->gate_count||included[id]||(n&&ids[n-1]>=id))return 0;included[id]=1;}
 /* Expand a selected output proxy to the complete multi-output instance. */
 for(int n=0;n<count;n++)if(s->gates[ids[n]].type==CS_CUSTOM){int iid=cs_gate_instance(s,ids[n]);if(iid<0)return 0;for(int g=0;g<s->gate_count;g++)if(s->gates[g].type==CS_CUSTOM&&cs_gate_instance(s,g)==iid)included[g]=1;}
 count=0;for(int g=0;g<s->gate_count;g++)if(included[g])expanded_ids[count++]=g;
 if(count<=0||count>CS_MAX_GATES)return 0;
 for(int i=0;i<CS_MAX_GATES;i++){map[i]=-1;nested_outputs[i]=-1;}
 for(int n=0;n<count;n++)map[expanded_ids[n]]=-2;
 int minx=32767,miny=32767;
 for(int n=0;n<count;n++){const CsGate*g=&s->gates[expanded_ids[n]];if(g->x<minx)minx=g->x;if(g->y<miny)miny=g->y;}
 cs_init(def);*input_count=0;
 for(int n=0;n<count;n++){
  int src=expanded_ids[n];const CsGate*g=&s->gates[src];
  if(!g->enabled||g->type==CS_CLOCK)return 0;
  if(g->type==CS_CUSTOM){
   int iid=cs_gate_instance(s,src);if(iid<0||iid>=CS_MAX_INSTANCES)return 0;
   if(!nested_ready[iid]){
    CsSimWorkspace child;
    if(!child)return 0;
    int child_gates=cs_copy_custom_chip_definition(s,iid,child.get(),child_inputs,CS_MAX_GATES,child_old_outputs,CS_MAX_GATES);
    if(child_gates<=0)return 0;
    for(int p=0;p<s->instances[iid].input_count;p++){
     int source=child_inputs[p];if(source<0||source>=s->gate_count||map[source]<0)return 0;
     mapped_inputs[p]=map[source];
    }
    int input_pin=0,output_pin=0;
    for(int q=0;q<CS_MAX_GATES;q++)child_map[q]=-1;
    for(int q=0;q<child->gate_count;q++){
     const CsGate*cg=&child->gates[q];
     if(cg->type==CS_INPUT){
      if(input_pin>=s->instances[iid].input_count)return 0;
      child_map[q]=mapped_inputs[input_pin++];
      continue;
     }
     int gx=g->x-minx+cg->x,gy=g->y-miny+cg->y;
     int old_proxy=-1;
     if(cg->type==CS_OUTPUT){
      if(output_pin>=s->instances[iid].output_count)return 0;
      old_proxy=child_old_outputs[output_pin];
      if(old_proxy<0||old_proxy>=s->gate_count)return 0;
      gx=s->gates[old_proxy].x-minx;gy=s->gates[old_proxy].y-miny;
     }
     int made=cs_add_gate(def,(CsGateType)cg->type,gx,gy,cg->name);
     if(made<0)return 0;
     child_map[q]=made;
     if(cg->type==CS_OUTPUT)nested_outputs[old_proxy]=made;
     CsGate*dst=&def->gates[made];
     if(cg->in_a>=0){if(cg->in_a>=q||child_map[cg->in_a]<0)return 0;dst->in_a=(int16_t)child_map[cg->in_a];}
     if(cg->in_b>=0){if(cg->in_b>=q||child_map[cg->in_b]<0)return 0;dst->in_b=(int16_t)child_map[cg->in_b];}
    }
    if(input_pin!=s->instances[iid].input_count||output_pin!=s->instances[iid].output_count)return 0;
    nested_ready[iid]=1;
   }
   int pin=(int)g->pin;if(pin<0||pin>=s->instances[iid].output_count)return 0;
   map[src]=nested_outputs[src];if(map[src]<0)return 0;continue;
  }
  int id=cs_add_gate(def,(CsGateType)g->type,g->x-minx,g->y-miny,g->name);
  if(id<0)return 0;map[src]=id;
  if(g->type==CS_INPUT){if(!input_sources||*input_count>=CS_MAX_GATES)return 0;input_sources[(*input_count)++]=src;}
 }
 for(int n=0;n<count;n++){
  const CsGate*g=&s->gates[expanded_ids[n]];
  if(g->type==CS_CUSTOM||g->type==CS_INPUT)continue;
  int qid=map[expanded_ids[n]];if(qid<0||qid>=def->gate_count)return 0;
  CsGate*q=&def->gates[qid];
  if(g->in_a<0||g->in_a>=s->gate_count||map[g->in_a]<0)return 0;q->in_a=(int16_t)map[g->in_a];
  if(g->type==CS_AND||g->type==CS_OR||g->type==CS_XOR||g->type==CS_NAND||g->type==CS_NOR){
   if(g->in_b<0||g->in_b>=s->gate_count||map[g->in_b]<0)return 0;q->in_b=(int16_t)map[g->in_b];
  }else if(g->in_b!=-1)return 0;
 }
 int outputs=0;for(int i=0;i<def->gate_count;i++)if(def->gates[i].type==CS_OUTPUT)outputs++;
 return outputs>0&&outputs<=output_capacity;
}
int cs_create_custom_chip_from_selection(CsSim*s,const int*ids,int count,int x,int y,const char*name,int*output_ids,int output_capacity){
 if(!s||!output_ids||output_capacity<=0)return 0;
 CsSimWorkspace def;CsChipBuildWorkspace scratch;
 if(!def||!scratch)return 0;
 int*input_sources=scratch.get()->child_inputs;int inputs=0;
 if(!build_chip_definition_from_selection(s,ids,count,def.get(),input_sources,&inputs,output_capacity))return 0;
 return cs_add_custom_chip(s,def.get(),x,y,name,input_sources,inputs,output_ids,output_capacity);
}
int cs_update_custom_chip_instance_from_selection(CsSim*s,int iid,const int*ids,int count){
 if(!s||iid<0||iid>=s->instance_count)return 0;
 CsSimWorkspace def;CsChipBuildWorkspace scratch;
 if(!def||!scratch)return 0;
 int*ignored_inputs=scratch.get()->child_inputs;int inputs=0;
 if(!build_chip_definition_from_selection(s,ids,count,def.get(),ignored_inputs,&inputs,CS_MAX_GATES))return 0;
 return cs_update_custom_chip_instance(s,iid,def.get());
}
int cs_gate_instance(const CsSim*s,int gate){
 if(!s||gate<0||gate>=s->gate_count||s->gates[gate].type!=CS_CUSTOM)return -1;
 int iid=s->gates[gate].instance;return iid>=0&&iid<s->instance_count&&s->instances[iid].active?iid:-1;
}
int cs_custom_chip_input_count(const CsSim*s,int iid){
 if(!s||iid<0||iid>=s->instance_count)return -1;
 const CsInstance*in=&s->instances[iid];
 if(!in->active||in->binding_offset+in->input_count+in->output_count>s->binding_count)return -1;
 return in->input_count;
}
int cs_custom_chip_input_source(const CsSim*s,int iid,int pin){
 int count=cs_custom_chip_input_count(s,iid);if(count<0||pin<0||pin>=count)return -1;
 const CsInstance*in=&s->instances[iid];return s->bindings[in->binding_offset+pin].gate;
}
struct CsDependencyScratch { uint8_t seen[CS_MAX_GATES]; int stack[CS_MAX_GATES]; };
struct CsDependencyWorkspace {
 CsDependencyScratch *value;
 CsDependencyWorkspace():value((CsDependencyScratch*)cs_memory_alloc(sizeof(CsDependencyScratch))){}
 ~CsDependencyWorkspace(){cs_memory_free(value,sizeof(CsDependencyScratch));}
 operator bool() const{return value!=0;}
};
static int source_depends_on_instance_output(const CsSim*s,int source,int iid){
 CsDependencyWorkspace workspace;if(!workspace)return 1;
 uint8_t*seen=workspace.value->seen;int*stack=workspace.value->stack,top=0;memset(seen,0,sizeof(workspace.value->seen));
 if(source<0||source>=s->gate_count)return 1;
 stack[top++]=source;seen[source]=1;
 while(top){
  int id=stack[--top];const CsGate*g=&s->gates[id];
  if(g->type==CS_CUSTOM){
   int child=g->instance;if(child==iid)return 1;
   if(child<0||child>=s->instance_count||!s->instances[child].active)return 1;
   const CsInstance*ci=&s->instances[child];
   if(ci->binding_offset+ci->input_count+ci->output_count>s->binding_count)return 1;
   for(int p=0;p<ci->input_count;p++){
    int dep=s->bindings[ci->binding_offset+p].gate;
    if(dep<0||dep>=s->gate_count)return 1;
    if(!seen[dep]){seen[dep]=1;stack[top++]=dep;}
   }
  }else if(g->type!=CS_INPUT&&g->type!=CS_CLOCK){
   int deps[2]={g->in_a,g->in_b},n=(g->type==CS_AND||g->type==CS_OR||g->type==CS_XOR||g->type==CS_NAND||g->type==CS_NOR)?2:1;
   for(int p=0;p<n;p++){
    int dep=deps[p];if(dep<0||dep>=s->gate_count)return 1;
    if(!seen[dep]){seen[dep]=1;stack[top++]=dep;}
   }
  }
 }
 return 0;
}
int cs_set_custom_chip_input_source(CsSim*s,int iid,int pin,int source){
 int count=cs_custom_chip_input_count(s,iid);
 if(count<0||pin<0||pin>=count||source<0||source>=s->gate_count||!s->gates[source].enabled)return 0;
 const CsInstance*in=&s->instances[iid];
 if(source_depends_on_instance_output(s,source,iid))return 0;
 int offset=(int)in->binding_offset+pin;
 if(offset<0||offset>=s->binding_count)return 0;
 s->bindings[offset].gate=(int16_t)source;
 for(int p=0;p<in->output_count;p++){
  int b=(int)in->binding_offset+in->input_count+p;
  if(b>=0&&b<s->binding_count){int proxy=s->bindings[b].gate;if(proxy>=0&&proxy<s->gate_count)s->gates[proxy].value=0;}
 }
 s->history_head=s->history_count=0;s->stop_reason=0;s->stop_gate=-1;
 s->fusion_dirty=1;s->execution_plan_count=0;
 return 1;
}
static void cs_trace_direction(const CsSim*s,int root,uint8_t*visited,int upstream){
 if(root<0||root>=s->gate_count)return;
 visited[root]=1;
 int changed;
 do{
  changed=0;
  if(upstream){
   for(int id=0;id<s->gate_count;id++)if(visited[id]){
    const CsGate*g=&s->gates[id];
    if(g->type==CS_CUSTOM&&g->instance>=0&&g->instance<s->instance_count){
     const CsInstance*in=&s->instances[g->instance];
     if(in->active&&in->binding_offset+in->input_count<=s->binding_count)
      for(int p=0;p<in->input_count;p++){int x=s->bindings[in->binding_offset+p].gate;if(x>=0&&x<s->gate_count&&!visited[x]){visited[x]=1;changed=1;}}
    }else{
     int n=(g->type==CS_AND||g->type==CS_OR||g->type==CS_XOR||g->type==CS_NAND||g->type==CS_NOR)?2:((g->type==CS_INPUT||g->type==CS_CLOCK)?0:1);
     int v[2]={g->in_a,g->in_b};
     for(int p=0;p<n;p++)if(v[p]>=0&&v[p]<s->gate_count&&!visited[v[p]]){visited[v[p]]=1;changed=1;}
    }
   }
  }else{
   for(int i=0;i<s->gate_count;i++)if(!visited[i]){
    const CsGate*g=&s->gates[i];int yes=(g->in_a>=0&&g->in_a<s->gate_count&&visited[g->in_a])||(g->in_b>=0&&g->in_b<s->gate_count&&visited[g->in_b]);
    if(!yes&&g->type==CS_CUSTOM&&g->instance>=0&&g->instance<s->instance_count){
     const CsInstance*in=&s->instances[g->instance];
     if(in->active&&in->binding_offset+in->input_count+in->output_count<=s->binding_count)
      for(int p=0;p<in->input_count;p++)if(s->bindings[in->binding_offset+p].gate>=0&&s->bindings[in->binding_offset+p].gate<s->gate_count&&visited[s->bindings[in->binding_offset+p].gate]){yes=1;break;}
    }
    if(yes){visited[i]=1;changed=1;}
   }
  }
 }while(changed);
}
static void cs_trace_walk(const CsSim*s,int root,uint8_t*u,uint8_t*d){
 cs_trace_direction(s,root,u,1);cs_trace_direction(s,root,d,0);
}
int cs_trace_compute(const CsSim*s,int root,uint8_t*gf,int gc,uint8_t*wf,int wc){if(!s||!gf||!wf||gc<s->gate_count||wc<s->wire_count||root<0||root>=s->gate_count)return 0;memset(gf,0,(size_t)gc);memset(wf,0,(size_t)wc);uint8_t u[CS_MAX_GATES]={0},d[CS_MAX_GATES]={0};cs_trace_walk(s,root,u,d);for(int i=0;i<s->gate_count;i++)gf[i]=(uint8_t)((u[i]?1:0)|(d[i]?2:0)|(i==root?4:0));for(int i=0;i<s->wire_count;i++){const CsWire*w=&s->wires[i];if(w->from>=0&&w->from<s->gate_count&&w->to>=0&&w->to<s->gate_count)wf[i]=(uint8_t)((u[w->to]&&(u[w->from]||w->to==root)?1:0)|(d[w->from]&&(d[w->to]||w->from==root)?2:0));}return 1;}
int cs_trace_wire_compute(const CsSim*s,int wire,uint8_t*gf,int gc,uint8_t*wf,int wc){if(!s||!gf||!wf||gc<s->gate_count||wc<s->wire_count||wire<0||wire>=s->wire_count)return 0;const CsWire*sw=&s->wires[wire];if(sw->from<0||sw->from>=s->gate_count||sw->to<0||sw->to>=s->gate_count)return 0;uint8_t up[CS_MAX_GATES]={0},down[CS_MAX_GATES]={0};cs_trace_direction(s,sw->from,up,1);cs_trace_direction(s,sw->to,down,0);memset(gf,0,(size_t)gc);memset(wf,0,(size_t)wc);for(int i=0;i<s->gate_count;i++)gf[i]=(uint8_t)((up[i]?1:0)|(down[i]?2:0)|((i==sw->from||i==sw->to)?4:0));for(int i=0;i<s->wire_count;i++){const CsWire*w=&s->wires[i];if(w->from<0||w->from>=s->gate_count||w->to<0||w->to>=s->gate_count)continue;wf[i]=(uint8_t)(i==wire?4:((up[w->from]&&up[w->to]?1:0)|(down[w->from]&&down[w->to]?2:0)));}return 1;}
int cs_trace_gate_flags(const CsSim*s,int root,int gate){if(!s||root<0||root>=s->gate_count||gate<0||gate>=s->gate_count)return 0;uint8_t u[CS_MAX_GATES]={0},d[CS_MAX_GATES]={0};cs_trace_walk(s,root,u,d);return (u[gate]?1:0)|(d[gate]?2:0)|(gate==root?4:0);}
int cs_trace_wire_flags(const CsSim*s,int root,int wire){if(!s||root<0||root>=s->gate_count||wire<0||wire>=s->wire_count)return 0;const CsWire*w=&s->wires[wire];if(w->from<0||w->from>=s->gate_count||w->to<0||w->to>=s->gate_count)return 0;uint8_t u[CS_MAX_GATES]={0},d[CS_MAX_GATES]={0};cs_trace_walk(s,root,u,d);return (wire>=0&&u[w->to]&&(u[w->from]||w->to==root)?1:0)|(d[w->from]&&(d[w->to]||w->from==root)?2:0);}

int cs_duplicate_custom_chip_instance(CsSim*s,int iid,int x,int y,const char*name,int*output_ids,int output_capacity){
 if(!s||iid<0||iid>=s->instance_count||!output_ids||output_capacity<=0)return 0;
 CsSimWorkspace def;
 if(!def)return 0;
 CsChipBuildWorkspace scratch;
 if(!scratch)return 0;
 int*inputs=scratch.get()->child_inputs;
 int*old_outputs=scratch.get()->child_old_outputs;
 int n=cs_copy_custom_chip_definition(s,iid,def.get(),inputs,CS_MAX_GATES,old_outputs,CS_MAX_GATES);
 if(n<=0)return 0;
 return cs_add_custom_chip(s,def.get(),x,y,name,inputs,s->instances[iid].input_count,output_ids,output_capacity);
}

/* Materialize an instance's shared immutable template into a normal editable
   CsSim. The caller edits this private copy; no shared template is mutated. */
int cs_copy_custom_chip_definition(const CsSim*s,int iid,CsSim*out,int*input_sources,int input_capacity,int*output_ids,int output_capacity){
 if(!s||!out||iid<0||iid>=s->instance_count)return 0;
 const CsInstance*in=&s->instances[iid];
 if(!in->active||in->template_id<0||in->template_id>=s->template_count)return 0;
 if(in->input_count>input_capacity||in->output_count>output_capacity||
    (in->input_count&&!input_sources)||(in->output_count&&!output_ids))return 0;
 const CsTemplate*t=&s->templates[in->template_id];
 CsSimWorkspace tmp;
 if(!tmp)return 0;
 cs_init(tmp.get());
 int outputs=0;
 for(int i=0;i<t->gate_count;i++){
  const CsTemplateGate*g=&s->template_gates[t->gate_offset+i];
  int id=cs_add_gate(tmp.get(),(CsGateType)g->type,0,i*20,g->type==CS_INPUT?"INPUT":g->type==CS_OUTPUT?"OUTPUT":"GATE");
  if(id!=i)return 0;
  tmp->gates[i].in_a=g->in_a;tmp->gates[i].in_b=g->in_b;
  if(g->type==CS_OUTPUT){output_ids[outputs]=s->bindings[in->binding_offset+in->input_count+outputs].gate;outputs++;}
 }
 for(int i=0;i<in->input_count;i++)input_sources[i]=s->bindings[in->binding_offset+i].gate;
 if(outputs!=in->output_count)return 0;
 *out=*tmp.get();return tmp->gate_count;
}
static void compact_templates(CsSim*s);

/* Copy-on-write replacement: the edited instance keeps its visible output
   proxy IDs, names, positions, wires and debugger references. */
int cs_update_custom_chip_instance(CsSim*s,int iid,const CsSim*def){
 if(!s||!def||iid<0||iid>=s->instance_count||s==def)return 0;
 CsInstance*in=&s->instances[iid];if(!in->active)return 0;
 int ni=0,no=0;
 if(!validate_template(def,&ni,&no)||ni!=in->input_count||no!=in->output_count)return 0;
 int tid=-1;uint32_t hash=template_hash(def);
 for(int i=0;i<s->template_count;i++)if(s->templates[i].hash==hash){int equal=template_equal(s,def,&s->templates[i]);if(equal<0)return 0;if(equal){tid=i;break;}}
 if(tid<0){
  if(s->template_count>=CS_MAX_TEMPLATES||s->template_gate_count+def->gate_count>CS_MAX_TEMPLATE_GATES)return 0;
  tid=s->template_count++;CsTemplate*t=&s->templates[tid];t->gate_offset=(uint16_t)s->template_gate_count;t->gate_count=(uint16_t)def->gate_count;t->hash=hash;
  for(int i=0;i<def->gate_count;i++){CsTemplateGate*g=&s->template_gates[s->template_gate_count++];g->type=def->gates[i].type;g->in_a=(int16_t)def->gates[i].in_a;g->in_b=(int16_t)def->gates[i].in_b;}
 }
 in->template_id=(int16_t)tid;
 /* Canonicalize storage after switching: if the old definition has no other
    users, reclaim it; all active instances are remapped to compact IDs. */
 compact_templates(s);
 in=&s->instances[iid];
 s->history_head=s->history_count=0;s->stop_reason=0;s->stop_gate=-1;
 for(int i=0;i<in->output_count;i++){int id=s->bindings[in->binding_offset+in->input_count+i].gate;if(id>=0&&id<s->gate_count)s->gates[id].value=0;}
 return 1;
}

static int group_is_descendant(const CsSim*s,int child,int ancestor){
 int guard=0;
 while(child>=0&&child<s->group_count&&guard++<CS_MAX_GROUPS){
  if(child==ancestor)return 1;
  if(!s->groups[child].active)return 0;
  child=s->groups[child].parent;
 }
 return 0;
}
int cs_create_group(CsSim*s,const int*ids,int count,const char*name){
 if(!s||!ids||count<1||count>CS_MAX_GATES||s->group_count>=CS_MAX_GROUPS)return -1;
 int parent=-2;
 for(int n=0;n<count;n++){
  int id=ids[n];if(id<0||id>=s->gate_count)return -1;
  for(int q=0;q<n;q++)if(ids[q]==id)return -1;
  if(parent==-2)parent=s->gates[id].group;
  else if(s->gates[id].group!=parent)return -1;
 }
 if(parent>=0&&(parent>=s->group_count||!s->groups[parent].active))return -1;
 int id=-1;for(int i=0;i<s->group_count;i++)if(!s->groups[i].active){id=i;break;}if(id<0){if(s->group_count>=CS_MAX_GROUPS)return -1;id=s->group_count++;}CsGroup*g=&s->groups[id];memset(g,0,sizeof(*g));g->active=1;g->parent=parent;
 if(name&&name[0])strncpy(g->name,name,CS_NAME-1);else strncpy(g->name,"CHIP",CS_NAME-1);
 for(int n=0;n<count;n++)s->gates[ids[n]].group=id;
 return id;
}
int cs_ungroup(CsSim*s,int id){
 if(!s||id<0||id>=s->group_count||!s->groups[id].active)return 0;
 int parent=s->groups[id].parent;
 for(int i=0;i<s->gate_count;i++)if(s->gates[i].group==id)s->gates[i].group=parent;
 for(int i=0;i<s->group_count;i++)if(s->groups[i].active&&s->groups[i].parent==id)s->groups[i].parent=parent;
 s->groups[id].active=0;s->groups[id].parent=-1;return 1;
}
int cs_gate_group(const CsSim*s,int gate){return s&&gate>=0&&gate<s->gate_count?s->gates[gate].group:-1;}
int cs_group_count(const CsSim*s){return s?s->group_count:0;}
int cs_group_active(const CsSim*s,int id){return s&&id>=0&&id<s->group_count?s->groups[id].active:0;}
int cs_group_parent(const CsSim*s,int id){return s&&id>=0&&id<s->group_count&&s->groups[id].active?s->groups[id].parent:-1;}
const char*cs_group_name(const CsSim*s,int id){return s&&id>=0&&id<s->group_count&&s->groups[id].active?s->groups[id].name:"";}
int cs_group_bounds(const CsSim*s,int id,int*l,int*t,int*r,int*b){
 if(!s||id<0||id>=s->group_count||!s->groups[id].active||!l||!t||!r||!b)return 0;
 int found=0;
 for(int i=0;i<s->gate_count;i++)if(group_is_descendant(s,s->gates[i].group,id)){
  const CsGate*g=&s->gates[i];
  if(!found){*l=g->x-42;*t=g->y-28;*r=g->x+42;*b=g->y+28;found=1;}
  else{if(g->x-42<*l)*l=g->x-42;if(g->y-28<*t)*t=g->y-28;if(g->x+42>*r)*r=g->x+42;if(g->y+28>*b)*b=g->y+28;}
 }
 return found;
}

void cs_init(CsSim*s){if(!s)return;memset(s,0,sizeof(*s));s->optimization_level=CS_OPTIMIZE_MINIMAL;for(int i=0;i<CS_MAX_GATES;i++){s->gates[i].in_a=-1;s->gates[i].in_b=-1;s->gates[i].group=-1;s->gates[i].instance=-1;s->gates[i].pin=-1;s->gates[i].enabled=1;}for(int i=0;i<CS_MAX_GROUPS;i++)s->groups[i].parent=-1;}
void cs_set_optimization_level(CsSim*s,int level){if(!s)return;if(level<0||level>CS_OPTIMIZE_ADVANCED)level=CS_OPTIMIZE_MINIMAL;if(s->optimization_level!=level){s->optimization_level=level;s->fusion_dirty=1;s->execution_plan_count=0;}}
int cs_optimization_level(const CsSim*s){return s?s->optimization_level:0;}
void cs_set_profiling(CsSim*s,int enabled){if(s)s->profile_enabled=enabled?1:0;}
void cs_profile_reset(CsSim*s){if(s)memset(&s->profile,0,sizeof(s->profile));}
int cs_profile_get(const CsSim*s,CsProfile*out){if(!s||!out)return 0;*out=s->profile;return 1;}
static void compile_fusion(CsSim*);
static void compile_execution_plan(CsSim*);
int cs_optimizer_report(CsSim*s,char*out,int capacity){
 if(!s||!out||capacity<=0)return -1;
 int used=0;out[0]=0;
 if(s->optimization_level!=CS_OPTIMIZE_ADVANCED)
  return snprintf(out,(size_t)capacity,"Optimizer analysis\nLevel: Minimal\nAdvanced graph analysis is inactive. Select Advanced to inspect graph rewrites.");
 if(s->fusion_dirty||s->execution_plan_count==0){compile_fusion(s);compile_execution_plan(s);}
 int alias=0,zero=0,invert=0,one=0;
 for(int i=0;i<s->gate_count;i++){if(s->optimized_kind[i]==1)alias++;else if(s->optimized_kind[i]==2)zero++;else if(s->optimized_kind[i]==3)invert++;else if(s->optimized_kind[i]==4)one++;}
 used=snprintf(out,(size_t)capacity,"Optimizer analysis\nLevel: Advanced\nGates: %d | Plan entries: %u\nTransformed: %d\nAliases / coalesced: %d\nConstant zero: %d\nInverted source: %d\nConstant one: %d\n\n",s->gate_count,(unsigned)s->execution_plan_count,alias+zero+invert+one,alias,zero,invert,one);
 if(used<0)return 0;
 for(int i=0;i<s->gate_count;i++)if(s->optimized_kind[i]){
  const char*k=s->optimized_kind[i]==1?"alias / equivalent logic":s->optimized_kind[i]==2?"constant 0":s->optimized_kind[i]==3?"inverted source":"constant 1";
  int n;
  if(s->optimized_kind[i]==1)n=snprintf(out+(used<capacity?used:capacity-1),(size_t)(used<capacity?capacity-used:1),"Gate %d (%s): %s -> gate %d\n",i,s->gates[i].name,k,(int)s->optimized_alias[i]);
  else if(s->optimized_kind[i]==3)n=snprintf(out+(used<capacity?used:capacity-1),(size_t)(used<capacity?capacity-used:1),"Gate %d (%s): %s of gate %d\n",i,s->gates[i].name,k,(int)s->optimized_source[i]);
  else n=snprintf(out+(used<capacity?used:capacity-1),(size_t)(used<capacity?capacity-used:1),"Gate %d (%s): %s\n",i,s->gates[i].name,k);
  if(n>0)used+=n;
 }
 {int n=snprintf(out+(used<capacity?used:capacity-1),(size_t)(used<capacity?capacity-used:1),"\nNot implemented: dead-gate pruning, unreachable-output removal, stateful-node merging, nested-template optimization and SAT equivalence. This report never deletes editor gates.");if(n>0)used+=n;}
 if(used>=capacity)out[capacity-1]=0;
 return used;
}
int cs_run_ticks(CsSim*s,unsigned int count){if(!s)return 0;for(unsigned int i=0;i<count;i++)if(!cs_step(s))return 0;return 1;}
int cs_add_gate(CsSim*s,CsGateType t,int x,int y,const char*n){if(!s||s->gate_count>=CS_MAX_GATES||t<CS_INPUT||t>CS_CUSTOM||x<-32768||x>32767||y<-32768||y>32767)return -1;if(!cs_layout_find_position(s,&x,&y))return -1;int id=s->gate_count++;CsGate*g=&s->gates[id];memset(g,0,sizeof(*g));g->type=t;g->x=x;g->y=y;g->in_a=g->in_b=-1;g->group=-1;g->instance=-1;g->pin=-1;g->enabled=1;s->fusion_dirty=1;if(n){strncpy(g->name,n,CS_NAME-1);g->name[CS_NAME-1]=0;}return id;}

/* Deterministic orthogonal A* routing on the shared 12-unit grid. */
extern "C" int cs_wire_route(const CsRenderSnapshot*snap,int wire_index,CsWireRoute*out){
 if(!snap||!out||wire_index<0||wire_index>=snap->wire_count)return 0;
 out->count=0;const CsWire&w=snap->wires[wire_index];
 if(w.from<0||w.from>=snap->gate_count||w.to<0||w.to>=snap->gate_count||w.from==w.to)return 0;
 const CsGate&src=snap->gates[w.from];const CsGate&dst=snap->gates[w.to];
 int sy=src.y,ey=dst.y;
 int two=dst.type==CS_AND||dst.type==CS_OR||dst.type==CS_XOR||dst.type==CS_NAND||dst.type==CS_NOR||dst.type==CS_CUSTOM;
 if(two)ey+=(w.input==0?-12:12);
 int sx=src.x+18,ex=dst.x-18;
 int ax=(int)lround(sx/12.0)*12,ay=(int)lround(sy/12.0)*12;
 int bx=(int)lround(ex/12.0)*12,by=(int)lround(ey/12.0)*12;
 int minx=std::min(ax,bx),maxx=std::max(ax,bx),miny=std::min(ay,by),maxy=std::max(ay,by);
 for(int i=0;i<snap->gate_count;i++){minx=std::min(minx,(int)snap->gates[i].x-48);maxx=std::max(maxx,(int)snap->gates[i].x+48);miny=std::min(miny,(int)snap->gates[i].y-36);maxy=std::max(maxy,(int)snap->gates[i].y+36);}
 int gx0=(int)floor(minx/12.0)-2,gy0=(int)floor(miny/12.0)-2,gx1=(int)ceil(maxx/12.0)+2,gy1=(int)ceil(maxy/12.0)+2;
 if(gx1-gx0>512){int mid=(ax+bx)/24;gx0=mid-256;gx1=mid+256;}
 if(gy1-gy0>512){int mid=(ay+by)/24;gy0=mid-256;gy1=mid+256;}
 int width=gx1-gx0+1,height=gy1-gy0+1;if(width<2||height<2||width*height>512*512)return 0;
 int startx=ax/12-gx0,starty=ay/12-gy0,goalx=bx/12-gx0,goaly=by/12-gy0;
 if(startx<0||startx>=width||goalx<0||goalx>=width||starty<0||starty>=height||goaly<0||goaly>=height)return 0;
 int cells=width*height,states=cells*4,inf=std::numeric_limits<int>::max()/4;
 std::vector<int>cost(states,inf),parent(states,-1);std::vector<uint8_t>closed(states,0),blocked(cells,0);
 for(int i=0;i<snap->gate_count;i++){if(i==w.from||i==w.to)continue;const CsGate&g=snap->gates[i];
  int l=(int)floor((g.x-18)/12.0)+1-gx0,r=(int)ceil((g.x+18)/12.0)-1-gx0;
  int top=(int)floor((g.y-6)/12.0)+1-gy0,bottom=(int)ceil((g.y+6)/12.0)-1-gy0;
  for(int y=std::max(0,top);y<=std::min(height-1,bottom);y++)for(int x=std::max(0,l);x<=std::min(width-1,r);x++)blocked[y*width+x]=1;
 }
 int start=starty*width+startx,goal=goaly*width+goalx;blocked[start]=blocked[goal]=0;
 struct Item{int f,g,state;bool operator<(const Item&o)const{return f>o.f;}};
 std::priority_queue<Item>open;
 for(int d=0;d<4;d++){int s=start*4+d;cost[s]=0;open.push({(abs(goalx-startx)+abs(goaly-starty))*10,0,s});}
 const int dx[4]={1,0,-1,0},dy[4]={0,1,0,-1};int finish=-1;
 while(!open.empty()){
  Item cur=open.top();open.pop();if(closed[cur.state]||cur.g!=cost[cur.state])continue;closed[cur.state]=1;
  int cell=cur.state/4,dir=cur.state%4,x=cell%width,y=cell/width;if(cell==goal){finish=cur.state;break;}
  for(int nd=0;nd<4;nd++){int nx=x+dx[nd],ny=y+dy[nd];if(nx<0||nx>=width||ny<0||ny>=height)continue;int nc=ny*width+nx;if(blocked[nc])continue;
   int ns=nc*4+nd,ng=cur.g+10+(nd==dir?0:5);if(ng>=cost[ns])continue;
   cost[ns]=ng;parent[ns]=cur.state;open.push({ng+(abs(goalx-nx)+abs(goaly-ny))*10,ng,ns});
  }
 }
 if(finish<0)return 0;
 std::vector<int>rev;for(int s=finish;s>=0;s=parent[s]){rev.push_back(s/4);if(s/4==start)break;}
 if(rev.empty()||rev.back()!=start)return 0;std::reverse(rev.begin(),rev.end());
 struct P{int x,y;};std::vector<P>path;path.push_back({sx,sy});
 for(size_t i=0;i<rev.size();i++){int cell=rev[i];P p={(cell%width+gx0)*12,(cell/width+gy0)*12};if(path.back().x!=p.x||path.back().y!=p.y)path.push_back(p);}
 path.push_back({ex,ey});
 std::vector<P>compact;for(size_t i=0;i<path.size();i++){P p=path[i];if(!compact.empty()&&compact.back().x==p.x&&compact.back().y==p.y)continue;
  if(compact.size()>=2){P a=compact[compact.size()-2],b=compact.back();if((b.x-a.x)*(p.y-b.y)==(b.y-a.y)*(p.x-b.x))compact.pop_back();}
  compact.push_back(p);
 }
 if(compact.size()>CS_MAX_WIRE_ROUTE_POINTS)return 0;
 out->count=(int)compact.size();for(int i=0;i<out->count;i++){out->points[i].x=(int16_t)compact[i].x;out->points[i].y=(int16_t)compact[i].y;}return 1;
}

int cs_connect(CsSim*s,int f,int t,int p){
 if(!s||f<0||t<0||f>=s->gate_count||t>=s->gate_count||f==t||(p!=0&&p!=1))return 0;
 /* A destination pin has exactly one live link. Reconnecting it replaces the
    old edge; an identical edge is a no-op rather than a duplicate wire. */
 for(int i=0;i<s->wire_count;){
  CsWire*w=&s->wires[i];
  if(w->to==t&&w->input==p){
   if(w->from==f){if(p==0)s->gates[t].in_a=(int16_t)f;else s->gates[t].in_b=(int16_t)f;return 1;}
   for(int j=i+1;j<s->wire_count;j++)s->wires[j-1]=s->wires[j];
   s->wire_count--;continue;
  }
  i++;
 }
 if(s->wire_count>=CS_MAX_WIRES)return 0;
 if(p==0)s->gates[t].in_a=f;else s->gates[t].in_b=f;
 CsWire*w=&s->wires[s->wire_count++];w->from=f;w->to=t;w->input=(int8_t)p;s->fusion_dirty=1;return 1;
}
int cs_disconnect(CsSim*s,int t,int p){
 if(!s||t<0||t>=s->gate_count||(p!=0&&p!=1))return 0;
 int16_t* source=p==0?&s->gates[t].in_a:&s->gates[t].in_b;
 if(*source<0)return 0;
 *source=-1;
 for(int i=0;i<s->wire_count;){
  if(s->wires[i].to==t&&s->wires[i].input==p){
   for(int j=i+1;j<s->wire_count;j++)s->wires[j-1]=s->wires[j];
   s->wire_count--;
  }else i++;
 }
 s->fusion_dirty=1;
 return 1;
}
int cs_set_input(CsSim*s,int g,int v){if(!s||g<0||g>=s->gate_count||s->gates[g].type!=CS_INPUT)return 0;s->gates[g].value=bit(v);return 1;}
int cs_set_input_mode(CsSim*s,int g,int mode){if(!s||g<0||g>=s->gate_count||s->gates[g].type!=CS_INPUT||(mode!=CS_INPUT_TOGGLE&&mode!=CS_INPUT_PULSE))return 0;s->gates[g].input_mode=(uint8_t)mode;if(mode==CS_INPUT_TOGGLE)s->gates[g].value=0;return 1;}
int cs_input_mode(const CsSim*s,int g){return s&&g>=0&&g<s->gate_count&&s->gates[g].type==CS_INPUT?s->gates[g].input_mode:-1;}
int cs_activate_input(CsSim*s,int g){if(!s||g<0||g>=s->gate_count||s->gates[g].type!=CS_INPUT)return 0;CsGate*input=&s->gates[g];if(input->input_mode==CS_INPUT_PULSE)input->value=1;else input->value=(uint8_t)!input->value;return 1;}
int cs_move_gates(CsSim*s,const int*ids,const int*xs,const int*ys,int count){
 if(!s||!ids||!xs||!ys||count<1||count>CS_MAX_GATES)return 0;
 uint8_t moving[CS_MAX_GATES]={0};int nx[CS_MAX_GATES],ny[CS_MAX_GATES];
 for(int i=0;i<count;i++){
  int id=ids[i];if(id<0||id>=s->gate_count||moving[id]||xs[i]<-32768||xs[i]>32767||ys[i]<-32768||ys[i]>32767)return 0;
  moving[id]=1;nx[i]=cs_snap_node_coordinate(xs[i]);ny[i]=cs_snap_node_coordinate(ys[i]);
 }
 for(int i=0;i<count;i++){
  for(int j=0;j<s->gate_count;j++)if(!moving[j]&&cs_layout_overlap(nx[i],ny[i],s->gates[j].x,s->gates[j].y))return 0;
  for(int j=0;j<i;j++)if(cs_layout_overlap(nx[i],ny[i],nx[j],ny[j]))return 0;
 }
 for(int i=0;i<count;i++){s->gates[ids[i]].x=(int16_t)nx[i];s->gates[ids[i]].y=(int16_t)ny[i];}
 return 1;
}
int cs_move_gate(CsSim*s,int g,int x,int y){return cs_move_gates(s,&g,&x,&y,1);}
static int remove_gate_raw(CsSim*s,int id){
 if(!s||id<0||id>=s->gate_count)return 0;
 for(int i=0;i<s->wire_count;){
  CsWire*w=&s->wires[i];
  if(w->from==id||w->to==id){for(int j=i+1;j<s->wire_count;j++)s->wires[j-1]=s->wires[j];s->wire_count--;continue;}
  if(w->from>id)w->from--;
  if(w->to>id)w->to--;
  i++;
 }
 for(int i=id+1;i<s->gate_count;i++){
  s->gates[i-1]=s->gates[i];
  s->breakpoints[i-1]=s->breakpoints[i];s->watchpoints[i-1]=s->watchpoints[i];s->watch_values[i-1]=s->watch_values[i];
 }
 s->gate_count--;
 for(int ii=0;ii<s->instance_count;ii++)if(s->instances[ii].active){
  CsInstance*in=&s->instances[ii];
  for(int q=0;q<in->input_count;q++){CsBinding*b=&s->bindings[in->binding_offset+q];if(b->gate==id)b->gate=-1;else if(b->gate>id)b->gate--;}
  for(int q=0;q<in->output_count;q++){CsBinding*b=&s->bindings[in->binding_offset+in->input_count+q];if(b->gate==id)b->gate=-1;else if(b->gate>id)b->gate--;}
 }
 for(int i=0;i<s->gate_count;i++){
  if(s->gates[i].in_a==id)s->gates[i].in_a=-1;else if(s->gates[i].in_a>id)s->gates[i].in_a--;
  if(s->gates[i].in_b==id)s->gates[i].in_b=-1;else if(s->gates[i].in_b>id)s->gates[i].in_b--;
 }
 s->history_head=s->history_count=0;s->stop_reason=0;s->stop_gate=-1;s->fusion_dirty=1;return 1;
}
static void compact_bindings(CsSim*s){
 int out=0;
 for(int i=0;i<s->instance_count;i++)if(s->instances[i].active){
  CsInstance*in=&s->instances[i];int old=in->binding_offset,n=in->input_count+in->output_count;in->binding_offset=(uint16_t)out;
  for(int j=0;j<n;j++)s->bindings[out++]=s->bindings[old+j];
 }
 s->binding_count=out;
}
static void compact_templates(CsSim*s){
 int map[CS_MAX_TEMPLATES];for(int i=0;i<CS_MAX_TEMPLATES;i++)map[i]=-1;
 int tc=0,gc=0;
 /* Compact forward in-place: destination ranges never overtake their source
    ranges, so memmove is safe and no large temporary/PSP stack buffer or
    allocation-failure path is needed. */
 for(int old=0;old<s->template_count;old++){
  int used=0;for(int i=0;i<s->instance_count;i++)if(s->instances[i].active&&s->instances[i].template_id==old){used=1;break;}
  if(!used)continue;
  CsTemplate t=s->templates[old];
  if(t.gate_offset>s->template_gate_count||t.gate_count>s->template_gate_count-t.gate_offset)continue;
  s->templates[tc]=t;s->templates[tc].gate_offset=(uint16_t)gc;map[old]=tc;
  memmove(&s->template_gates[gc],&s->template_gates[t.gate_offset],(size_t)t.gate_count*sizeof(CsTemplateGate));
  gc+=t.gate_count;tc++;
 }
 for(int i=0;i<s->instance_count;i++)if(s->instances[i].active){
  int old=s->instances[i].template_id;
  if(old>=0&&old<CS_MAX_TEMPLATES&&map[old]>=0)s->instances[i].template_id=(int16_t)map[old];
 }
 s->template_count=tc;s->template_gate_count=gc;
}
int cs_remove_gate(CsSim*s,int id){
 if(!s||id<0||id>=s->gate_count)return 0;
 int instance=s->gates[id].instance,removed=0;
 if(instance>=0&&instance<s->instance_count&&s->instances[instance].active){
  for(int i=s->gate_count-1;i>=0;i--)if(s->gates[i].instance==instance){remove_gate_raw(s,i);removed++;}
  memset(&s->instances[instance],0,sizeof(s->instances[instance]));s->instances[instance].template_id=-1;s->instances[instance].binding_offset=0;s->instances[instance].input_count=0;s->instances[instance].output_count=0;compact_bindings(s);compact_templates(s);return removed>0;
 }
 return remove_gate_raw(s,id);
}
static int src(const CsSim*s,int id){return id>=0&&id<s->gate_count?s->gates[id].value:0;}
static int eval_value(int type,int a,int b,int old){
 switch(type){case CS_OUTPUT:return a;case CS_AND:return a&b;case CS_OR:return a|b;case CS_XOR:return a^b;case CS_NOT:return !a;case CS_NAND:return !(a&b);case CS_NOR:return !(a|b);case CS_CLOCK:return !old;default:return old;}
}
static void eval_instance(CsSim*s,int iid){
 if(s->profile_enabled)s->profile.instance_executions++;
 if(iid<0||iid>=s->instance_count)return;
 CsInstance*in=&s->instances[iid];if(!in->active||in->template_id<0||in->template_id>=s->template_count)return;
 CsTemplate*t=&s->templates[in->template_id];uint8_t*values=s->template_eval_values;memset(values,0,t->gate_count);int input_pin=0;
 for(int i=0;i<t->gate_count;i++){
  CsTemplateGate*g=&s->template_gates[t->gate_offset+i];
  if(s->profile_enabled)s->profile.gates_evaluated++;
  if(g->type==CS_INPUT){int id=s->bindings[in->binding_offset+input_pin++].gate;values[i]=(uint8_t)src(s,id);}
  else {int a=values[g->in_a],b=g->in_b>=0?values[g->in_b]:0;values[i]=(uint8_t)eval_value(g->type,a,b,0);if(g->type!=CS_OUTPUT&&s->profile_enabled)s->profile.logic_operations++;}
 }
 int out=0;
 for(int i=0;i<t->gate_count;i++)if(s->template_gates[t->gate_offset+i].type==CS_OUTPUT){
  int id=s->bindings[in->binding_offset+in->input_count+out].gate;
  if(id>=0&&id<s->gate_count)s->gates[id].value=values[i];
  out++;
 }
}
/* Compile safe combinational pairs once per graph change. */
static void compile_fusion(CsSim*s){
 /* Normalize serialized/legacy link lists and remove stale or duplicate
    records before deriving fan-out. The gate pin fields are authoritative. */
 for(int i=0;i<s->wire_count;){
  CsWire*w=&s->wires[i];int live=w->to>=0&&w->to<s->gate_count&&w->from>=0&&w->from<s->gate_count&&
   ((w->input==0&&s->gates[w->to].in_a==w->from)||(w->input==1&&s->gates[w->to].in_b==w->from));
  int duplicate=0;for(int j=0;j<i&&!duplicate;j++)if(s->wires[j].from==w->from&&s->wires[j].to==w->to&&s->wires[j].input==w->input)duplicate=1;
  if(!live||duplicate){if(s->profile_enabled)s->profile.links_deduplicated++;for(int j=i+1;j<s->wire_count;j++)s->wires[j-1]=s->wires[j];s->wire_count--;continue;}i++;
 }
 /* Reuse compile-time arrays already owned by CsSim rather than placing
    two 256-entry integer tables on the PSP stack. optimized_source is
    scratch here and is reset by compile_execution_plan immediately after. */
 memset(s->fused_consumer,0,sizeof(s->fused_consumer));
 memset(s->optimized_source,0xff,sizeof(s->optimized_source));
 memset(s->fusion_skip,0,sizeof(s->fusion_skip));
 for(int i=0;i<s->wire_count;i++){int from=s->wires[i].from;if(from>=0&&from<s->gate_count){s->fused_consumer[from]++;s->optimized_source[from]=s->wires[i].to;}}
 for(int i=0;i<s->gate_count;i++){
  CsGate*g=&s->gates[i];
  /* fused_consumer is an execution target, not a fan-out count. Clear it
     for every ordinary gate so eval_gate cannot mistake a wire count for
     a gate index and write an inverted value into an unrelated input. */
  int consumers=s->fused_consumer[i],n=s->optimized_source[i];
  s->fused_consumer[i]=-1;
  if((g->type!=CS_AND&&g->type!=CS_NAND&&g->type!=CS_OR&&g->type!=CS_NOR)||!g->enabled||consumers!=1)continue;
  if(n<=i||n>=s->gate_count)continue;
  CsGate*next=&s->gates[n];
  if(next->type==CS_NOT&&next->enabled&&next->in_a==i&&next->in_b==-1&&g->in_a>=0&&g->in_a<i&&(g->in_b<0||g->in_b<i)){
   s->fused_consumer[i]=(int16_t)n;s->fusion_skip[n>>3]|=(uint8_t)(1u<<(n&7));
  }
 }
 s->fusion_dirty=0;
}
/* Redpiler-inspired conservative compile pass. Kind 0 = normal,
   1 = copy an equivalent/identity node, 2 = constant zero. */
static int optimized_root(const CsSim*s,int id){int guard=0;while(id>=0&&id<s->gate_count&&s->optimized_alias[id]>=0&&guard++<CS_MAX_GATES)id=s->optimized_alias[id];return id;}
static int pure_gate(int t){return t==CS_AND||t==CS_OR||t==CS_XOR||t==CS_NOT||t==CS_NAND||t==CS_NOR;}
static void compile_execution_plan(CsSim*s){
 s->execution_plan_count=0;
 for(int i=0;i<CS_MAX_GATES;i++){s->optimized_alias[i]=-1;s->optimized_source[i]=-1;s->optimized_kind[i]=0;}
 for(int i=0;i<s->gate_count;i++){
  CsGate*g=&s->gates[i];if(!g->enabled||(s->fusion_skip[i>>3]&(uint8_t)(1u<<(i&7))))continue;
  s->execution_plan[s->execution_plan_count++]=(uint8_t)i;if(!pure_gate(g->type))continue;
  int a=g->in_a,b=g->in_b;if(a>=0&&a<i)a=optimized_root(s,a);if(b>=0&&b<i)b=optimized_root(s,b);
  if((g->type==CS_AND||g->type==CS_OR||g->type==CS_XOR||g->type==CS_NAND||g->type==CS_NOR)&&a>b){int q=a;a=b;b=q;}
  int ak=(a>=0&&a<i)?s->optimized_kind[a]:0,bk=(b>=0&&b<i)?s->optimized_kind[b]:0;
  if(g->type==CS_NOT&&ak==2){s->optimized_kind[i]=4;continue;}
  if(g->type==CS_NOT&&ak==4){s->optimized_kind[i]=2;continue;}
  if(g->type==CS_NOT&&a>=0&&a<i&&s->gates[a].type==CS_NOT&&s->optimized_source[a]>=0){s->optimized_kind[i]=1;s->optimized_alias[i]=s->optimized_source[a];continue;}
  if(g->type==CS_AND){
   if(ak==2||bk==2){s->optimized_kind[i]=2;continue;}
   if(ak==4){s->optimized_kind[i]=1;s->optimized_alias[i]=(int16_t)b;continue;}
   if(bk==4){s->optimized_kind[i]=1;s->optimized_alias[i]=(int16_t)a;continue;}
   if(a>=0&&a==b){s->optimized_kind[i]=1;s->optimized_alias[i]=(int16_t)a;continue;}
  }
  if(g->type==CS_OR){
   if(ak==4||bk==4){s->optimized_kind[i]=4;continue;}
   if(ak==2){s->optimized_kind[i]=1;s->optimized_alias[i]=(int16_t)b;continue;}
   if(bk==2){s->optimized_kind[i]=1;s->optimized_alias[i]=(int16_t)a;continue;}
   if(a>=0&&a==b){s->optimized_kind[i]=1;s->optimized_alias[i]=(int16_t)a;continue;}
  }
  if(g->type==CS_XOR){
   if(ak==2&&bk==2){s->optimized_kind[i]=2;continue;}
   if(ak==4&&bk==4){s->optimized_kind[i]=2;continue;}
   if(ak==2){s->optimized_kind[i]=1;s->optimized_alias[i]=(int16_t)b;continue;}
   if(bk==2){s->optimized_kind[i]=1;s->optimized_alias[i]=(int16_t)a;continue;}
   if(ak==4||bk==4){s->optimized_kind[i]=3;s->optimized_source[i]=(int16_t)(ak==4?b:a);continue;}
   if(a>=0&&a==b){s->optimized_kind[i]=2;continue;}
  }
  if(g->type==CS_NAND||g->type==CS_NOR){
   if(g->type==CS_NAND&&(ak==2||bk==2)){s->optimized_kind[i]=4;continue;}
   if(g->type==CS_NOR&&(ak==4||bk==4)){s->optimized_kind[i]=2;continue;}
   if((g->type==CS_NAND&&(ak==4||bk==4))||(g->type==CS_NOR&&(ak==2||bk==2))){s->optimized_kind[i]=3;s->optimized_source[i]=(int16_t)(ak==2||ak==4?b:a);continue;}
   if(a>=0&&a==b){s->optimized_kind[i]=3;s->optimized_source[i]=(int16_t)a;continue;}
  }
  s->optimized_source[i]=(int16_t)a;
  if(a<0||a>=i||(g->type!=CS_NOT&&(b<0||b>=i)))continue;
  for(int j=0;j<i;j++){
   CsGate*q=&s->gates[j];if(!q->enabled||q->type!=g->type||s->optimized_kind[j]!=0||!pure_gate(q->type))continue;
   int qa=q->in_a,qb=q->in_b;
   if(qa<0||qa>=j||(g->type!=CS_NOT&&(qb<0||qb>=j)))continue;
   qa=optimized_root(s,qa);if(g->type!=CS_NOT)qb=optimized_root(s,qb);
   if((q->type==CS_AND||q->type==CS_OR||q->type==CS_XOR||q->type==CS_NAND||q->type==CS_NOR)&&qa>qb){int z=qa;qa=qb;qb=z;}
   if(qa==a&&(g->type==CS_NOT||qb==b)){s->optimized_kind[i]=1;s->optimized_alias[i]=(int16_t)j;break;}
  }
 }
 if(s->profile_enabled){
  s->profile.plan_rebuilds++;
  for(int i=0;i<s->gate_count;i++)if(s->optimized_kind[i]){
   s->profile.optimized_nodes++;
   if(s->optimized_kind[i]==1)s->profile.coalesced_nodes++;
   if(s->optimized_kind[i]==2||s->optimized_kind[i]==4)s->profile.constant_folds++;
  }
 }
}
static void eval_gate(CsSim*s,int i){
 CsGate*g=&s->gates[i];if(s->profile_enabled)s->profile.gates_evaluated++;
 if(g->type==CS_CUSTOM&&g->instance>=0){if(g->pin==0)eval_instance(s,g->instance);return;}
 if(s->optimization_level==CS_OPTIMIZE_ADVANCED&&s->optimized_kind[i]==1)g->value=(uint8_t)src(s,s->optimized_alias[i]);
 else if(s->optimization_level==CS_OPTIMIZE_ADVANCED&&s->optimized_kind[i]==2)g->value=0;
 else if(s->optimization_level==CS_OPTIMIZE_ADVANCED&&s->optimized_kind[i]==3)g->value=(uint8_t)!src(s,s->optimized_source[i]);
 else if(s->optimization_level==CS_OPTIMIZE_ADVANCED&&s->optimized_kind[i]==4)g->value=1;
 else {int a=src(s,g->in_a),b=src(s,g->in_b);g->value=bit(eval_value(g->type,a,b,g->value));}
 if(g->type!=CS_INPUT&&g->type!=CS_OUTPUT&&g->type!=CS_CLOCK&&g->type!=CS_CUSTOM&&s->profile_enabled&&!(s->optimization_level==CS_OPTIMIZE_ADVANCED&&s->optimized_kind[i]))s->profile.logic_operations++;
 if(s->fused_consumer[i]>=0){int n=s->fused_consumer[i];s->gates[n].value=(uint8_t)!g->value;if(s->profile_enabled)s->profile.fused_operations++;}
}
static void eval(CsSim*s){
 if(s->fusion_dirty){compile_fusion(s);if(s->optimization_level==CS_OPTIMIZE_ADVANCED)compile_execution_plan(s);}
 if(s->optimization_level==CS_OPTIMIZE_ADVANCED){for(int n=0;n<s->execution_plan_count;n++)eval_gate(s,s->execution_plan[n]);}
 else {for(int i=0;i<s->gate_count;i++)if(s->gates[i].enabled&&!(s->fusion_skip[i>>3]&(uint8_t)(1u<<(i&7))))eval_gate(s,i);}
}
int cs_set_breakpoint(CsSim*s,int g,int enabled){if(!s||g<0||g>=s->gate_count)return 0;s->breakpoints[g]=bit(enabled);return 1;}
int cs_set_watchpoint(CsSim*s,int g,int enabled,int value){if(!s||g<0||g>=s->gate_count||(value!=0&&value!=1))return 0;s->watchpoints[g]=bit(enabled);s->watch_values[g]=(unsigned char)value;return 1;}
int cs_stop_reason(const CsSim*s){return s?s->stop_reason:0;}
int cs_stop_gate(const CsSim*s){return s?s->stop_gate:-1;}
int cs_step(CsSim*s){if(!s)return 0;s->stop_reason=0;s->stop_gate=-1;unsigned char before[CS_MAX_GATES];for(int i=0;i<s->gate_count;i++)before[i]=s->gates[i].value;int k=s->history_head;s->history_ticks[k]=s->ticks;memset(s->history_values[k],0,sizeof(s->history_values[k]));for(int i=0;i<s->gate_count;i++)history_set(s->history_values[k],i,s->gates[i].value);s->history_head=(k+1)%CS_HISTORY;if(s->history_count<CS_HISTORY)s->history_count++;for(int i=0;i<s->gate_count;i++)s->gates[i].previous=s->gates[i].value;eval(s);s->ticks++;s->total_steps++;if(s->profile_enabled)s->profile.ticks++;for(int i=0;i<s->gate_count;i++){if(s->breakpoints[i]&&before[i]!=s->gates[i].value){s->stop_reason=1;s->stop_gate=i;break;}if(s->watchpoints[i]&&s->gates[i].value==s->watch_values[i]&&before[i]!=s->gates[i].value){s->stop_reason=2;s->stop_gate=i;break;}}for(int i=0;i<s->gate_count;i++)if(s->gates[i].type==CS_INPUT&&s->gates[i].input_mode==CS_INPUT_PULSE)s->gates[i].value=0;return 1;}
int cs_reverse(CsSim*s){if(!s||!s->history_count)return 0;s->stop_reason=0;s->stop_gate=-1;s->history_head=(s->history_head+CS_HISTORY-1)%CS_HISTORY;int k=s->history_head;for(int i=0;i<s->gate_count;i++)s->gates[i].value=history_get(s->history_values[k],i);s->ticks=s->history_ticks[k];s->history_count--;if(s->total_steps)s->total_steps--;return 1;}

static int wr(FILE*f,const void*p,size_t n){return fwrite(p,1,n,f)==n;}
static int rd(FILE*f,void*p,size_t n){return fread(p,1,n,f)==n;}
static int wr32(FILE*f,int32_t v){return wr(f,&v,sizeof(v));}
static int rd32(FILE*f,int32_t*v){return rd(f,v,sizeof(*v));}
/* Versioned, field-by-field format: no compiler padding or raw-struct dumps. */
int cs_save(const CsSim*s,const char*path){
 if(!s||!path||!path[0]||s->gate_count<0||s->gate_count>CS_MAX_GATES||s->wire_count<0||s->wire_count>CS_MAX_WIRES||s->group_count<0||s->group_count>CS_MAX_GROUPS||s->template_count<0||s->template_count>CS_MAX_TEMPLATES||s->template_gate_count<0||s->template_gate_count>CS_MAX_TEMPLATE_GATES||s->instance_count<0||s->instance_count>CS_MAX_INSTANCES||s->binding_count<0||s->binding_count>CS_MAX_BINDINGS)return 0;
 FILE*f=fopen(path,"wb");if(!f)return 0;const char magic[8]={'C','P','U','S','I','M','1',0};
 int ok=wr(f,magic,8)&&wr32(f,6)&&wr32(f,s->group_count)&&wr32(f,s->gate_count)&&wr32(f,s->wire_count)&&wr32(f,s->template_count)&&wr32(f,s->template_gate_count)&&wr32(f,s->instance_count)&&wr32(f,s->binding_count)&&wr(f,&s->ticks,sizeof(s->ticks))&&wr(f,&s->total_steps,sizeof(s->total_steps));
 for(int i=0;ok&&i<s->gate_count;i++){const CsGate*g=&s->gates[i];ok=wr32(f,g->type)&&wr32(f,g->x)&&wr32(f,g->y)&&wr32(f,g->in_a)&&wr32(f,g->in_b)&&wr32(f,g->group)&&wr32(f,g->instance)&&wr32(f,g->pin)&&wr(f,&g->value,1)&&wr(f,&g->previous,1)&&wr(f,&g->enabled,1)&&wr(f,&g->input_mode,1)&&wr(f,g->name,CS_NAME)&&wr(f,&s->breakpoints[i],1)&&wr(f,&s->watchpoints[i],1)&&wr(f,&s->watch_values[i],1);}
 for(int i=0;ok&&i<s->group_count;i++)ok=wr(f,&s->groups[i].active,1)&&wr32(f,s->groups[i].parent)&&wr(f,s->groups[i].name,CS_NAME);
 for(int i=0;ok&&i<s->template_count;i++){const CsTemplate*t=&s->templates[i];ok=wr32(f,t->gate_offset)&&wr32(f,t->gate_count)&&wr(f,&t->hash,sizeof(t->hash));}
 for(int i=0;ok&&i<s->template_gate_count;i++){const CsTemplateGate*g=&s->template_gates[i];ok=wr32(f,g->type)&&wr32(f,g->in_a)&&wr32(f,g->in_b);}
 for(int i=0;ok&&i<s->instance_count;i++){const CsInstance*in=&s->instances[i];ok=wr32(f,in->template_id)&&wr(f,&in->active,1)&&wr32(f,in->binding_offset)&&wr32(f,in->input_count)&&wr32(f,in->output_count);}
 for(int i=0;ok&&i<s->binding_count;i++)ok=wr32(f,s->bindings[i].gate);
 for(int i=0;ok&&i<s->wire_count;i++)ok=wr32(f,s->wires[i].from)&&wr32(f,s->wires[i].to)&&wr32(f,s->wires[i].input);
 if(fclose(f)!=0)ok=0;return ok;
}
int cs_load(CsSim*s,const char*path){
 if(!s||!path||!path[0])return 0;FILE*f=fopen(path,"rb");if(!f)return 0;CsSimWorkspace workspace;if(!workspace){fclose(f);return 0;}CsSim*tmp_ptr=workspace.get();cs_init(tmp_ptr);CsSim&tmp=*tmp_ptr;
 char magic[8],expected[8]={'C','P','U','S','I','M','1',0};int32_t version,gc,wc,groups=0,tc=0,tgc=0,ic=0,bc=0;
 int ok=rd(f,magic,8)&&memcmp(magic,expected,8)==0&&rd32(f,&version)&&(version>=1&&version<=6);
 if(ok&&version>=2)ok=rd32(f,&groups)&&groups>=0&&groups<=CS_MAX_GROUPS;
 if(ok)ok=rd32(f,&gc)&&rd32(f,&wc)&&gc>=0&&gc<=CS_MAX_GATES&&wc>=0&&wc<=CS_MAX_WIRES;
 if(ok&&version>=3)ok=rd32(f,&tc)&&rd32(f,&tgc)&&rd32(f,&ic)&&rd32(f,&bc)&&tc>=0&&tc<=CS_MAX_TEMPLATES&&tgc>=0&&tgc<=CS_MAX_TEMPLATE_GATES&&ic>=0&&ic<=CS_MAX_INSTANCES&&bc>=0&&bc<=CS_MAX_BINDINGS;
 tmp.group_count=ok?groups:0;tmp.template_count=ok?tc:0;tmp.template_gate_count=ok?tgc:0;tmp.instance_count=ok?ic:0;tmp.binding_count=ok?bc:0;
 if(ok)ok=rd(f,&tmp.ticks,sizeof(tmp.ticks))&&rd(f,&tmp.total_steps,sizeof(tmp.total_steps));
 tmp.gate_count=ok?gc:0;tmp.wire_count=ok?wc:0;
 for(int i=0;ok&&i<gc;i++){
  CsGate*g=&tmp.gates[i];int32_t type,x,y,a,b,group_id=-1,instance=-1,pin=-1;
  ok=rd32(f,&type)&&rd32(f,&x)&&rd32(f,&y)&&rd32(f,&a)&&rd32(f,&b);
  if(ok&&version>=2)ok=rd32(f,&group_id);if(ok&&version>=3)ok=rd32(f,&instance)&&rd32(f,&pin);
  if(ok)ok=rd(f,&g->value,1)&&rd(f,&g->previous,1)&&rd(f,&g->enabled,1)&&(version<6||rd(f,&g->input_mode,1))&&rd(f,g->name,CS_NAME)&&rd(f,&tmp.breakpoints[i],1)&&rd(f,&tmp.watchpoints[i],1)&&rd(f,&tmp.watch_values[i],1);
  if(ok&&(type<CS_INPUT||type>CS_CUSTOM||x<-32768||x>32767||y<-32768||y>32767||(group_id!=-1&&(group_id<0||group_id>=groups))||(a!=-1&&(a<0||a>=gc))||(b!=-1&&(b<0||b>=gc))||g->value>1||g->previous>1||g->enabled>1||g->input_mode>CS_INPUT_PULSE||type!=CS_INPUT&&g->input_mode!=CS_INPUT_TOGGLE||tmp.breakpoints[i]>1||tmp.watchpoints[i]>1||tmp.watch_values[i]>1||g->name[CS_NAME-1]!=0||instance<-1||instance>=ic||pin<-1||pin>=CS_MAX_GATES))ok=0;
  if(ok){if(version<6)g->input_mode=CS_INPUT_TOGGLE;g->type=(int8_t)type;g->x=(int16_t)x;g->y=(int16_t)y;g->in_a=(int16_t)a;g->in_b=(int16_t)b;g->group=(int8_t)group_id;g->instance=(int16_t)instance;g->pin=(int16_t)pin;}
 }
 for(int i=0;ok&&i<groups;i++){int32_t parent;ok=rd(f,&tmp.groups[i].active,1)&&rd32(f,&parent)&&rd(f,tmp.groups[i].name,CS_NAME);if(ok&&(tmp.groups[i].active>1||(parent!=-1&&(parent<0||parent>=groups||parent==i))||tmp.groups[i].name[CS_NAME-1]!=0))ok=0;if(ok)tmp.groups[i].parent=(int8_t)parent;}
 for(int i=0;ok&&i<groups;i++)if(tmp.groups[i].active){int p=tmp.groups[i].parent,guard=0;while(p>=0&&guard++<CS_MAX_GROUPS){if(p==i||!tmp.groups[p].active){ok=0;break;}p=tmp.groups[p].parent;}if(guard>=CS_MAX_GROUPS)ok=0;}
 for(int i=0;ok&&i<tc;i++){int32_t off,count;ok=rd32(f,&off)&&rd32(f,&count)&&rd(f,&tmp.templates[i].hash,sizeof(uint32_t));if(ok&&(off<0||count<=0||off>tgc||count>tgc-off))ok=0;if(ok){tmp.templates[i].gate_offset=(uint16_t)off;tmp.templates[i].gate_count=(uint16_t)count;}}
 for(int i=0;ok&&i<tgc;i++){int32_t type,a,b;ok=rd32(f,&type)&&rd32(f,&a)&&rd32(f,&b);if(ok&&(type<CS_INPUT||type>CS_NOR||(type==CS_INPUT?(a!=-1||b!=-1):(a<0||a>=i||((type==CS_AND||type==CS_OR||type==CS_XOR||type==CS_NAND||type==CS_NOR)?(b<0||b>=i):(b!=-1))))))ok=0;if(ok){tmp.template_gates[i].type=(int8_t)type;tmp.template_gates[i].in_a=(int16_t)a;tmp.template_gates[i].in_b=(int16_t)b;}}
 for(int i=0;ok&&i<ic;i++){int32_t tid,off,ni,no;ok=rd32(f,&tid)&&rd(f,&tmp.instances[i].active,1)&&rd32(f,&off)&&rd32(f,&ni)&&rd32(f,&no);if(ok&&(tmp.instances[i].active>1||(tmp.instances[i].active&&(tid<0||tid>=tc||off<0||ni<0||no<=0||off>bc||ni>bc-off||no>bc-off-ni))||(!tmp.instances[i].active&&(tid!=-1||off!=0||ni!=0||no!=0))))ok=0;if(ok){tmp.instances[i].template_id=(int16_t)tid;tmp.instances[i].binding_offset=(uint16_t)off;tmp.instances[i].input_count=(uint16_t)ni;tmp.instances[i].output_count=(uint16_t)no;}}
 for(int i=0;ok&&i<bc;i++){int32_t id;ok=rd32(f,&id);if(ok&&(id<-1||id>=gc))ok=0;if(ok)tmp.bindings[i].gate=(int16_t)id;}
 for(int i=0;ok&&i<ic;i++)if(tmp.instances[i].active){CsInstance*in=&tmp.instances[i];int outputs=0,inputs=0;CsTemplate*t=&tmp.templates[in->template_id];for(int q=0;q<t->gate_count;q++){if(tmp.template_gates[t->gate_offset+q].type==CS_OUTPUT)outputs++;if(tmp.template_gates[t->gate_offset+q].type==CS_INPUT)inputs++;}if(outputs!=in->output_count||inputs!=in->input_count)ok=0;for(int q=0;ok&&q<in->input_count;q++){int id=tmp.bindings[in->binding_offset+q].gate;if(id<0||id>=gc)ok=0;}for(int q=0;ok&&q<in->output_count;q++){int id=tmp.bindings[in->binding_offset+in->input_count+q].gate;if(id<0||id>=gc||tmp.gates[id].instance!=i||tmp.gates[id].pin!=q||tmp.gates[id].type!=CS_CUSTOM)ok=0;}}
 for(int i=0;ok&&i<gc;i++)if(tmp.gates[i].instance>=0){int id=tmp.gates[i].instance;if(id>=ic||!tmp.instances[id].active||tmp.gates[i].type!=CS_CUSTOM)ok=0;}
 for(int i=0;ok&&i<wc;i++){int32_t a,b,p;ok=rd32(f,&a)&&rd32(f,&b)&&rd32(f,&p);if(ok&&(a<0||a>=gc||b<0||b>=gc||(p!=0&&p!=1)))ok=0;if(ok){tmp.wires[i].from=(int16_t)a;tmp.wires[i].to=(int16_t)b;tmp.wires[i].input=(int8_t)p;}}
 if(fclose(f)!=0)ok=0;if(!ok)return 0;tmp.history_head=tmp.history_count=0;tmp.stop_reason=0;tmp.stop_gate=-1;tmp.fusion_dirty=1;*s=tmp;return 1;
}

/* Construct the bundled Basic Logic sample directly in simulator memory.
   No project file, working-directory lookup, or external asset is required. */
int cs_load_builtin_demo(CsSim*s){
 if(!s)return 0;
 cs_init(s);
 int a=cs_add_gate(s,CS_INPUT,40,55,"A");
 int b=cs_add_gate(s,CS_INPUT,40,125,"B");
 int c=cs_add_gate(s,CS_INPUT,40,195,"C");
 int gate=cs_add_gate(s,CS_AND,150,90,"AND");
 int combine=cs_add_gate(s,CS_OR,270,135,"OR");
 int output=cs_add_gate(s,CS_OUTPUT,390,135,"Output");
 if(a<0||b<0||c<0||gate<0||combine<0||output<0)return 0;
 /* A and B are persistent toggles. C is a dedicated one-tick pulse input. */
 cs_set_input_mode(s,c,CS_INPUT_PULSE);
 if(!cs_connect(s,a,gate,0)||!cs_connect(s,b,gate,1)||
    !cs_connect(s,gate,combine,0)||!cs_connect(s,c,combine,1)||
    !cs_connect(s,combine,output,0))return 0;
 s->fusion_dirty=1;
 return 1;
}

void cs_reset(CsSim*s){if(!s)return;s->ticks=0;s->history_head=s->history_count=0;s->total_steps=0;s->stop_reason=0;s->stop_gate=-1;for(int i=0;i<s->gate_count;i++)s->gates[i].value=s->gates[i].previous=0;}
int cs_render_snapshot_capture_with_trace(const CsSim*s,CsRenderSnapshot*out,int trace_root,int trace_wire){if(!s||!out)return 0;if(s->gate_count<0||s->gate_count>CS_MAX_GATES||s->wire_count<0||s->wire_count>CS_MAX_WIRES||s->group_count<0||s->group_count>CS_MAX_GROUPS)return 0;memset(out,0,sizeof(*out));out->gate_count=s->gate_count;out->wire_count=s->wire_count;out->group_count=s->group_count;out->ticks=s->ticks;out->stop_reason=s->stop_reason;out->stop_gate=s->stop_gate;out->trace_root=-1;out->trace_wire=-1;if(out->gate_count){memcpy(out->gates,s->gates,(size_t)out->gate_count*sizeof(CsGate));memcpy(out->breakpoints,s->breakpoints,(size_t)out->gate_count);memcpy(out->watchpoints,s->watchpoints,(size_t)out->gate_count);}if(out->wire_count)memcpy(out->wires,s->wires,(size_t)out->wire_count*sizeof(CsWire));if(out->group_count){memcpy(out->groups,s->groups,(size_t)out->group_count*sizeof(CsGroup));for(int i=0;i<out->group_count;i++)out->group_bounds_valid[i]=(uint8_t)cs_group_bounds(s,i,&out->group_bounds[i][0],&out->group_bounds[i][1],&out->group_bounds[i][2],&out->group_bounds[i][3]);}if(trace_wire>=0&&trace_wire<out->wire_count&&cs_trace_wire_compute(s,trace_wire,out->trace_gates,CS_MAX_GATES,out->trace_wires,CS_MAX_WIRES))out->trace_wire=trace_wire;else if(trace_root>=0&&trace_root<out->gate_count&&cs_trace_compute(s,trace_root,out->trace_gates,CS_MAX_GATES,out->trace_wires,CS_MAX_WIRES))out->trace_root=trace_root;return 1;}
int cs_render_snapshot_capture(const CsSim*s,CsRenderSnapshot*out){return cs_render_snapshot_capture_with_trace(s,out,-1,-1);}
unsigned long long cs_ticks(const CsSim*s){return s?s->ticks:0;}int cs_gate_value(const CsSim*s,int g){return s&&g>=0&&g<s->gate_count?s->gates[g].value:0;}int cs_gate_count(const CsSim*s){return s?s->gate_count:0;}int cs_wire_count(const CsSim*s){return s?s->wire_count:0;}const CsGate*cs_gate(const CsSim*s,int g){return s&&g>=0&&g<s->gate_count?&s->gates[g]:0;}
