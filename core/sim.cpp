#include "sim.h"
#include <string.h>
#include <stdio.h>
#include <stdint.h>
static int bit(int v){return v?1:0;}
static void history_set(unsigned char*row,int gate,unsigned char value){unsigned char mask=(unsigned char)(1u<<(gate&7));if(value)row[gate>>3]|=mask;else row[gate>>3]&=(unsigned char)~mask;}
static unsigned char history_get(const unsigned char*row,int gate){return (unsigned char)((row[gate>>3]>>(gate&7))&1u);}

/* Shared, immutable combinational templates. Instance inputs and output
   proxy gates are stored in a compact binding pool; internal values are
   recomputed each tick, so reverse history only needs the visible proxies. */
static uint32_t template_hash(const CsSim*d){
 uint32_t h=2166136261u;
 for(int i=0;i<d->gate_count;i++){const CsGate*g=&d->gates[i];uint32_t v=(uint8_t)g->type;h=(h^v)*16777619u;v=(uint16_t)g->in_a;h=(h^v)*16777619u;v=(uint16_t)g->in_b;h=(h^v)*16777619u;h=(h^g->enabled)*16777619u;}
 return h;
}
static int template_equal(const CsSim*s,const CsSim*d,const CsTemplate*t){
 if(t->gate_count!=d->gate_count)return 0;
 for(int i=0;i<d->gate_count;i++){const CsTemplateGate*a=&s->template_gates[t->gate_offset+i];const CsGate*b=&d->gates[i];if(a->type!=b->type||a->in_a!=b->in_a||a->in_b!=b->in_b||a->enabled!=b->enabled)return 0;}
 return 1;
}
static int validate_template(const CsSim*d,int*inputs,int*outputs){
 if(!d||d->gate_count<=0||d->gate_count>CS_MAX_TEMPLATE_GATES)return 0;
 *inputs=*outputs=0;
 for(int i=0;i<d->gate_count;i++){
  const CsGate*g=&d->gates[i];
  if(g->type==CS_INPUT){(*inputs)++;continue;}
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
    dst->gate_count+required_outputs>CS_MAX_GATES||dst->binding_count+input_count+required_outputs>CS_MAX_BINDINGS||dst->instance_count>=CS_MAX_INSTANCES)return 0;
 for(int i=0;i<input_count;i++)if(input_sources[i]<0||input_sources[i]>=dst->gate_count)return 0;
 int tid=-1;uint32_t hash=template_hash(def);
 for(int i=0;i<dst->template_count;i++)if(dst->templates[i].hash==hash&&template_equal(dst,def,&dst->templates[i])){tid=i;break;}
 int new_template=tid<0;
 if(new_template&&(dst->template_count>=CS_MAX_TEMPLATES||dst->template_gate_count+def->gate_count>CS_MAX_TEMPLATE_GATES))return 0;
 int iid=dst->instance_count,bind=dst->binding_count,base=dst->gate_count;
 if(new_template){
  tid=dst->template_count++;
  CsTemplate*t=&dst->templates[tid];t->gate_offset=dst->template_gate_count;t->gate_count=def->gate_count;t->hash=hash;
  for(int i=0;i<def->gate_count;i++){CsTemplateGate*g=&dst->template_gates[dst->template_gate_count++];g->type=def->gates[i].type;g->in_a=def->gates[i].in_a;g->in_b=def->gates[i].in_b;g->enabled=def->gates[i].enabled;}
 }
 CsInstance*inst=&dst->instances[iid];memset(inst,0,sizeof(*inst));inst->template_id=(int8_t)tid;inst->active=1;inst->binding_offset=(int16_t)bind;inst->input_count=(int16_t)input_count;inst->output_count=(int16_t)required_outputs;
 for(int i=0;i<input_count;i++){dst->bindings[dst->binding_count++].gate=(int16_t)input_sources[i];}
 int out=0;
 for(int i=0;i<def->gate_count;i++)if(def->gates[i].type==CS_OUTPUT){
  char label[CS_NAME];if(name&&name[0]){strncpy(label,name,CS_NAME-1);label[CS_NAME-1]=0;}else strncpy(label,"CHIP",CS_NAME-1);
  int id=cs_add_gate(dst,CS_CUSTOM,x+def->gates[i].x,y+def->gates[i].y,label);
  if(id<0)return 0;
  dst->gates[id].instance=(int8_t)iid;dst->gates[id].pin=(int8_t)out;
  dst->bindings[dst->binding_count++].gate=(int16_t)id;output_ids[out++]=id;
 }
 dst->instance_count++;
 (void)base;
 return out;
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

void cs_init(CsSim*s){if(!s)return;memset(s,0,sizeof(*s));for(int i=0;i<CS_MAX_GATES;i++){s->gates[i].in_a=-1;s->gates[i].in_b=-1;s->gates[i].group=-1;s->gates[i].instance=-1;s->gates[i].pin=-1;s->gates[i].enabled=1;}for(int i=0;i<CS_MAX_GROUPS;i++)s->groups[i].parent=-1;}
int cs_add_gate(CsSim*s,CsGateType t,int x,int y,const char*n){if(!s||s->gate_count>=CS_MAX_GATES||t<CS_INPUT||t>CS_CUSTOM||x<-32768||x>32767||y<-32768||y>32767)return -1;int id=s->gate_count++;CsGate*g=&s->gates[id];memset(g,0,sizeof(*g));g->type=t;g->x=x;g->y=y;g->in_a=g->in_b=-1;g->group=-1;g->instance=-1;g->pin=-1;g->enabled=1;if(n){strncpy(g->name,n,CS_NAME-1);g->name[CS_NAME-1]=0;}return id;}
int cs_connect(CsSim*s,int f,int t,int p){if(!s||f<0||t<0||f>=s->gate_count||t>=s->gate_count||f==t||(p!=0&&p!=1)||s->wire_count>=CS_MAX_WIRES)return 0;if(p==0)s->gates[t].in_a=f;else s->gates[t].in_b=f;CsWire*w=&s->wires[s->wire_count++];w->from=f;w->to=t;w->input=p;return 1;}
int cs_set_input(CsSim*s,int g,int v){if(!s||g<0||g>=s->gate_count||s->gates[g].type!=CS_INPUT)return 0;s->gates[g].value=bit(v);return 1;}
int cs_move_gate(CsSim*s,int g,int x,int y){if(!s||g<0||g>=s->gate_count||x<-32768||x>32767||y<-32768||y>32767)return 0;s->gates[g].x=x;s->gates[g].y=y;return 1;}
static int gate_has_only_consumer(const CsSim*s,int source,int consumer){
 int count=0;
 for(int i=0;i<s->wire_count;i++)if(s->wires[i].from==source){
  if(s->wires[i].to!=consumer)return 0;
  count++;
 }
 return count==1;
}
/* Fold safe single-use gate + NOT pairs without changing sequential tick order. */
static int cs_optimize_unused(CsSim*s){
 if(!s)return 0;
 int removed=0,changed=1;
 while(changed){
  changed=0;
  for(int inv=0;inv<s->gate_count&&!changed;inv++){
   CsGate*n=&s->gates[inv];
   if(n->type!=CS_NOT||n->in_a<0||n->in_b!=-1)continue;
   int src=n->in_a;
   if(src>=inv||src<0||src>=s->gate_count)continue;
   CsGate*g=&s->gates[src];
   int replacement=-1;
   if(g->type==CS_AND)replacement=CS_NAND;
   else if(g->type==CS_NAND)replacement=CS_AND;
   else if(g->type==CS_OR)replacement=CS_NOR;
   else if(g->type==CS_NOR)replacement=CS_OR;
   if(replacement<0||g->in_a<0||g->in_b<0||g->group!=n->group||
      s->breakpoints[src]||s->watchpoints[src]||
      !gate_has_only_consumer(s,src,inv))continue;
   int a=g->in_a,b=g->in_b;
   if((a>src&&a<inv)||(b>src&&b<inv))continue;
   n->type=(int8_t)replacement;n->in_a=(int16_t)a;n->in_b=(int16_t)b;
   cs_remove_gate(s,src);
   removed++;changed=1;
  }
 }
 return removed;
}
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
 for(int i=0;i<s->gate_count;i++){
  if(s->gates[i].in_a==id)s->gates[i].in_a=-1;else if(s->gates[i].in_a>id)s->gates[i].in_a--;
  if(s->gates[i].in_b==id)s->gates[i].in_b=-1;else if(s->gates[i].in_b>id)s->gates[i].in_b--;
 }
 s->history_head=s->history_count=0;s->stop_reason=0;s->stop_gate=-1;return 1;
}
static void compact_bindings(CsSim*s){
 int out=0;
 for(int i=0;i<s->instance_count;i++)if(s->instances[i].active){
  CsInstance*in=&s->instances[i];int old=in->binding_offset,n=in->input_count+in->output_count;in->binding_offset=(int16_t)out;
  for(int j=0;j<n;j++)s->bindings[out++]=s->bindings[old+j];
 }
 s->binding_count=out;
}
int cs_remove_gate(CsSim*s,int id){
 if(!s||id<0||id>=s->gate_count)return 0;
 int instance=s->gates[id].instance,removed=0;
 if(instance>=0&&instance<s->instance_count&&s->instances[instance].active){
  for(int i=s->gate_count-1;i>=0;i--)if(s->gates[i].instance==instance){remove_gate_raw(s,i);removed++;}
  s->instances[instance].active=0;compact_bindings(s);return removed>0;
 }
 remove_gate_raw(s,id);
 for(int i=0;i<s->instance_count;i++)if(s->instances[i].active){
  CsInstance*in=&s->instances[i];
  for(int j=0;j<in->input_count;j++){CsBinding*b=&s->bindings[in->binding_offset+j];if(b->gate==id)b->gate=-1;else if(b->gate>id)b->gate--;}
  for(int j=0;j<in->output_count;j++){CsBinding*b=&s->bindings[in->binding_offset+in->input_count+j];if(b->gate>id)b->gate--;}
 }
 return 1;
}
static int src(const CsSim*s,int id){return id>=0&&id<s->gate_count?s->gates[id].value:0;}
static void eval(CsSim*s){for(int i=0;i<s->gate_count;i++){CsGate*g=&s->gates[i];if(!g->enabled)continue;int a=src(s,g->in_a),b=src(s,g->in_b),v=g->value;switch((CsGateType)g->type){case CS_INPUT:break;case CS_OUTPUT:v=a;break;case CS_AND:v=a&b;break;case CS_OR:v=a|b;break;case CS_XOR:v=a^b;break;case CS_NOT:v=!a;break;case CS_NAND:v=!(a&b);break;case CS_NOR:v=!(a|b);break;case CS_CLOCK:v=!g->value;break;case CS_CUSTOM:break;}g->value=bit(v);}}
int cs_set_breakpoint(CsSim*s,int g,int enabled){if(!s||g<0||g>=s->gate_count)return 0;s->breakpoints[g]=bit(enabled);return 1;}
int cs_set_watchpoint(CsSim*s,int g,int enabled,int value){if(!s||g<0||g>=s->gate_count||(value!=0&&value!=1))return 0;s->watchpoints[g]=bit(enabled);s->watch_values[g]=(unsigned char)value;return 1;}
int cs_stop_reason(const CsSim*s){return s?s->stop_reason:0;}
int cs_stop_gate(const CsSim*s){return s?s->stop_gate:-1;}
int cs_step(CsSim*s){if(!s)return 0;s->stop_reason=0;s->stop_gate=-1;unsigned char before[CS_MAX_GATES];for(int i=0;i<s->gate_count;i++)before[i]=s->gates[i].value;int k=s->history_head;s->history_ticks[k]=s->ticks;memset(s->history_values[k],0,sizeof(s->history_values[k]));for(int i=0;i<s->gate_count;i++)history_set(s->history_values[k],i,s->gates[i].value);s->history_head=(k+1)%CS_HISTORY;if(s->history_count<CS_HISTORY)s->history_count++;for(int i=0;i<s->gate_count;i++)s->gates[i].previous=s->gates[i].value;eval(s);s->ticks++;s->total_steps++;for(int i=0;i<s->gate_count;i++){if(s->breakpoints[i]&&before[i]!=s->gates[i].value){s->stop_reason=1;s->stop_gate=i;break;}if(s->watchpoints[i]&&s->gates[i].value==s->watch_values[i]&&before[i]!=s->gates[i].value){s->stop_reason=2;s->stop_gate=i;break;}}return 1;}
int cs_reverse(CsSim*s){if(!s||!s->history_count)return 0;s->stop_reason=0;s->stop_gate=-1;s->history_head=(s->history_head+CS_HISTORY-1)%CS_HISTORY;int k=s->history_head;for(int i=0;i<s->gate_count;i++)s->gates[i].value=history_get(s->history_values[k],i);s->ticks=s->history_ticks[k];s->history_count--;if(s->total_steps)s->total_steps--;return 1;}

static int wr(FILE*f,const void*p,size_t n){return fwrite(p,1,n,f)==n;}
static int rd(FILE*f,void*p,size_t n){return fread(p,1,n,f)==n;}
static int wr32(FILE*f,int32_t v){return wr(f,&v,sizeof(v));}
static int rd32(FILE*f,int32_t*v){return rd(f,v,sizeof(*v));}
/* Versioned, field-by-field format: no compiler padding or raw-struct dumps. */
int cs_save(const CsSim*s,const char*path){
 if(!s||!path||!path[0]||s->gate_count<0||s->gate_count>CS_MAX_GATES||s->wire_count<0||s->wire_count>CS_MAX_WIRES||s->group_count<0||s->group_count>CS_MAX_GROUPS)return 0;
 FILE*f=fopen(path,"wb");if(!f)return 0;
 const char magic[8]={'C','P','U','S','I','M','1',0};int ok=wr(f,magic,8)&&wr32(f,2)&&wr32(f,s->group_count)&&wr32(f,s->gate_count)&&wr32(f,s->wire_count)&&wr(f,&s->ticks,sizeof(s->ticks))&&wr(f,&s->total_steps,sizeof(s->total_steps));
 for(int i=0;ok&&i<s->gate_count;i++){const CsGate*g=&s->gates[i];ok=wr32(f,g->type)&&wr32(f,g->x)&&wr32(f,g->y)&&wr32(f,g->in_a)&&wr32(f,g->in_b)&&wr32(f,g->group)&&wr(f,&g->value,1)&&wr(f,&g->previous,1)&&wr(f,&g->enabled,1)&&wr(f,g->name,CS_NAME)&&wr(f,&s->breakpoints[i],1)&&wr(f,&s->watchpoints[i],1)&&wr(f,&s->watch_values[i],1);}
 for(int i=0;ok&&i<s->group_count;i++)ok=wr(f,&s->groups[i].active,1)&&wr32(f,s->groups[i].parent)&&wr(f,s->groups[i].name,CS_NAME);
 for(int i=0;ok&&i<s->wire_count;i++)ok=wr32(f,s->wires[i].from)&&wr32(f,s->wires[i].to)&&wr32(f,s->wires[i].input);
 if(fclose(f)!=0)ok=0;return ok;
}
int cs_load(CsSim*s,const char*path){
 if(!s||!path||!path[0])return 0;FILE*f=fopen(path,"rb");if(!f)return 0;
 CsSim tmp;cs_init(&tmp);char magic[8],expected[8]={'C','P','U','S','I','M','1',0};int32_t version,gc,wc,groups=0;int ok=rd(f,magic,8)&&memcmp(magic,expected,8)==0&&rd32(f,&version)&&(version==1||version==2);if(ok&&version==2)ok=rd32(f,&groups)&&groups>=0&&groups<=CS_MAX_GROUPS;if(ok)ok=rd32(f,&gc)&&rd32(f,&wc)&&gc>=0&&gc<=CS_MAX_GATES&&wc>=0&&wc<=CS_MAX_WIRES;tmp.group_count=ok?groups:0;
 if(ok)ok=rd(f,&tmp.ticks,sizeof(tmp.ticks))&&rd(f,&tmp.total_steps,sizeof(tmp.total_steps));
 tmp.gate_count=ok?gc:0;tmp.wire_count=ok?wc:0;
 for(int i=0;ok&&i<gc;i++){CsGate*g=&tmp.gates[i];int32_t type,x,y,a,b,group_id=-1;ok=rd32(f,&type)&&rd32(f,&x)&&rd32(f,&y)&&rd32(f,&a)&&rd32(f,&b)&&(version==1?1:rd32(f,&group_id))&&rd(f,&g->value,1)&&rd(f,&g->previous,1)&&rd(f,&g->enabled,1)&&rd(f,g->name,CS_NAME)&&rd(f,&tmp.breakpoints[i],1)&&rd(f,&tmp.watchpoints[i],1)&&rd(f,&tmp.watch_values[i],1);if(ok&&(type<CS_INPUT||type>CS_CUSTOM||x<-32768||x>32767||y<-32768||y>32767||(group_id!=-1&&(group_id<0||group_id>=groups))||(a!=-1&&(a<0||a>=gc))||(b!=-1&&(b<0||b>=gc))||g->value>1||g->previous>1||g->enabled>1||tmp.breakpoints[i]>1||tmp.watchpoints[i]>1||tmp.watch_values[i]>1||g->name[CS_NAME-1]!=0))ok=0;if(ok){g->type=(int8_t)type;g->x=(int16_t)x;g->y=(int16_t)y;g->in_a=(int16_t)a;g->in_b=(int16_t)b;g->group=(int8_t)group_id;}}
 for(int i=0;ok&&i<groups;i++){int32_t parent;ok=rd(f,&tmp.groups[i].active,1)&&rd32(f,&parent)&&rd(f,tmp.groups[i].name,CS_NAME);if(ok&&(tmp.groups[i].active>1||(parent!=-1&&(parent<0||parent>=groups||parent==i))||tmp.groups[i].name[CS_NAME-1]!=0))ok=0;if(ok)tmp.groups[i].parent=(int8_t)parent;}
 for(int i=0;ok&&i<groups;i++)if(tmp.groups[i].active){int p=tmp.groups[i].parent,guard=0;while(p>=0&&guard++<CS_MAX_GROUPS){if(p==i||!tmp.groups[p].active){ok=0;break;}p=tmp.groups[p].parent;}if(guard>=CS_MAX_GROUPS)ok=0;}
 for(int i=0;ok&&i<wc;i++){int32_t a,b,p;ok=rd32(f,&a)&&rd32(f,&b)&&rd32(f,&p);if(ok&&(a<0||a>=gc||b<0||b>=gc||(p!=0&&p!=1)))ok=0;if(ok){tmp.wires[i].from=(int16_t)a;tmp.wires[i].to=(int16_t)b;tmp.wires[i].input=(int8_t)p;}}
 if(fclose(f)!=0)ok=0;if(!ok)return 0;tmp.history_head=tmp.history_count=0;tmp.stop_reason=0;tmp.stop_gate=-1;*s=tmp;return 1;
}

void cs_reset(CsSim*s){if(!s)return;s->ticks=0;s->history_head=s->history_count=0;s->total_steps=0;s->stop_reason=0;s->stop_gate=-1;for(int i=0;i<s->gate_count;i++)s->gates[i].value=s->gates[i].previous=0;}
unsigned long long cs_ticks(const CsSim*s){return s?s->ticks:0;}int cs_gate_value(const CsSim*s,int g){return s&&g>=0&&g<s->gate_count?s->gates[g].value:0;}int cs_gate_count(const CsSim*s){return s?s->gate_count:0;}int cs_wire_count(const CsSim*s){return s?s->wire_count:0;}const CsGate*cs_gate(const CsSim*s,int g){return s&&g>=0&&g<s->gate_count?&s->gates[g]:0;}
