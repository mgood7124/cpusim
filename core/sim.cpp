#include "sim.h"
#include <string.h>
static int bit(int v){return v?1:0;}

/* Instantiate a reusable circuit definition. Input pins are bound to source
   gates in the destination; all other gates and wires are copied with an
   offset. Nested instances are already flattened in their definition. */
int cs_add_custom_chip(CsSim*dst,const CsSim*def,int x,int y,const char*name,
                       const int*input_sources,int input_count,
                       int*output_ids,int output_capacity){
 if(!dst||!def||dst==def||input_count<0||input_count>CS_MAX_GATES||
    output_capacity<0||(!input_sources&&input_count))return 0;
 int required_inputs=0,required_outputs=0;
 for(int i=0;i<def->gate_count;i++){
  if(def->gates[i].type==CS_INPUT)required_inputs++;
  if(def->gates[i].type==CS_OUTPUT)required_outputs++;
 }
 if(required_inputs!=input_count||required_outputs>output_capacity||
    (required_outputs&&!output_ids)||
    dst->gate_count+def->gate_count-required_inputs>CS_MAX_GATES||
    dst->wire_count+def->wire_count>CS_MAX_WIRES)return 0;
 for(int i=0;i<input_count;i++)
  if(input_sources[i]<0||input_sources[i]>=dst->gate_count)return 0;
 int map[CS_MAX_GATES],pin=0;
 for(int i=0;i<def->gate_count;i++){
  const CsGate*src=&def->gates[i];
  if(src->type==CS_INPUT){map[i]=input_sources[pin++];continue;}
  int id=cs_add_gate(dst,(CsGateType)src->type,x+src->x,y+src->y,src->name);
  if(id<0)return 0;
  map[i]=id;
  dst->gates[id].value=src->value;
  dst->gates[id].previous=src->previous;
  dst->gates[id].enabled=src->enabled;
 }
 for(int i=0;i<def->gate_count;i++){
  if(def->gates[i].type==CS_INPUT)continue;
  CsGate*g=&dst->gates[map[i]];
  g->in_a=def->gates[i].in_a>=0?map[def->gates[i].in_a]:-1;
  g->in_b=def->gates[i].in_b>=0?map[def->gates[i].in_b]:-1;
 }
 for(int i=0;i<def->wire_count;i++){
  const CsWire*w=&def->wires[i];
  CsWire*out=&dst->wires[dst->wire_count++];
  out->from=map[w->from];out->to=map[w->to];out->input=w->input;
 }
 int out=0;
 for(int i=0;i<def->gate_count;i++)
  if(def->gates[i].type==CS_OUTPUT)output_ids[out++]=map[i];
 (void)name;
 return out;
}

void cs_init(CsSim*s){if(!s)return;memset(s,0,sizeof(*s));for(int i=0;i<CS_MAX_GATES;i++){s->gates[i].in_a=-1;s->gates[i].in_b=-1;s->gates[i].enabled=1;}}
int cs_add_gate(CsSim*s,CsGateType t,int x,int y,const char*n){if(!s||s->gate_count>=CS_MAX_GATES)return -1;int id=s->gate_count++;CsGate*g=&s->gates[id];memset(g,0,sizeof(*g));g->type=t;g->x=x;g->y=y;g->in_a=g->in_b=-1;g->enabled=1;if(n){strncpy(g->name,n,CS_NAME-1);g->name[CS_NAME-1]=0;}return id;}
int cs_connect(CsSim*s,int f,int t,int p){if(!s||f<0||t<0||f>=s->gate_count||t>=s->gate_count||f==t||(p!=0&&p!=1)||s->wire_count>=CS_MAX_WIRES)return 0;if(p==0)s->gates[t].in_a=f;else s->gates[t].in_b=f;CsWire*w=&s->wires[s->wire_count++];w->from=f;w->to=t;w->input=p;return 1;}
int cs_set_input(CsSim*s,int g,int v){if(!s||g<0||g>=s->gate_count||s->gates[g].type!=CS_INPUT)return 0;s->gates[g].value=bit(v);return 1;}
int cs_move_gate(CsSim*s,int g,int x,int y){if(!s||g<0||g>=s->gate_count)return 0;s->gates[g].x=x;s->gates[g].y=y;return 1;}
static int src(const CsSim*s,int id){return id>=0&&id<s->gate_count?s->gates[id].value:0;}
static void eval(CsSim*s){for(int i=0;i<s->gate_count;i++){CsGate*g=&s->gates[i];if(!g->enabled)continue;int a=src(s,g->in_a),b=src(s,g->in_b),v=g->value;switch((CsGateType)g->type){case CS_INPUT:break;case CS_OUTPUT:v=a;break;case CS_AND:v=a&b;break;case CS_OR:v=a|b;break;case CS_XOR:v=a^b;break;case CS_NOT:v=!a;break;case CS_NAND:v=!(a&b);break;case CS_NOR:v=!(a|b);break;case CS_CLOCK:v=!g->value;break;case CS_CUSTOM:break;}g->value=bit(v);}}
int cs_set_breakpoint(CsSim*s,int g,int enabled){if(!s||g<0||g>=s->gate_count)return 0;s->breakpoints[g]=bit(enabled);return 1;}\nint cs_set_watchpoint(CsSim*s,int g,int enabled,int value){if(!s||g<0||g>=s->gate_count||(value!=0&&value!=1))return 0;s->watchpoints[g]=bit(enabled);s->watch_values[g]=(unsigned char)value;return 1;}\nint cs_stop_reason(const CsSim*s){return s?s->stop_reason:0;}\nint cs_stop_gate(const CsSim*s){return s?s->stop_gate:-1;}\nint cs_step(CsSim*s){if(!s)return 0;s->stop_reason=0;s->stop_gate=-1;unsigned char before[CS_MAX_GATES];for(int i=0;i<s->gate_count;i++)before[i]=s->gates[i].value;int k=s->history_head;s->history_ticks[k]=s->ticks;for(int i=0;i<s->gate_count;i++)s->history_values[k][i]=s->gates[i].value;s->history_head=(k+1)%CS_HISTORY;if(s->history_count<CS_HISTORY)s->history_count++;for(int i=0;i<s->gate_count;i++)s->gates[i].previous=s->gates[i].value;eval(s);s->ticks++;s->total_steps++;for(int i=0;i<s->gate_count;i++){if(s->breakpoints[i]&&before[i]!=s->gates[i].value){s->stop_reason=1;s->stop_gate=i;break;}if(s->watchpoints[i]&&s->gates[i].value==s->watch_values[i]&&before[i]!=s->gates[i].value){s->stop_reason=2;s->stop_gate=i;break;}}return 1;}
int cs_reverse(CsSim*s){if(!s||!s->history_count)return 0;s->stop_reason=0;s->stop_gate=-1;s->history_head=(s->history_head+CS_HISTORY-1)%CS_HISTORY;int k=s->history_head;for(int i=0;i<s->gate_count;i++)s->gates[i].value=s->history_values[k][i];s->ticks=s->history_ticks[k];s->history_count--;if(s->total_steps)s->total_steps--;return 1;}
void cs_reset(CsSim*s){if(!s)return;s->ticks=0;s->history_head=s->history_count=0;s->total_steps=0;s->stop_reason=0;s->stop_gate=-1;for(int i=0;i<s->gate_count;i++)s->gates[i].value=s->gates[i].previous=0;}
unsigned long long cs_ticks(const CsSim*s){return s?s->ticks:0;}int cs_gate_value(const CsSim*s,int g){return s&&g>=0&&g<s->gate_count?s->gates[g].value:0;}int cs_gate_count(const CsSim*s){return s?s->gate_count:0;}int cs_wire_count(const CsSim*s){return s?s->wire_count:0;}const CsGate*cs_gate(const CsSim*s,int g){return s&&g>=0&&g<s->gate_count?&s->gates[g]:0;}
