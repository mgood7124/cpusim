#include "sim.h"
#include "help.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static void test_profiling_and_optimization_levels() {
    CsSim s;cs_init(&s);
    int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B");
    int ag=cs_add_gate(&s,CS_AND,60,20,"AND"),inv=cs_add_gate(&s,CS_NOT,120,20,"NOT"),out=cs_add_gate(&s,CS_OUTPUT,180,20,"OUT");
    assert(cs_connect(&s,a,ag,0)&&cs_connect(&s,b,ag,1)&&cs_connect(&s,ag,inv,0)&&cs_connect(&s,inv,out,0));
    cs_set_input(&s,a,1);cs_set_input(&s,b,1);cs_set_profiling(&s,1);cs_profile_reset(&s);
    cs_set_optimization_level(&s,CS_OPTIMIZE_MINIMAL);assert(cs_run_ticks(&s,3));
    CsProfile p;assert(cs_profile_get(&s,&p));assert(p.ticks==3&&p.gates_evaluated>0&&p.logic_operations>0&&p.fused_operations==3);
    assert(cs_gate_value(&s,out)==0);
    cs_reset(&s);cs_set_input(&s,a,1);cs_set_input(&s,b,1);cs_profile_reset(&s);
    cs_set_optimization_level(&s,CS_OPTIMIZE_ADVANCED);assert(cs_run_ticks(&s,3));
    assert(cs_profile_get(&s,&p));assert(p.ticks==3&&p.plan_rebuilds==1&&p.fused_operations==3);
    assert(cs_gate_value(&s,out)==0);cs_set_optimization_level(&s,CS_OPTIMIZE_MINIMAL);
    assert(cs_optimization_level(&s)==CS_OPTIMIZE_MINIMAL);cs_set_profiling(&s,0);
}

static void test_advanced_redpiler_passes(){
 CsSim s;cs_init(&s);int in=cs_add_gate(&s,CS_INPUT,0,0,"IN");
 int and1=cs_add_gate(&s,CS_AND,40,0,"AND_A"),and2=cs_add_gate(&s,CS_AND,40,40,"AND_B");
 int id=cs_add_gate(&s,CS_OR,80,0,"IDENTITY"),xor_gate=cs_add_gate(&s,CS_XOR,80,40,"ZERO");
 int not1=cs_add_gate(&s,CS_NOT,120,0,"NOT_A"),not2=cs_add_gate(&s,CS_NOT,160,0,"NOT_B");
 int out0=cs_add_gate(&s,CS_OUTPUT,200,0,"OUT0"),out1=cs_add_gate(&s,CS_OUTPUT,200,40,"OUT1");
 assert(cs_connect(&s,in,and1,0)&&cs_connect(&s,in,and1,1)&&cs_connect(&s,in,and2,0)&&cs_connect(&s,in,and2,1));
 assert(cs_connect(&s,and1,id,0)&&cs_connect(&s,and1,id,1)&&cs_connect(&s,in,xor_gate,0)&&cs_connect(&s,in,xor_gate,1));
 assert(cs_connect(&s,in,not1,0)&&cs_connect(&s,not1,not2,0)&&cs_connect(&s,id,out0,0)&&cs_connect(&s,xor_gate,out1,0));
 int a=cs_add_gate(&s,CS_INPUT,0,80,"A"),b=cs_add_gate(&s,CS_INPUT,0,120,"B");
 int cse1=cs_add_gate(&s,CS_AND,80,80,"CSE1"),cse2=cs_add_gate(&s,CS_AND,80,120,"CSE2");
 int nand=cs_add_gate(&s,CS_NAND,120,80,"NAND_SELF"),nor=cs_add_gate(&s,CS_NOR,120,120,"NOR_SELF");
 int constpass=cs_add_gate(&s,CS_OR,160,80,"CONST_PASS");
 assert(cs_connect(&s,a,cse1,0)&&cs_connect(&s,b,cse1,1)&&cs_connect(&s,a,cse2,0)&&cs_connect(&s,b,cse2,1));
 assert(cs_connect(&s,in,nand,0)&&cs_connect(&s,in,nand,1)&&cs_connect(&s,in,nor,0)&&cs_connect(&s,in,nor,1));
 assert(cs_connect(&s,xor_gate,constpass,0)&&cs_connect(&s,b,constpass,1));
 cs_set_input(&s,a,1);cs_set_input(&s,b,1);
 cs_set_input(&s,in,1);cs_set_profiling(&s,1);cs_profile_reset(&s);cs_set_optimization_level(&s,CS_OPTIMIZE_ADVANCED);assert(cs_step(&s));
 assert(cs_gate_value(&s,and1)==1&&cs_gate_value(&s,and2)==1&&cs_gate_value(&s,id)==1&&cs_gate_value(&s,xor_gate)==0);
 assert(cs_gate_value(&s,not1)==0&&cs_gate_value(&s,not2)==1&&cs_gate_value(&s,out0)==1&&cs_gate_value(&s,out1)==0);
 assert(s.optimized_kind[and2]==1&&s.optimized_kind[xor_gate]==2&&s.optimized_kind[not2]==1&&s.optimized_kind[cse2]==1&&s.optimized_kind[nand]==3&&s.optimized_kind[nor]==3&&s.optimized_kind[constpass]==1);
 assert(cs_gate_value(&s,cse1)==1&&cs_gate_value(&s,cse2)==1&&cs_gate_value(&s,nand)==0&&cs_gate_value(&s,nor)==0&&cs_gate_value(&s,constpass)==1);
 CsProfile profile;assert(cs_profile_get(&s,&profile));assert(profile.plan_rebuilds==1&&profile.optimized_nodes>0&&profile.constant_folds>0&&profile.coalesced_nodes>0);
}

static void test_optimizer_analysis_report(){
 CsSim s;cs_init(&s);int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),z=cs_add_gate(&s,CS_INPUT,0,40,"B");
 int b=cs_add_gate(&s,CS_AND,40,0,"AND"),c=cs_add_gate(&s,CS_AND,80,0,"AND_COPY");
 assert(cs_connect(&s,a,b,0)&&cs_connect(&s,z,b,1)&&cs_connect(&s,a,c,0)&&cs_connect(&s,z,c,1));
 cs_set_optimization_level(&s,CS_OPTIMIZE_ADVANCED);char report[4096];
 int n=cs_optimizer_report(&s,report,sizeof(report));
 assert(n>0&&strstr(report,"Level: Advanced")&&strstr(report,"Aliases / coalesced: 1"));
 assert(strstr(report,"Gate 3 (AND_COPY): alias / equivalent logic -> gate 2"));
 assert(strstr(report,"dead-gate pruning"));
 char small[8];n=cs_optimizer_report(&s,small,sizeof(small));assert(n>=7&&small[7]==0);
 cs_set_optimization_level(&s,CS_OPTIMIZE_MINIMAL);n=cs_optimizer_report(&s,report,sizeof(report));
 assert(n>0&&strstr(report,"Level: Minimal"));
}
static void test_connection_link_normalization(){
 CsSim s;cs_init(&s);int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B"),o=cs_add_gate(&s,CS_OUTPUT,80,0,"OUT");
 assert(cs_connect(&s,a,o,0));assert(cs_wire_count(&s)==1);
 assert(cs_connect(&s,a,o,0));assert(cs_wire_count(&s)==1);
 assert(cs_connect(&s,b,o,0));assert(cs_wire_count(&s)==1);
 assert(s.gates[o].in_a==b&&s.wires[0].from==b);
}

static void test_logic_and_reverse() {
    CsSim s; cs_init(&s);
    int a=cs_add_gate(&s,CS_INPUT,0,0,"A");
    int b=cs_add_gate(&s,CS_INPUT,0,40,"B");
    int g=cs_add_gate(&s,CS_AND,80,20,"AND");
    int o=cs_add_gate(&s,CS_OUTPUT,160,20,"OUT");
    assert(cs_connect(&s,a,g,0)); assert(cs_connect(&s,b,g,1));
    assert(cs_connect(&s,g,o,0));
    cs_set_input(&s,a,1); cs_set_input(&s,b,1); cs_step(&s);
    assert(cs_gate_value(&s,o)==1);
    cs_set_input(&s,b,0); cs_step(&s);
    assert(cs_gate_value(&s,o)==0);
    assert(cs_reverse(&s));
    assert(cs_gate_value(&s,o)==1 && cs_ticks(&s)==1);
}


static void test_custom_chip_instance_capacity(){
 CsSim s,d;cs_init(&s);cs_init(&d);
 int input=cs_add_gate(&s,CS_INPUT,0,0,"IN");
 int di=cs_add_gate(&d,CS_INPUT,0,0,"IN"),doo=cs_add_gate(&d,CS_OUTPUT,40,0,"OUT");
 assert(cs_connect(&d,di,doo,0));
 int outputs[1];
 for(int i=0;i<80;i++){
  int made=cs_add_custom_chip(&s,&d,80+(i%10)*60,(i/10)*40,"REUSE",&input,1,outputs,1);
  assert(made==1);
  assert(s.instance_count==i+1);
  assert(s.template_count==1);
 }
 assert(s.gate_count==81&&s.template_gate_count==2&&s.binding_count==160);
}
static void test_widened_custom_chip_binding_pool(){
 CsSim s,d,loaded;cs_init(&s);cs_init(&d);cs_init(&loaded);
 int source=cs_add_gate(&s,CS_INPUT,0,0,"SOURCE");
 int inputs[CS_MAX_GATES],outputs[1];
 for(int i=0;i<CS_MAX_GATES-1;i++)inputs[i]=cs_add_gate(&d,CS_INPUT,0,i*2,"PIN");
 int out=cs_add_gate(&d,CS_OUTPUT,100,0,"OUT");
 assert(out==CS_MAX_GATES-1);
 assert(cs_connect(&d,0,out,0));
 for(int i=0;i<CS_MAX_GATES-1;i++)inputs[i]=source;
 for(int i=0;i<CS_MAX_INSTANCES;i++){
  assert(cs_add_custom_chip(&s,&d,200+(i%8)*40,(i/8)*40,"WIDE",inputs,CS_MAX_GATES-1,outputs,1)==1);
 }
 assert(s.instance_count==CS_MAX_INSTANCES);
 assert(s.template_gate_count==CS_MAX_GATES);
 assert(s.binding_count==CS_MAX_BINDINGS);
 assert(cs_save(&s,"cpusim-wide-bindings-test.bin"));
 assert(cs_load(&loaded,"cpusim-wide-bindings-test.bin"));
 assert(loaded.binding_count==CS_MAX_BINDINGS);
 assert(loaded.instances[CS_MAX_INSTANCES-1].binding_offset+
        loaded.instances[CS_MAX_INSTANCES-1].input_count+
        loaded.instances[CS_MAX_INSTANCES-1].output_count==CS_MAX_BINDINGS);
 remove("cpusim-wide-bindings-test.bin");

 /* Three structurally distinct full-size definitions force template offsets
    beyond 255 while preserving the 128-gate local template address space. */
 CsSim many,definition,restored;cs_init(&many);cs_init(&definition);cs_init(&restored);
 int shared=cs_add_gate(&many,CS_INPUT,0,0,"SHARED");
 for(int variant=0;variant<3;variant++){
  cs_init(&definition);
  for(int pin=0;pin<CS_MAX_GATES-1;pin++)
   assert(cs_add_gate(&definition,CS_INPUT,0,pin*2,"PIN")>=0);
  int result=cs_add_gate(&definition,CS_OUTPUT,100,0,"RESULT");
  assert(result==CS_MAX_GATES-1);
  assert(cs_connect(&definition,variant,result,0));
  int sources[CS_MAX_GATES-1],proxy[1];
  for(int pin=0;pin<CS_MAX_GATES-1;pin++)sources[pin]=shared;
  assert(cs_add_custom_chip(&many,&definition,200+variant*80,0,"VARIANT",sources,
                            CS_MAX_GATES-1,proxy,1)==1);
 }
 assert(many.template_count==3&&many.template_gate_count==3*CS_MAX_GATES);
 assert(many.templates[2].gate_offset==2*CS_MAX_GATES);
 assert(cs_save(&many,"cpusim-wide-template-offset-test.bin"));
 assert(cs_load(&restored,"cpusim-wide-template-offset-test.bin"));
 assert(restored.templates[2].gate_offset==2*CS_MAX_GATES);
 remove("cpusim-wide-template-offset-test.bin");
}
static void test_nested_visual_groups() {
    CsSim s,loaded;cs_init(&s);cs_init(&loaded);
    int a=cs_add_gate(&s,CS_INPUT,0,0,"A");
    int b=cs_add_gate(&s,CS_NOT,80,0,"B");
    int c=cs_add_gate(&s,CS_OUTPUT,160,0,"C");
    int innerIds[2]={a,b};int inner=cs_create_group(&s,innerIds,2,"INNER");
    assert(inner==0&&cs_gate_group(&s,a)==inner);
    int outerIds[2]={a,b};int outer=cs_create_group(&s,outerIds,2,"OUTER");
    assert(outer==1&&cs_group_parent(&s,outer)==inner);
    int nested=cs_create_group(&s,outerIds,2,"NESTED");
    assert(nested==2&&cs_group_parent(&s,nested)==outer);
    assert(cs_save(&s,"cpusim-groups-test.bin"));
    assert(cs_load(&loaded,"cpusim-groups-test.bin"));
    assert(cs_group_count(&loaded)==3&&cs_gate_group(&loaded,a)==nested);
    int l,t,r,bottom;assert(cs_group_bounds(&loaded,outer,&l,&t,&r,&bottom));
    assert(l<=-42&&r>=122);
    assert(cs_ungroup(&loaded,outer));
    assert(cs_group_parent(&loaded,nested)==inner);
    remove("cpusim-groups-test.bin");
}

static void test_full_reverse_history() {
    CsSim s; cs_init(&s);
    int input=cs_add_gate(&s,CS_INPUT,0,0,"HISTORY");
    for(int i=0;i<CS_HISTORY;i++){cs_set_input(&s,input,i&1);assert(cs_step(&s));}
    for(int i=CS_HISTORY-1;i>=0;i--){assert(cs_reverse(&s));assert(cs_gate_value(&s,input)==(unsigned char)(i&1));}
    assert(!cs_reverse(&s));
}

static void test_shared_custom_chip_instances() {
    CsSim definition,machine,loaded;cs_init(&definition);cs_init(&machine);cs_init(&loaded);
    int pin=cs_add_gate(&definition,CS_INPUT,0,0,"IN");
    int inv=cs_add_gate(&definition,CS_NOT,60,0,"NOT");
    int out=cs_add_gate(&definition,CS_OUTPUT,120,0,"OUT");
    assert(cs_connect(&definition,pin,inv,0));assert(cs_connect(&definition,inv,out,0));
    int a=cs_add_gate(&machine,CS_INPUT,0,0,"A"),b=cs_add_gate(&machine,CS_INPUT,0,40,"B");
    int oa[1]={-1},ob[1]={-1};
    assert(cs_add_custom_chip(&machine,&definition,100,0,"INV_A",&a,1,oa,1)==1);
    assert(cs_add_custom_chip(&machine,&definition,100,60,"INV_B",&b,1,ob,1)==1);
    assert(machine.template_count==1&&machine.instance_count==2);
    assert(machine.template_gate_count==3&&machine.gate_count==4);
    assert(cs_gate(&machine,oa[0])->type==CS_CUSTOM&&cs_gate(&machine,ob[0])->type==CS_CUSTOM);
    cs_set_input(&machine,a,0);cs_set_input(&machine,b,1);assert(cs_step(&machine));
    assert(cs_gate_value(&machine,oa[0])==1&&cs_gate_value(&machine,ob[0])==0);
    assert(cs_save(&machine,"cpusim-instances-test.bin"));assert(cs_load(&loaded,"cpusim-instances-test.bin"));
    assert(loaded.template_count==1&&loaded.instance_count==2&&loaded.gate_count==4);
    cs_set_input(&loaded,a,1);assert(cs_step(&loaded));assert(cs_gate_value(&loaded,oa[0])==0);
    assert(cs_reverse(&loaded));assert(cs_gate_value(&loaded,oa[0])==1);
    assert(cs_remove_gate(&loaded,oa[0]));assert(loaded.gate_count==3&&loaded.instances[0].active==0&&loaded.instances[1].active==1);
    assert(cs_save(&loaded,"cpusim-instances-test.bin"));CsSim after_remove;cs_init(&after_remove);assert(cs_load(&after_remove,"cpusim-instances-test.bin"));
    assert(after_remove.instances[0].active==0&&after_remove.instances[1].active==1&&after_remove.binding_count==2);
    assert(cs_remove_gate(&after_remove,2));assert(after_remove.template_count==0&&after_remove.template_gate_count==0);
    remove("cpusim-instances-test.bin");
}
static void test_custom_chip_copy_on_edit(){
 CsSim def,machine,edit;cs_init(&def);cs_init(&machine);cs_init(&edit);
 int pin=cs_add_gate(&def,CS_INPUT,0,0,"IN");
 int inv=cs_add_gate(&def,CS_NOT,40,0,"NOT");
 int out=cs_add_gate(&def,CS_OUTPUT,80,0,"OUT");
 assert(cs_connect(&def,pin,inv,0)&&cs_connect(&def,inv,out,0));
 int src=cs_add_gate(&machine,CS_INPUT,0,0,"SRC"),a[1],b[1];
 assert(cs_add_custom_chip(&machine,&def,100,0,"A",&src,1,a,1)==1);
 assert(cs_add_custom_chip(&machine,&def,100,60,"B",&src,1,b,1)==1);
 int mapped_in[1],mapped_out[1];
 assert(cs_copy_custom_chip_definition(&machine,0,&edit,mapped_in,1,mapped_out,1)==3);
 assert(mapped_in[0]==src&&mapped_out[0]==a[0]);
 /* Edit the private copy from inverter to buffer. */
 edit.gates[1].type=CS_OUTPUT;edit.gates[1].in_a=0;edit.gates[1].in_b=-1;
 edit.gates[2].type=CS_NOT;edit.gates[2].in_a=1;edit.gates[2].in_b=-1;
 /* The edited buffer definition is private until commit. Commit the same
    structure to B as well: both instances must converge on one template. */
 assert(cs_update_custom_chip_instance(&machine,0,&edit));
 assert(machine.template_count==2&&machine.instances[0].template_id!=machine.instances[1].template_id);
 CsSim edit_b;cs_init(&edit_b);int bi[1],bo[1];
 assert(cs_copy_custom_chip_definition(&machine,1,&edit_b,bi,1,bo,1)==3);
 edit_b.gates[1].type=CS_OUTPUT;edit_b.gates[1].in_a=0;edit_b.gates[1].in_b=-1;
 edit_b.gates[2].type=CS_NOT;edit_b.gates[2].in_a=1;edit_b.gates[2].in_b=-1;
 assert(cs_update_custom_chip_instance(&machine,1,&edit_b));
 assert(machine.instances[0].template_id==machine.instances[1].template_id);
 assert(machine.template_count==1&&machine.template_gate_count==3);
 cs_set_input(&machine,src,1);assert(cs_step(&machine));
 assert(cs_gate_value(&machine,a[0])==1&&cs_gate_value(&machine,b[0])==1);
}

static void test_chip_graph_equivalence_ignores_gate_order() {
    CsSim a,b,machine;cs_init(&a);cs_init(&b);cs_init(&machine);
    cs_add_gate(&a,CS_INPUT,0,0,"A");cs_add_gate(&a,CS_INPUT,0,40,"B");
    cs_add_gate(&a,CS_AND,60,0,"AND");cs_add_gate(&a,CS_OR,60,40,"OR");
    cs_add_gate(&a,CS_XOR,120,20,"XOR");cs_add_gate(&a,CS_OUTPUT,180,20,"OUT");
    a.gates[2].in_a=0;a.gates[2].in_b=1;
    a.gates[3].in_a=0;a.gates[3].in_b=1;
    a.gates[4].in_a=2;a.gates[4].in_b=3;a.gates[5].in_a=4;
    cs_add_gate(&b,CS_INPUT,0,0,"IN_A");cs_add_gate(&b,CS_INPUT,0,40,"IN_B");
    /* Same directed graph, but independent internal gates are reordered. */
    cs_add_gate(&b,CS_OR,60,40,"OR_RENAMED");cs_add_gate(&b,CS_AND,60,0,"AND_RENAMED");
    cs_add_gate(&b,CS_XOR,120,20,"XOR");cs_add_gate(&b,CS_OUTPUT,180,20,"OUT");
    b.gates[2].in_a=0;b.gates[2].in_b=1;
    b.gates[3].in_a=1;b.gates[3].in_b=0;
    b.gates[4].in_a=3;b.gates[4].in_b=2;b.gates[5].in_a=4;
    int src[2]={cs_add_gate(&machine,CS_INPUT,0,0,"SRC_A"),cs_add_gate(&machine,CS_INPUT,0,40,"SRC_B")};
    int oa[1],ob[1];
    assert(cs_add_custom_chip(&machine,&a,100,0,"A",src,2,oa,1)==1);
    assert(cs_add_custom_chip(&machine,&b,200,0,"B",src,2,ob,1)==1);
    assert(machine.template_count==1&&machine.template_gate_count==6);
}
static void test_chip_authoring_from_selection() {
 CsSim s;cs_init(&s);
 int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B");
 int g=cs_add_gate(&s,CS_AND,60,20,"AND"),o=cs_add_gate(&s,CS_OUTPUT,120,20,"OUT");
 assert(cs_connect(&s,a,g,0)&&cs_connect(&s,b,g,1)&&cs_connect(&s,g,o,0));
 int ids[]={a,b,g,o},outs[4];
 assert(cs_create_custom_chip_from_selection(&s,ids,4,240,20,"PAIR",outs,4)==1);
 assert(s.instance_count==1&&s.template_count==1&&outs[0]>=0);
 assert(s.gates[outs[0]].type==CS_CUSTOM&&cs_gate_instance(&s,outs[0])==0);
 assert(s.gates[outs[0]].x==360&&s.gates[outs[0]].y==40);
 int dup[4];assert(cs_duplicate_custom_chip_instance(&s,0,420,20,"PAIR_COPY",dup,4)==1);
 assert(s.instance_count==2&&s.template_count==1&&s.gates[dup[0]].type==CS_CUSTOM);
 assert(cs_gate_instance(&s,dup[0])==1);
 {int bad[]={a,g,o};assert(cs_create_custom_chip_from_selection(&s,bad,3,0,0,"BAD",dup,4)==0);}
}
static void test_custom_chip_input_remapping(){
 CsSim s,def;cs_init(&s);cs_init(&def);
 int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B");
 int di=cs_add_gate(&def,CS_INPUT,0,0,"IN"),dn=cs_add_gate(&def,CS_NOT,40,0,"NOT"),doo=cs_add_gate(&def,CS_OUTPUT,80,0,"OUT");
 assert(cs_connect(&def,di,dn,0)&&cs_connect(&def,dn,doo,0));
 int proxies[2];assert(cs_add_custom_chip(&s,&def,200,0,"INV",&a,1,proxies,2)==1);
 int iid=cs_gate_instance(&s,proxies[0]);assert(iid>=0&&cs_custom_chip_input_count(&s,iid)==1);
 assert(cs_custom_chip_input_source(&s,iid,0)==a);
 assert(cs_set_custom_chip_input_source(&s,iid,0,b));
 assert(cs_custom_chip_input_source(&s,iid,0)==b);
 cs_set_input(&s,a,0);cs_set_input(&s,b,1);assert(cs_step(&s));assert(cs_gate_value(&s,proxies[0])==0);
 assert(!cs_set_custom_chip_input_source(&s,iid,1,a));
 assert(!cs_set_custom_chip_input_source(&s,iid,0,proxies[0]));
 int downstream=cs_add_gate(&s,CS_NOT,280,0,"DOWNSTREAM");
 assert(cs_connect(&s,proxies[0],downstream,0));
 assert(!cs_set_custom_chip_input_source(&s,iid,0,downstream));
}

static void test_multi_output_nested_chip_selection_expands_siblings(){
 CsSim s,inner;cs_init(&s);cs_init(&inner);
 int pin=cs_add_gate(&inner,CS_INPUT,0,0,"IN");
 int inv=cs_add_gate(&inner,CS_NOT,40,0,"NOT");
 int out_direct=cs_add_gate(&inner,CS_OUTPUT,80,-20,"DIRECT");
 int out_inverted=cs_add_gate(&inner,CS_OUTPUT,80,20,"INVERTED");
 assert(cs_connect(&inner,pin,out_direct,0)&&cs_connect(&inner,pin,inv,0)&&cs_connect(&inner,inv,out_inverted,0));
 int source=cs_add_gate(&s,CS_INPUT,0,0,"SOURCE"),child[2];
 assert(cs_add_custom_chip(&s,&inner,100,0,"DUAL",&source,1,child,2)==2);
 int parent_out=cs_add_gate(&s,CS_OUTPUT,240,20,"PARENT_OUT");
 assert(cs_connect(&s,child[1],parent_out,0));
 int region[]={source,child[0],parent_out},parent[1];
 assert(cs_create_custom_chip_from_selection(&s,region,3,320,0,"PARENT",parent,1)==1);
 int iid=cs_gate_instance(&s,parent[0]);assert(iid>=0);
 assert(s.templates[s.instances[iid].template_id].gate_count==5);
 cs_set_input(&s,source,0);assert(cs_step(&s));assert(cs_gate_value(&s,parent[0])==1);
 cs_set_input(&s,source,1);assert(cs_step(&s));assert(cs_gate_value(&s,parent[0])==0);
}
static void test_nested_chip_selection_authoring(){
 CsSim s;cs_init(&s);
 CsSim inner;cs_init(&inner);
 int pin=cs_add_gate(&inner,CS_INPUT,0,0,"IN");
 int inv=cs_add_gate(&inner,CS_NOT,40,0,"NOT");
 int out=cs_add_gate(&inner,CS_OUTPUT,80,0,"OUT");
 assert(cs_connect(&inner,pin,inv,0)&&cs_connect(&inner,inv,out,0));
 int source=cs_add_gate(&s,CS_INPUT,0,0,"SOURCE"),inner_proxy[1];
 assert(cs_add_custom_chip(&s,&inner,100,0,"INNER",&source,1,inner_proxy,1)==1);
 int outer_out=cs_add_gate(&s,CS_OUTPUT,200,0,"OUTER_OUT");
 assert(cs_connect(&s,inner_proxy[0],outer_out,0));
 int region[]={source,inner_proxy[0],outer_out},outer_proxy[1];
 assert(cs_create_custom_chip_from_selection(&s,region,3,300,0,"OUTER",outer_proxy,1)==1);
 int outer_iid=cs_gate_instance(&s,outer_proxy[0]);
 assert(outer_iid>=0&&s.templates[s.instances[outer_iid].template_id].gate_count==3);
 cs_set_input(&s,source,0);assert(cs_step(&s));assert(cs_gate_value(&s,outer_proxy[0])==1);
 cs_set_input(&s,source,1);assert(cs_step(&s));assert(cs_gate_value(&s,outer_proxy[0])==0);
}
static void test_chip_instance_copy_on_edit_from_selection() {
 CsSim s;cs_init(&s);
 int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B");
 int andg=cs_add_gate(&s,CS_AND,60,20,"AND"),out=cs_add_gate(&s,CS_OUTPUT,120,20,"OUT");
 assert(cs_connect(&s,a,andg,0)&&cs_connect(&s,b,andg,1)&&cs_connect(&s,andg,out,0));
 int region[]={a,b,andg,out},proxies[4];assert(cs_create_custom_chip_from_selection(&s,region,4,240,20,"PAIR",proxies,4)==1);
 int second[4];assert(cs_duplicate_custom_chip_instance(&s,0,420,20,"PAIR2",second,4)==1);
 int c=cs_add_gate(&s,CS_INPUT,0,100,"C"),d=cs_add_gate(&s,CS_INPUT,0,140,"D");
 int org=cs_add_gate(&s,CS_OR,60,120,"OR"),oo=cs_add_gate(&s,CS_OUTPUT,120,120,"OUT2");
 assert(cs_connect(&s,c,org,0)&&cs_connect(&s,d,org,1)&&cs_connect(&s,org,oo,0));
 int replacement[]={c,d,org,oo};
 assert(cs_update_custom_chip_instance_from_selection(&s,0,replacement,4));
 assert(s.instances[0].template_id!=s.instances[1].template_id);
 assert(s.gates[proxies[0]].type==CS_CUSTOM&&cs_gate_instance(&s,proxies[0])==0);
 assert(cs_gate_instance(&s,second[0])==1);
}
static void test_nested_custom_chip_flattening(){
 CsSim inner,outer,machine,loaded;cs_init(&inner);cs_init(&outer);cs_init(&machine);cs_init(&loaded);
 int pin=cs_add_gate(&inner,CS_INPUT,0,0,"IN");
 int inv=cs_add_gate(&inner,CS_NOT,40,0,"NOT");
 int out=cs_add_gate(&inner,CS_OUTPUT,80,0,"OUT");
 assert(cs_connect(&inner,pin,inv,0)&&cs_connect(&inner,inv,out,0));
 int outer_in=cs_add_gate(&outer,CS_INPUT,0,0,"OUTER_IN"),inner_proxy[1];
 assert(cs_add_custom_chip(&outer,&inner,40,0,"INNER",&outer_in,1,inner_proxy,1)==1);
 int outer_out=cs_add_gate(&outer,CS_OUTPUT,160,0,"OUTER_OUT");
 assert(cs_connect(&outer,inner_proxy[0],outer_out,0));
 int source=cs_add_gate(&machine,CS_INPUT,0,0,"SOURCE"),result[1];
 assert(cs_add_custom_chip(&machine,&outer,200,0,"OUTER",&source,1,result,1)==1);
 assert(machine.template_count==1&&machine.templates[0].gate_count==3);
 cs_set_input(&machine,source,0);assert(cs_step(&machine));assert(cs_gate_value(&machine,result[0])==1);
 cs_set_input(&machine,source,1);assert(cs_step(&machine));assert(cs_gate_value(&machine,result[0])==0);
 assert(cs_save(&machine,"cpusim-nested-test.bin"));
 assert(cs_load(&loaded,"cpusim-nested-test.bin"));
 cs_set_input(&loaded,source,0);assert(cs_step(&loaded));assert(cs_gate_value(&loaded,result[0])==1);
 remove("cpusim-nested-test.bin");
}
static void test_instance_rejects_stateful_or_feedback_logic() {
    CsSim definition,machine;cs_init(&definition);cs_init(&machine);
    int pin=cs_add_gate(&definition,CS_INPUT,0,0,"IN");
    int inv=cs_add_gate(&definition,CS_NOT,60,0,"NOT");
    int inv2=cs_add_gate(&definition,CS_NOT,90,0,"NOT2");
    int out=cs_add_gate(&definition,CS_OUTPUT,120,0,"OUT");
    assert(cs_connect(&definition,pin,inv,0));assert(cs_connect(&definition,inv2,inv,0));
    assert(cs_connect(&definition,inv,inv2,0));assert(cs_connect(&definition,inv2,out,0));
    int source=cs_add_gate(&machine,CS_INPUT,0,0,"SOURCE"),outputs[1];
    assert(cs_add_custom_chip(&machine,&definition,0,0,"BAD",&source,1,outputs,1)==0);
    cs_init(&definition);
    cs_add_gate(&definition,CS_INPUT,0,0,"IN");cs_add_gate(&definition,CS_CLOCK,60,0,"CLOCK");cs_add_gate(&definition,CS_OUTPUT,120,0,"OUT");
    assert(cs_connect(&definition,1,2,0));
    assert(cs_add_custom_chip(&machine,&definition,0,0,"CLOCK",&source,1,outputs,1)==0);
}
static void test_engine_logic_fusion() {
    CsSim s;cs_init(&s);
    int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B");
    int ag=cs_add_gate(&s,CS_AND,60,20,"AND"),inv=cs_add_gate(&s,CS_NOT,120,20,"NOT"),out=cs_add_gate(&s,CS_OUTPUT,180,20,"OUT");
    assert(cs_connect(&s,a,ag,0)&&cs_connect(&s,b,ag,1)&&cs_connect(&s,ag,inv,0)&&cs_connect(&s,inv,out,0));
    cs_set_input(&s,a,1);cs_set_input(&s,b,1);assert(cs_step(&s));
    assert(cs_gate_value(&s,ag)==1&&cs_gate_value(&s,inv)==0&&cs_gate_value(&s,out)==0);
    cs_set_input(&s,b,0);assert(cs_step(&s));
    assert(cs_gate_value(&s,ag)==0&&cs_gate_value(&s,inv)==1&&cs_gate_value(&s,out)==1);
    assert(cs_reverse(&s));assert(cs_gate_value(&s,ag)==1&&cs_gate_value(&s,inv)==0);
}

static void test_template_compaction_allocation_failure_is_safe() {
    CsSim s, definition;
    cs_init(&s); cs_init(&definition);
    int in=cs_add_gate(&definition,CS_INPUT,0,0,"IN");
    int inv=cs_add_gate(&definition,CS_NOT,40,0,"NOT");
    int out=cs_add_gate(&definition,CS_OUTPUT,80,0,"OUT");
    assert(cs_connect(&definition,in,inv,0)&&cs_connect(&definition,inv,out,0));
    int source=cs_add_gate(&s,CS_INPUT,0,0,"SOURCE"),proxy[1];
    assert(cs_add_custom_chip(&s,&definition,100,0,"CHIP",&source,1,proxy,1)==1);
    int other_source=cs_add_gate(&s,CS_INPUT,0,40,"OTHER"),other_proxy[1];
    assert(cs_add_custom_chip(&s,&definition,100,40,"CHIP2",&other_source,1,other_proxy,1)==1);
    assert(s.instance_count==2 && s.template_count==1);
    CsMemoryStats stats; cs_memory_stats_get(&stats);
    cs_memory_set_limit(stats.current_bytes);
    /* Removing one instance must succeed even if optional pool compaction
       cannot obtain its temporary buffer. The surviving instance stays valid. */
    assert(cs_remove_gate(&s,proxy[0]));
    cs_memory_stats_get(&stats);
    assert(stats.limit_rejections>0);
    cs_memory_set_limit(0);
    assert(s.instances[1].active);
    cs_set_input(&s,other_source,0);assert(cs_step(&s));
    assert(cs_gate_value(&s,other_proxy[0])==1);
}

static void test_compact_capacity_field_guards() {
    /* These runtime boundaries complement the compile-time typedef guards:
       all persisted gate references and template offsets must fit their
       signed/unsigned compact storage fields. */
    assert(CS_MAX_GATES<=256);
    assert(CS_MAX_GATES<=32767);
    assert(CS_MAX_TEMPLATE_GATES<=65535);
    assert(CS_MAX_BINDINGS<=65535);
    assert(CS_MAX_GROUPS<=127);
    assert(CS_MAX_TEMPLATES<=32767);
    assert(CS_MAX_INSTANCES<=32767);
}

#include "sim.h"
#include "help.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static void test_profiling_and_optimization_levels() {
    CsSim s;cs_init(&s);
    int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B");
    int ag=cs_add_gate(&s,CS_AND,60,20,"AND"),inv=cs_add_gate(&s,CS_NOT,120,20,"NOT"),out=cs_add_gate(&s,CS_OUTPUT,180,20,"OUT");
    assert(cs_connect(&s,a,ag,0)&&cs_connect(&s,b,ag,1)&&cs_connect(&s,ag,inv,0)&&cs_connect(&s,inv,out,0));
    cs_set_input(&s,a,1);cs_set_input(&s,b,1);cs_set_profiling(&s,1);cs_profile_reset(&s);
    cs_set_optimization_level(&s,CS_OPTIMIZE_MINIMAL);assert(cs_run_ticks(&s,3));
    CsProfile p;assert(cs_profile_get(&s,&p));assert(p.ticks==3&&p.gates_evaluated>0&&p.logic_operations>0&&p.fused_operations==3);
    assert(cs_gate_value(&s,out)==0);
    cs_reset(&s);cs_set_input(&s,a,1);cs_set_input(&s,b,1);cs_profile_reset(&s);
    cs_set_optimization_level(&s,CS_OPTIMIZE_ADVANCED);assert(cs_run_ticks(&s,3));
    assert(cs_profile_get(&s,&p));assert(p.ticks==3&&p.plan_rebuilds==1&&p.fused_operations==3);
    assert(cs_gate_value(&s,out)==0);cs_set_optimization_level(&s,CS_OPTIMIZE_MINIMAL);
    assert(cs_optimization_level(&s)==CS_OPTIMIZE_MINIMAL);cs_set_profiling(&s,0);
}

static void test_advanced_redpiler_passes(){
 CsSim s;cs_init(&s);int in=cs_add_gate(&s,CS_INPUT,0,0,"IN");
 int and1=cs_add_gate(&s,CS_AND,40,0,"AND_A"),and2=cs_add_gate(&s,CS_AND,40,40,"AND_B");
 int id=cs_add_gate(&s,CS_OR,80,0,"IDENTITY"),xor_gate=cs_add_gate(&s,CS_XOR,80,40,"ZERO");
 int not1=cs_add_gate(&s,CS_NOT,120,0,"NOT_A"),not2=cs_add_gate(&s,CS_NOT,160,0,"NOT_B");
 int out0=cs_add_gate(&s,CS_OUTPUT,200,0,"OUT0"),out1=cs_add_gate(&s,CS_OUTPUT,200,40,"OUT1");
 assert(cs_connect(&s,in,and1,0)&&cs_connect(&s,in,and1,1)&&cs_connect(&s,in,and2,0)&&cs_connect(&s,in,and2,1));
 assert(cs_connect(&s,and1,id,0)&&cs_connect(&s,and1,id,1)&&cs_connect(&s,in,xor_gate,0)&&cs_connect(&s,in,xor_gate,1));
 assert(cs_connect(&s,in,not1,0)&&cs_connect(&s,not1,not2,0)&&cs_connect(&s,id,out0,0)&&cs_connect(&s,xor_gate,out1,0));
 int a=cs_add_gate(&s,CS_INPUT,0,80,"A"),b=cs_add_gate(&s,CS_INPUT,0,120,"B");
 int cse1=cs_add_gate(&s,CS_AND,80,80,"CSE1"),cse2=cs_add_gate(&s,CS_AND,80,120,"CSE2");
 int nand=cs_add_gate(&s,CS_NAND,120,80,"NAND_SELF"),nor=cs_add_gate(&s,CS_NOR,120,120,"NOR_SELF");
 int constpass=cs_add_gate(&s,CS_OR,160,80,"CONST_PASS");
 assert(cs_connect(&s,a,cse1,0)&&cs_connect(&s,b,cse1,1)&&cs_connect(&s,a,cse2,0)&&cs_connect(&s,b,cse2,1));
 assert(cs_connect(&s,in,nand,0)&&cs_connect(&s,in,nand,1)&&cs_connect(&s,in,nor,0)&&cs_connect(&s,in,nor,1));
 assert(cs_connect(&s,xor_gate,constpass,0)&&cs_connect(&s,b,constpass,1));
 cs_set_input(&s,a,1);cs_set_input(&s,b,1);
 cs_set_input(&s,in,1);cs_set_profiling(&s,1);cs_profile_reset(&s);cs_set_optimization_level(&s,CS_OPTIMIZE_ADVANCED);assert(cs_step(&s));
 assert(cs_gate_value(&s,and1)==1&&cs_gate_value(&s,and2)==1&&cs_gate_value(&s,id)==1&&cs_gate_value(&s,xor_gate)==0);
 assert(cs_gate_value(&s,not1)==0&&cs_gate_value(&s,not2)==1&&cs_gate_value(&s,out0)==1&&cs_gate_value(&s,out1)==0);
 assert(s.optimized_kind[and2]==1&&s.optimized_kind[xor_gate]==2&&s.optimized_kind[not2]==1&&s.optimized_kind[cse2]==1&&s.optimized_kind[nand]==3&&s.optimized_kind[nor]==3&&s.optimized_kind[constpass]==1);
 assert(cs_gate_value(&s,cse1)==1&&cs_gate_value(&s,cse2)==1&&cs_gate_value(&s,nand)==0&&cs_gate_value(&s,nor)==0&&cs_gate_value(&s,constpass)==1);
 CsProfile profile;assert(cs_profile_get(&s,&profile));assert(profile.plan_rebuilds==1&&profile.optimized_nodes>0&&profile.constant_folds>0&&profile.coalesced_nodes>0);
}

static void test_optimizer_analysis_report(){
 CsSim s;cs_init(&s);int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),z=cs_add_gate(&s,CS_INPUT,0,40,"B");
 int b=cs_add_gate(&s,CS_AND,40,0,"AND"),c=cs_add_gate(&s,CS_AND,80,0,"AND_COPY");
 assert(cs_connect(&s,a,b,0)&&cs_connect(&s,z,b,1)&&cs_connect(&s,a,c,0)&&cs_connect(&s,z,c,1));
 cs_set_optimization_level(&s,CS_OPTIMIZE_ADVANCED);char report[4096];
 int n=cs_optimizer_report(&s,report,sizeof(report));
 assert(n>0&&strstr(report,"Level: Advanced")&&strstr(report,"Aliases / coalesced: 1"));
 assert(strstr(report,"Gate 3 (AND_COPY): alias / equivalent logic -> gate 2"));
 assert(strstr(report,"dead-gate pruning"));
 char small[8];n=cs_optimizer_report(&s,small,sizeof(small));assert(n>=7&&small[7]==0);
 cs_set_optimization_level(&s,CS_OPTIMIZE_MINIMAL);n=cs_optimizer_report(&s,report,sizeof(report));
 assert(n>0&&strstr(report,"Level: Minimal"));
}
static void test_connection_link_normalization(){
 CsSim s;cs_init(&s);int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B"),o=cs_add_gate(&s,CS_OUTPUT,80,0,"OUT");
 assert(cs_connect(&s,a,o,0));assert(cs_wire_count(&s)==1);
 assert(cs_connect(&s,a,o,0));assert(cs_wire_count(&s)==1);
 assert(cs_connect(&s,b,o,0));assert(cs_wire_count(&s)==1);
 assert(s.gates[o].in_a==b&&s.wires[0].from==b);
}

static void test_logic_and_reverse() {
    CsSim s; cs_init(&s);
    int a=cs_add_gate(&s,CS_INPUT,0,0,"A");
    int b=cs_add_gate(&s,CS_INPUT,0,40,"B");
    int g=cs_add_gate(&s,CS_AND,80,20,"AND");
    int o=cs_add_gate(&s,CS_OUTPUT,160,20,"OUT");
    assert(cs_connect(&s,a,g,0)); assert(cs_connect(&s,b,g,1));
    assert(cs_connect(&s,g,o,0));
    cs_set_input(&s,a,1); cs_set_input(&s,b,1); cs_step(&s);
    assert(cs_gate_value(&s,o)==1);
    cs_set_input(&s,b,0); cs_step(&s);
    assert(cs_gate_value(&s,o)==0);
    assert(cs_reverse(&s));
    assert(cs_gate_value(&s,o)==1 && cs_ticks(&s)==1);
}


static void test_custom_chip_instance_capacity(){
 CsSim s,d;cs_init(&s);cs_init(&d);
 int input=cs_add_gate(&s,CS_INPUT,0,0,"IN");
 int di=cs_add_gate(&d,CS_INPUT,0,0,"IN"),doo=cs_add_gate(&d,CS_OUTPUT,40,0,"OUT");
 assert(cs_connect(&d,di,doo,0));
 int outputs[1];
 for(int i=0;i<80;i++){
  int made=cs_add_custom_chip(&s,&d,80+(i%10)*60,(i/10)*40,"REUSE",&input,1,outputs,1);
  assert(made==1);
  assert(s.instance_count==i+1);
  assert(s.template_count==1);
 }
 assert(s.gate_count==81&&s.template_gate_count==2&&s.binding_count==160);
}
static void test_widened_custom_chip_binding_pool(){
 CsSim s,d,loaded;cs_init(&s);cs_init(&d);cs_init(&loaded);
 int source=cs_add_gate(&s,CS_INPUT,0,0,"SOURCE");
 int inputs[CS_MAX_GATES],outputs[1];
 for(int i=0;i<CS_MAX_GATES-1;i++)inputs[i]=cs_add_gate(&d,CS_INPUT,0,i*2,"PIN");
 int out=cs_add_gate(&d,CS_OUTPUT,100,0,"OUT");
 assert(out==CS_MAX_GATES-1);
 assert(cs_connect(&d,0,out,0));
 for(int i=0;i<CS_MAX_GATES-1;i++)inputs[i]=source;
 for(int i=0;i<CS_MAX_INSTANCES;i++){
  assert(cs_add_custom_chip(&s,&d,200+(i%8)*40,(i/8)*40,"WIDE",inputs,CS_MAX_GATES-1,outputs,1)==1);
 }
 assert(s.instance_count==CS_MAX_INSTANCES);
 assert(s.template_gate_count==CS_MAX_GATES);
 assert(s.binding_count==CS_MAX_BINDINGS);
 assert(cs_save(&s,"cpusim-wide-bindings-test.bin"));
 assert(cs_load(&loaded,"cpusim-wide-bindings-test.bin"));
 assert(loaded.binding_count==CS_MAX_BINDINGS);
 assert(loaded.instances[CS_MAX_INSTANCES-1].binding_offset+
        loaded.instances[CS_MAX_INSTANCES-1].input_count+
        loaded.instances[CS_MAX_INSTANCES-1].output_count==CS_MAX_BINDINGS);
 remove("cpusim-wide-bindings-test.bin");

 /* Three structurally distinct full-size definitions force template offsets
    beyond 255 while preserving the 128-gate local template address space. */
 CsSim many,definition,restored;cs_init(&many);cs_init(&definition);cs_init(&restored);
 int shared=cs_add_gate(&many,CS_INPUT,0,0,"SHARED");
 for(int variant=0;variant<3;variant++){
  cs_init(&definition);
  for(int pin=0;pin<CS_MAX_GATES-1;pin++)
   assert(cs_add_gate(&definition,CS_INPUT,0,pin*2,"PIN")>=0);
  int result=cs_add_gate(&definition,CS_OUTPUT,100,0,"RESULT");
  assert(result==CS_MAX_GATES-1);
  assert(cs_connect(&definition,variant,result,0));
  int sources[CS_MAX_GATES-1],proxy[1];
  for(int pin=0;pin<CS_MAX_GATES-1;pin++)sources[pin]=shared;
  assert(cs_add_custom_chip(&many,&definition,200+variant*80,0,"VARIANT",sources,
                            CS_MAX_GATES-1,proxy,1)==1);
 }
 assert(many.template_count==3&&many.template_gate_count==3*CS_MAX_GATES);
 assert(many.templates[2].gate_offset==2*CS_MAX_GATES);
 assert(cs_save(&many,"cpusim-wide-template-offset-test.bin"));
 assert(cs_load(&restored,"cpusim-wide-template-offset-test.bin"));
 assert(restored.templates[2].gate_offset==2*CS_MAX_GATES);
 remove("cpusim-wide-template-offset-test.bin");
}
static void test_nested_visual_groups() {
    CsSim s,loaded;cs_init(&s);cs_init(&loaded);
    int a=cs_add_gate(&s,CS_INPUT,0,0,"A");
    int b=cs_add_gate(&s,CS_NOT,80,0,"B");
    int c=cs_add_gate(&s,CS_OUTPUT,160,0,"C");
    int innerIds[2]={a,b};int inner=cs_create_group(&s,innerIds,2,"INNER");
    assert(inner==0&&cs_gate_group(&s,a)==inner);
    int outerIds[2]={a,b};int outer=cs_create_group(&s,outerIds,2,"OUTER");
    assert(outer==1&&cs_group_parent(&s,outer)==inner);
    int nested=cs_create_group(&s,outerIds,2,"NESTED");
    assert(nested==2&&cs_group_parent(&s,nested)==outer);
    assert(cs_save(&s,"cpusim-groups-test.bin"));
    assert(cs_load(&loaded,"cpusim-groups-test.bin"));
    assert(cs_group_count(&loaded)==3&&cs_gate_group(&loaded,a)==nested);
    int l,t,r,bottom;assert(cs_group_bounds(&loaded,outer,&l,&t,&r,&bottom));
    assert(l<=-42&&r>=122);
    assert(cs_ungroup(&loaded,outer));
    assert(cs_group_parent(&loaded,nested)==inner);
    remove("cpusim-groups-test.bin");
}

static void test_full_reverse_history() {
    CsSim s; cs_init(&s);
    int input=cs_add_gate(&s,CS_INPUT,0,0,"HISTORY");
    for(int i=0;i<CS_HISTORY;i++){cs_set_input(&s,input,i&1);assert(cs_step(&s));}
    for(int i=CS_HISTORY-1;i>=0;i--){assert(cs_reverse(&s));assert(cs_gate_value(&s,input)==(unsigned char)(i&1));}
    assert(!cs_reverse(&s));
}

static void test_shared_custom_chip_instances() {
    CsSim definition,machine,loaded;cs_init(&definition);cs_init(&machine);cs_init(&loaded);
    int pin=cs_add_gate(&definition,CS_INPUT,0,0,"IN");
    int inv=cs_add_gate(&definition,CS_NOT,60,0,"NOT");
    int out=cs_add_gate(&definition,CS_OUTPUT,120,0,"OUT");
    assert(cs_connect(&definition,pin,inv,0));assert(cs_connect(&definition,inv,out,0));
    int a=cs_add_gate(&machine,CS_INPUT,0,0,"A"),b=cs_add_gate(&machine,CS_INPUT,0,40,"B");
    int oa[1]={-1},ob[1]={-1};
    assert(cs_add_custom_chip(&machine,&definition,100,0,"INV_A",&a,1,oa,1)==1);
    assert(cs_add_custom_chip(&machine,&definition,100,60,"INV_B",&b,1,ob,1)==1);
    assert(machine.template_count==1&&machine.instance_count==2);
    assert(machine.template_gate_count==3&&machine.gate_count==4);
    assert(cs_gate(&machine,oa[0])->type==CS_CUSTOM&&cs_gate(&machine,ob[0])->type==CS_CUSTOM);
    cs_set_input(&machine,a,0);cs_set_input(&machine,b,1);assert(cs_step(&machine));
    assert(cs_gate_value(&machine,oa[0])==1&&cs_gate_value(&machine,ob[0])==0);
    assert(cs_save(&machine,"cpusim-instances-test.bin"));assert(cs_load(&loaded,"cpusim-instances-test.bin"));
    assert(loaded.template_count==1&&loaded.instance_count==2&&loaded.gate_count==4);
    cs_set_input(&loaded,a,1);assert(cs_step(&loaded));assert(cs_gate_value(&loaded,oa[0])==0);
    assert(cs_reverse(&loaded));assert(cs_gate_value(&loaded,oa[0])==1);
    assert(cs_remove_gate(&loaded,oa[0]));assert(loaded.gate_count==3&&loaded.instances[0].active==0&&loaded.instances[1].active==1);
    assert(cs_save(&loaded,"cpusim-instances-test.bin"));CsSim after_remove;cs_init(&after_remove);assert(cs_load(&after_remove,"cpusim-instances-test.bin"));
    assert(after_remove.instances[0].active==0&&after_remove.instances[1].active==1&&after_remove.binding_count==2);
    assert(cs_remove_gate(&after_remove,2));assert(after_remove.template_count==0&&after_remove.template_gate_count==0);
    remove("cpusim-instances-test.bin");
}
static void test_custom_chip_copy_on_edit(){
 CsSim def,machine,edit;cs_init(&def);cs_init(&machine);cs_init(&edit);
 int pin=cs_add_gate(&def,CS_INPUT,0,0,"IN");
 int inv=cs_add_gate(&def,CS_NOT,40,0,"NOT");
 int out=cs_add_gate(&def,CS_OUTPUT,80,0,"OUT");
 assert(cs_connect(&def,pin,inv,0)&&cs_connect(&def,inv,out,0));
 int src=cs_add_gate(&machine,CS_INPUT,0,0,"SRC"),a[1],b[1];
 assert(cs_add_custom_chip(&machine,&def,100,0,"A",&src,1,a,1)==1);
 assert(cs_add_custom_chip(&machine,&def,100,60,"B",&src,1,b,1)==1);
 int mapped_in[1],mapped_out[1];
 assert(cs_copy_custom_chip_definition(&machine,0,&edit,mapped_in,1,mapped_out,1)==3);
 assert(mapped_in[0]==src&&mapped_out[0]==a[0]);
 /* Edit the private copy from inverter to buffer. */
 edit.gates[1].type=CS_OUTPUT;edit.gates[1].in_a=0;edit.gates[1].in_b=-1;
 edit.gates[2].type=CS_NOT;edit.gates[2].in_a=1;edit.gates[2].in_b=-1;
 /* The edited buffer definition is private until commit. Commit the same
    structure to B as well: both instances must converge on one template. */
 assert(cs_update_custom_chip_instance(&machine,0,&edit));
 assert(machine.template_count==2&&machine.instances[0].template_id!=machine.instances[1].template_id);
 CsSim edit_b;cs_init(&edit_b);int bi[1],bo[1];
 assert(cs_copy_custom_chip_definition(&machine,1,&edit_b,bi,1,bo,1)==3);
 edit_b.gates[1].type=CS_OUTPUT;edit_b.gates[1].in_a=0;edit_b.gates[1].in_b=-1;
 edit_b.gates[2].type=CS_NOT;edit_b.gates[2].in_a=1;edit_b.gates[2].in_b=-1;
 assert(cs_update_custom_chip_instance(&machine,1,&edit_b));
 assert(machine.instances[0].template_id==machine.instances[1].template_id);
 assert(machine.template_count==1&&machine.template_gate_count==3);
 cs_set_input(&machine,src,1);assert(cs_step(&machine));
 assert(cs_gate_value(&machine,a[0])==1&&cs_gate_value(&machine,b[0])==1);
}

static void test_chip_graph_equivalence_ignores_gate_order() {
    CsSim a,b,machine;cs_init(&a);cs_init(&b);cs_init(&machine);
    cs_add_gate(&a,CS_INPUT,0,0,"A");cs_add_gate(&a,CS_INPUT,0,40,"B");
    cs_add_gate(&a,CS_AND,60,0,"AND");cs_add_gate(&a,CS_OR,60,40,"OR");
    cs_add_gate(&a,CS_XOR,120,20,"XOR");cs_add_gate(&a,CS_OUTPUT,180,20,"OUT");
    a.gates[2].in_a=0;a.gates[2].in_b=1;
    a.gates[3].in_a=0;a.gates[3].in_b=1;
    a.gates[4].in_a=2;a.gates[4].in_b=3;a.gates[5].in_a=4;
    cs_add_gate(&b,CS_INPUT,0,0,"IN_A");cs_add_gate(&b,CS_INPUT,0,40,"IN_B");
    /* Same directed graph, but independent internal gates are reordered. */
    cs_add_gate(&b,CS_OR,60,40,"OR_RENAMED");cs_add_gate(&b,CS_AND,60,0,"AND_RENAMED");
    cs_add_gate(&b,CS_XOR,120,20,"XOR");cs_add_gate(&b,CS_OUTPUT,180,20,"OUT");
    b.gates[2].in_a=0;b.gates[2].in_b=1;
    b.gates[3].in_a=1;b.gates[3].in_b=0;
    b.gates[4].in_a=3;b.gates[4].in_b=2;b.gates[5].in_a=4;
    int src[2]={cs_add_gate(&machine,CS_INPUT,0,0,"SRC_A"),cs_add_gate(&machine,CS_INPUT,0,40,"SRC_B")};
    int oa[1],ob[1];
    assert(cs_add_custom_chip(&machine,&a,100,0,"A",src,2,oa,1)==1);
    assert(cs_add_custom_chip(&machine,&b,200,0,"B",src,2,ob,1)==1);
    assert(machine.template_count==1&&machine.template_gate_count==6);
}
static void test_chip_authoring_from_selection() {
 CsSim s;cs_init(&s);
 int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B");
 int g=cs_add_gate(&s,CS_AND,60,20,"AND"),o=cs_add_gate(&s,CS_OUTPUT,120,20,"OUT");
 assert(cs_connect(&s,a,g,0)&&cs_connect(&s,b,g,1)&&cs_connect(&s,g,o,0));
 int ids[]={a,b,g,o},outs[4];
 assert(cs_create_custom_chip_from_selection(&s,ids,4,240,20,"PAIR",outs,4)==1);
 assert(s.instance_count==1&&s.template_count==1&&outs[0]>=0);
 assert(s.gates[outs[0]].type==CS_CUSTOM&&cs_gate_instance(&s,outs[0])==0);
 assert(s.gates[outs[0]].x==360&&s.gates[outs[0]].y==40);
 int dup[4];assert(cs_duplicate_custom_chip_instance(&s,0,420,20,"PAIR_COPY",dup,4)==1);
 assert(s.instance_count==2&&s.template_count==1&&s.gates[dup[0]].type==CS_CUSTOM);
 assert(cs_gate_instance(&s,dup[0])==1);
 {int bad[]={a,g,o};assert(cs_create_custom_chip_from_selection(&s,bad,3,0,0,"BAD",dup,4)==0);}
}
static void test_custom_chip_input_remapping(){
 CsSim s,def;cs_init(&s);cs_init(&def);
 int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B");
 int di=cs_add_gate(&def,CS_INPUT,0,0,"IN"),dn=cs_add_gate(&def,CS_NOT,40,0,"NOT"),doo=cs_add_gate(&def,CS_OUTPUT,80,0,"OUT");
 assert(cs_connect(&def,di,dn,0)&&cs_connect(&def,dn,doo,0));
 int proxies[2];assert(cs_add_custom_chip(&s,&def,200,0,"INV",&a,1,proxies,2)==1);
 int iid=cs_gate_instance(&s,proxies[0]);assert(iid>=0&&cs_custom_chip_input_count(&s,iid)==1);
 assert(cs_custom_chip_input_source(&s,iid,0)==a);
 assert(cs_set_custom_chip_input_source(&s,iid,0,b));
 assert(cs_custom_chip_input_source(&s,iid,0)==b);
 cs_set_input(&s,a,0);cs_set_input(&s,b,1);assert(cs_step(&s));assert(cs_gate_value(&s,proxies[0])==0);
 assert(!cs_set_custom_chip_input_source(&s,iid,1,a));
 assert(!cs_set_custom_chip_input_source(&s,iid,0,proxies[0]));
 int downstream=cs_add_gate(&s,CS_NOT,280,0,"DOWNSTREAM");
 assert(cs_connect(&s,proxies[0],downstream,0));
 assert(!cs_set_custom_chip_input_source(&s,iid,0,downstream));
}

static void test_multi_output_nested_chip_selection_expands_siblings(){
 CsSim s,inner;cs_init(&s);cs_init(&inner);
 int pin=cs_add_gate(&inner,CS_INPUT,0,0,"IN");
 int inv=cs_add_gate(&inner,CS_NOT,40,0,"NOT");
 int out_direct=cs_add_gate(&inner,CS_OUTPUT,80,-20,"DIRECT");
 int out_inverted=cs_add_gate(&inner,CS_OUTPUT,80,20,"INVERTED");
 assert(cs_connect(&inner,pin,out_direct,0)&&cs_connect(&inner,pin,inv,0)&&cs_connect(&inner,inv,out_inverted,0));
 int source=cs_add_gate(&s,CS_INPUT,0,0,"SOURCE"),child[2];
 assert(cs_add_custom_chip(&s,&inner,100,0,"DUAL",&source,1,child,2)==2);
 int parent_out=cs_add_gate(&s,CS_OUTPUT,240,20,"PARENT_OUT");
 assert(cs_connect(&s,child[1],parent_out,0));
 int region[]={source,child[0],parent_out},parent[1];
 assert(cs_create_custom_chip_from_selection(&s,region,3,320,0,"PARENT",parent,1)==1);
 int iid=cs_gate_instance(&s,parent[0]);assert(iid>=0);
 assert(s.templates[s.instances[iid].template_id].gate_count==5);
 cs_set_input(&s,source,0);assert(cs_step(&s));assert(cs_gate_value(&s,parent[0])==1);
 cs_set_input(&s,source,1);assert(cs_step(&s));assert(cs_gate_value(&s,parent[0])==0);
}
static void test_nested_chip_selection_authoring(){
 CsSim s;cs_init(&s);
 CsSim inner;cs_init(&inner);
 int pin=cs_add_gate(&inner,CS_INPUT,0,0,"IN");
 int inv=cs_add_gate(&inner,CS_NOT,40,0,"NOT");
 int out=cs_add_gate(&inner,CS_OUTPUT,80,0,"OUT");
 assert(cs_connect(&inner,pin,inv,0)&&cs_connect(&inner,inv,out,0));
 int source=cs_add_gate(&s,CS_INPUT,0,0,"SOURCE"),inner_proxy[1];
 assert(cs_add_custom_chip(&s,&inner,100,0,"INNER",&source,1,inner_proxy,1)==1);
 int outer_out=cs_add_gate(&s,CS_OUTPUT,200,0,"OUTER_OUT");
 assert(cs_connect(&s,inner_proxy[0],outer_out,0));
 int region[]={source,inner_proxy[0],outer_out},outer_proxy[1];
 assert(cs_create_custom_chip_from_selection(&s,region,3,300,0,"OUTER",outer_proxy,1)==1);
 int outer_iid=cs_gate_instance(&s,outer_proxy[0]);
 assert(outer_iid>=0&&s.templates[s.instances[outer_iid].template_id].gate_count==3);
 cs_set_input(&s,source,0);assert(cs_step(&s));assert(cs_gate_value(&s,outer_proxy[0])==1);
 cs_set_input(&s,source,1);assert(cs_step(&s));assert(cs_gate_value(&s,outer_proxy[0])==0);
}
static void test_chip_instance_copy_on_edit_from_selection() {
 CsSim s;cs_init(&s);
 int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B");
 int andg=cs_add_gate(&s,CS_AND,60,20,"AND"),out=cs_add_gate(&s,CS_OUTPUT,120,20,"OUT");
 assert(cs_connect(&s,a,andg,0)&&cs_connect(&s,b,andg,1)&&cs_connect(&s,andg,out,0));
 int region[]={a,b,andg,out},proxies[4];assert(cs_create_custom_chip_from_selection(&s,region,4,240,20,"PAIR",proxies,4)==1);
 int second[4];assert(cs_duplicate_custom_chip_instance(&s,0,420,20,"PAIR2",second,4)==1);
 int c=cs_add_gate(&s,CS_INPUT,0,100,"C"),d=cs_add_gate(&s,CS_INPUT,0,140,"D");
 int org=cs_add_gate(&s,CS_OR,60,120,"OR"),oo=cs_add_gate(&s,CS_OUTPUT,120,120,"OUT2");
 assert(cs_connect(&s,c,org,0)&&cs_connect(&s,d,org,1)&&cs_connect(&s,org,oo,0));
 int replacement[]={c,d,org,oo};
 assert(cs_update_custom_chip_instance_from_selection(&s,0,replacement,4));
 assert(s.instances[0].template_id!=s.instances[1].template_id);
 assert(s.gates[proxies[0]].type==CS_CUSTOM&&cs_gate_instance(&s,proxies[0])==0);
 assert(cs_gate_instance(&s,second[0])==1);
}
static void test_nested_custom_chip_flattening(){
 CsSim inner,outer,machine,loaded;cs_init(&inner);cs_init(&outer);cs_init(&machine);cs_init(&loaded);
 int pin=cs_add_gate(&inner,CS_INPUT,0,0,"IN");
 int inv=cs_add_gate(&inner,CS_NOT,40,0,"NOT");
 int out=cs_add_gate(&inner,CS_OUTPUT,80,0,"OUT");
 assert(cs_connect(&inner,pin,inv,0)&&cs_connect(&inner,inv,out,0));
 int outer_in=cs_add_gate(&outer,CS_INPUT,0,0,"OUTER_IN"),inner_proxy[1];
 assert(cs_add_custom_chip(&outer,&inner,40,0,"INNER",&outer_in,1,inner_proxy,1)==1);
 int outer_out=cs_add_gate(&outer,CS_OUTPUT,160,0,"OUTER_OUT");
 assert(cs_connect(&outer,inner_proxy[0],outer_out,0));
 int source=cs_add_gate(&machine,CS_INPUT,0,0,"SOURCE"),result[1];
 assert(cs_add_custom_chip(&machine,&outer,200,0,"OUTER",&source,1,result,1)==1);
 assert(machine.template_count==1&&machine.templates[0].gate_count==3);
 cs_set_input(&machine,source,0);assert(cs_step(&machine));assert(cs_gate_value(&machine,result[0])==1);
 cs_set_input(&machine,source,1);assert(cs_step(&machine));assert(cs_gate_value(&machine,result[0])==0);
 assert(cs_save(&machine,"cpusim-nested-test.bin"));
 assert(cs_load(&loaded,"cpusim-nested-test.bin"));
 cs_set_input(&loaded,source,0);assert(cs_step(&loaded));assert(cs_gate_value(&loaded,result[0])==1);
 remove("cpusim-nested-test.bin");
}
static void test_instance_rejects_stateful_or_feedback_logic() {
    CsSim definition,machine;cs_init(&definition);cs_init(&machine);
    int pin=cs_add_gate(&definition,CS_INPUT,0,0,"IN");
    int inv=cs_add_gate(&definition,CS_NOT,60,0,"NOT");
    int inv2=cs_add_gate(&definition,CS_NOT,90,0,"NOT2");
    int out=cs_add_gate(&definition,CS_OUTPUT,120,0,"OUT");
    assert(cs_connect(&definition,pin,inv,0));assert(cs_connect(&definition,inv2,inv,0));
    assert(cs_connect(&definition,inv,inv2,0));assert(cs_connect(&definition,inv2,out,0));
    int source=cs_add_gate(&machine,CS_INPUT,0,0,"SOURCE"),outputs[1];
    assert(cs_add_custom_chip(&machine,&definition,0,0,"BAD",&source,1,outputs,1)==0);
    cs_init(&definition);
    cs_add_gate(&definition,CS_INPUT,0,0,"IN");cs_add_gate(&definition,CS_CLOCK,60,0,"CLOCK");cs_add_gate(&definition,CS_OUTPUT,120,0,"OUT");
    assert(cs_connect(&definition,1,2,0));
    assert(cs_add_custom_chip(&machine,&definition,0,0,"CLOCK",&source,1,outputs,1)==0);
}
static void test_engine_logic_fusion() {
    CsSim s;cs_init(&s);
    int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B");
    int ag=cs_add_gate(&s,CS_AND,60,20,"AND"),inv=cs_add_gate(&s,CS_NOT,120,20,"NOT"),out=cs_add_gate(&s,CS_OUTPUT,180,20,"OUT");
    assert(cs_connect(&s,a,ag,0)&&cs_connect(&s,b,ag,1)&&cs_connect(&s,ag,inv,0)&&cs_connect(&s,inv,out,0));
    cs_set_input(&s,a,1);cs_set_input(&s,b,1);assert(cs_step(&s));
    assert(cs_gate_value(&s,ag)==1&&cs_gate_value(&s,inv)==0&&cs_gate_value(&s,out)==0);
    cs_set_input(&s,b,0);assert(cs_step(&s));
    assert(cs_gate_value(&s,ag)==0&&cs_gate_value(&s,inv)==1&&cs_gate_value(&s,out)==1);
    assert(cs_reverse(&s));assert(cs_gate_value(&s,ag)==1&&cs_gate_value(&s,inv)==0);
}

static void test_widened_gate_and_wire_indices() {
    CsSim s, restored; cs_init(&s); cs_init(&restored);
    int previous=cs_add_gate(&s,CS_INPUT,0,0,"SOURCE");
    assert(previous==0);
    for(int i=1;i<CS_MAX_GATES-1;i++){
        int gate=cs_add_gate(&s,CS_NOT,i*2,0,"INVERT");
        assert(gate==i);
        assert(cs_connect(&s,previous,gate,0));
        previous=gate;
    }
    int output=cs_add_gate(&s,CS_OUTPUT,(CS_MAX_GATES-1)*2,0,"OUTPUT");
    assert(output==CS_MAX_GATES-1);
    assert(cs_connect(&s,previous,output,0));
    assert(s.gate_count==CS_MAX_GATES);
    assert(s.wire_count==CS_MAX_GATES-1);
    assert(cs_add_gate(&s,CS_AND,0,0,"OVERFLOW")==-1);
    cs_set_input(&s,0,1);
    cs_set_optimization_level(&s,CS_OPTIMIZE_ADVANCED);
    assert(cs_step(&s));
    assert(cs_gate_value(&s,output)==1);
    assert(cs_save(&s,"cpusim-wide-index-test.bin"));
    assert(cs_load(&restored,"cpusim-wide-index-test.bin"));
    assert(restored.gate_count==CS_MAX_GATES&&restored.wire_count==CS_MAX_GATES-1);
    assert(cs_gate(&restored,output)->in_a==CS_MAX_GATES-2);
    remove("cpusim-wide-index-test.bin");
}


/* PSP-1000 has 32 MiB physical RAM; reserve 24 MiB for the simulator working set.
   Keep one core state bounded and exercise its
   largest fixed pools without placing CsSim objects on the test stack. */
static void test_psp1000_core_memory_envelope(){
    assert(CS_MEMORY_BUDGET_BYTES==24u*1024u*1024u);
    assert(CS_MEMORY_TARGET_BYTES<CS_MEMORY_WARNING_BYTES);
    assert(CS_MEMORY_WARNING_BYTES<CS_MEMORY_BUDGET_BYTES);
    assert(sizeof(CsSim)<=160u*1024u);
    CsSim *s=(CsSim*)malloc(sizeof(CsSim));
    CsSim *loaded=(CsSim*)malloc(sizeof(CsSim));
    assert(s&&loaded);
    cs_init(s);cs_init(loaded);
    int previous=cs_add_gate(s,CS_INPUT,0,0,"SOURCE");
    for(int i=1;i<CS_MAX_GATES-1;i++){
        int gate=cs_add_gate(s,CS_NOT,i*2,0,"STRESS");
        assert(gate==i&&cs_connect(s,previous,gate,0));
        previous=gate;
    }
    int output=cs_add_gate(s,CS_OUTPUT,600,0,"OUTPUT");
    assert(output==CS_MAX_GATES-1&&cs_connect(s,previous,output,0));
    assert(s->gate_count==CS_MAX_GATES&&s->wire_count==CS_MAX_GATES-1);
    uint8_t gate_flags[CS_MAX_GATES],wire_flags[CS_MAX_WIRES];
    assert(cs_trace_wire_compute(s,s->wire_count-1,gate_flags,CS_MAX_GATES,
                                 wire_flags,CS_MAX_WIRES));
    assert(wire_flags[s->wire_count-1]&4);
    cs_set_input(s,0,1);
    cs_set_optimization_level(s,CS_OPTIMIZE_ADVANCED);
    assert(cs_run_ticks(s,CS_HISTORY+8));
    assert(cs_gate_value(s,output)==1);
    assert(cs_save(s,"cpusim-psp1000-capacity.bin"));
    assert(cs_load(loaded,"cpusim-psp1000-capacity.bin"));
    assert(loaded->gate_count==CS_MAX_GATES&&loaded->wire_count==CS_MAX_GATES-1);
    assert(cs_gate_value(loaded,output)==1);
    remove("cpusim-psp1000-capacity.bin");
    free(loaded);free(s);
}

static void test_compact_coordinate_bounds() {
    CsSim s;cs_init(&s);
    assert(cs_add_gate(&s,CS_AND,32768,0,"BAD")==-1);
    int g=cs_add_gate(&s,CS_AND,32767,-32768,"EDGE");
    assert(g==0 && !cs_move_gate(&s,g,0,32768));
}

static void test_dependency_trace(){CsSim s;cs_init(&s);int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B"),n=cs_add_gate(&s,CS_NOT,60,0,"N"),o=cs_add_gate(&s,CS_OUTPUT,120,0,"O"),z=cs_add_gate(&s,CS_OR,60,60,"Z");assert(cs_connect(&s,a,n,0)&&cs_connect(&s,n,o,0)&&cs_connect(&s,b,z,0));int wa=-1,wn=-1;for(int i=0;i<s.wire_count;i++){if(s.wires[i].from==a)wa=i;if(s.wires[i].from==n)wn=i;}assert(cs_trace_gate_flags(&s,n,a)==1&&cs_trace_gate_flags(&s,n,o)==2&&cs_trace_gate_flags(&s,n,n)==7&&cs_trace_gate_flags(&s,n,b)==0);assert((cs_trace_wire_flags(&s,n,wa)&1)&&(cs_trace_wire_flags(&s,n,wn)&2));}
static void test_wire_path_trace(){CsSim s;cs_init(&s);int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),n=cs_add_gate(&s,CS_NOT,60,0,"N"),o=cs_add_gate(&s,CS_OUTPUT,120,0,"O"),side=cs_add_gate(&s,CS_OR,60,60,"SIDE");assert(cs_connect(&s,a,n,0)&&cs_connect(&s,n,o,0)&&cs_connect(&s,a,side,0));int selected=-1,up=-1,sidewire=-1;for(int i=0;i<s.wire_count;i++){if(s.wires[i].from==n&&s.wires[i].to==o)selected=i;if(s.wires[i].from==a&&s.wires[i].to==n)up=i;if(s.wires[i].to==side)sidewire=i;}uint8_t g[CS_MAX_GATES],w[CS_MAX_WIRES];assert(selected>=0&&cs_trace_wire_compute(&s,selected,g,CS_MAX_GATES,w,CS_MAX_WIRES));assert((g[a]&1)&&(g[o]&2)&&(g[n]&4));assert(w[selected]==4&&(w[up]&1));assert(sidewire>=0&&(w[sidewire]&1)==0);}
static void test_debug_stops() {
    CsSim s; cs_init(&s);
    int input=cs_add_gate(&s,CS_INPUT,0,0,"INPUT");
    int output=cs_add_gate(&s,CS_OUTPUT,80,0,"OUTPUT");
    assert(cs_connect(&s,input,output,0));
    assert(cs_set_breakpoint(&s,output,1));
    assert(cs_set_watchpoint(&s,input,1,1));
    cs_set_input(&s,input,1);
    assert(cs_step(&s));
    assert(cs_stop_reason(&s)==1 && cs_stop_gate(&s)==output);
    assert(cs_set_breakpoint(&s,output,0));
    cs_set_input(&s,input,0);
    assert(cs_step(&s));
    assert(cs_stop_reason(&s)==2 && cs_stop_gate(&s)==input);
    assert(cs_reverse(&s));
    assert(cs_stop_reason(&s)==0);
}


static void test_memory_allocation_overflow() {
    CsMemoryStats before,after;
    cs_memory_stats_get(&before);
    void *memory=cs_memory_alloc((size_t)-1);
    assert(memory==0);
    cs_memory_stats_get(&after);
    assert(after.current_bytes==before.current_bytes);
    assert(after.failed_allocations==before.failed_allocations+1);
    assert(after.limit_rejections==before.limit_rejections);
}

static void test_memory_allocator_accounting() {
    CsMemoryStats before, allocated, released;
    cs_memory_stats_get(&before);
    void *memory=cs_memory_alloc(64);
    assert(memory!=0);
    cs_memory_stats_get(&allocated);
    assert(allocated.current_bytes==before.current_bytes+64);
    assert(allocated.allocation_count==before.allocation_count+1);
    assert(allocated.peak_bytes>=allocated.current_bytes);
    assert(allocated.failed_allocations==before.failed_allocations);
    /* A wrong caller-supplied size must not corrupt tracked usage. */
    cs_memory_free(memory,1);
    cs_memory_stats_get(&released);
    assert(released.current_bytes==before.current_bytes);
    assert(released.allocation_count==allocated.allocation_count);
    assert(released.failed_allocations==allocated.failed_allocations);
}

static void test_chip_authoring_memory_limit_atomicity() {
    CsSim s, before;
    cs_init(&s);
    int a=cs_add_gate(&s,CS_INPUT,0,0,"A"), b=cs_add_gate(&s,CS_INPUT,0,40,"B");
    int andg=cs_add_gate(&s,CS_AND,60,20,"AND"), out=cs_add_gate(&s,CS_OUTPUT,120,20,"OUT");
    assert(cs_connect(&s,a,andg,0)&&cs_connect(&s,b,andg,1)&&cs_connect(&s,andg,out,0));
    int region[]={a,b,andg,out},proxies[4];
    assert(cs_create_custom_chip_from_selection(&s,region,4,240,20,"PAIR",proxies,4)==1);
    int c=cs_add_gate(&s,CS_INPUT,0,100,"C"), d=cs_add_gate(&s,CS_INPUT,0,140,"D");
    int org=cs_add_gate(&s,CS_OR,60,120,"OR"), oo=cs_add_gate(&s,CS_OUTPUT,120,120,"OUT2");
    assert(cs_connect(&s,c,org,0)&&cs_connect(&s,d,org,1)&&cs_connect(&s,org,oo,0));
    int replacement[]={c,d,org,oo};
    CsMemoryStats before_stats,after_stats;
    cs_memory_stats_get(&before_stats); before=s;
    cs_memory_set_limit(before_stats.current_bytes);
    assert(cs_create_custom_chip_from_selection(&s,replacement,4,360,20,"NEW",proxies,4)==0);
    cs_memory_stats_get(&after_stats);
    assert(memcmp(&s,&before,sizeof(s))==0 && after_stats.current_bytes==before_stats.current_bytes);
    assert(after_stats.limit_rejections==before_stats.limit_rejections+1);
    cs_memory_set_limit(0);
    cs_memory_stats_get(&before_stats); before=s;
    cs_memory_set_limit(before_stats.current_bytes);
    assert(cs_duplicate_custom_chip_instance(&s,0,420,20,"COPY",proxies,4)==0);
    cs_memory_stats_get(&after_stats);
    assert(memcmp(&s,&before,sizeof(s))==0 && after_stats.current_bytes==before_stats.current_bytes);
    assert(after_stats.limit_rejections==before_stats.limit_rejections+1);
    cs_memory_set_limit(0);
    cs_memory_stats_get(&before_stats); before=s;
    cs_memory_set_limit(before_stats.current_bytes);
    assert(!cs_update_custom_chip_instance_from_selection(&s,0,replacement,4));
    cs_memory_stats_get(&after_stats);
    assert(memcmp(&s,&before,sizeof(s))==0 && after_stats.current_bytes==before_stats.current_bytes);
    assert(after_stats.limit_rejections==before_stats.limit_rejections+1);
    cs_memory_set_limit(0);
}
static void test_memory_limit() {
    CsMemoryStats before,limited,after;
    cs_memory_stats_get(&before);
    cs_memory_set_limit(before.current_bytes+64);
    void *allowed=cs_memory_alloc(64);
    assert(allowed!=0);
    void *rejected=cs_memory_alloc(1);
    assert(rejected==0);
    cs_memory_stats_get(&limited);
    assert(limited.current_bytes==before.current_bytes+64);
    assert(limited.limit_rejections==before.limit_rejections+1);
    cs_memory_free(allowed,999);
    cs_memory_set_limit(0);
    cs_memory_stats_get(&after);
    assert(after.current_bytes==before.current_bytes);
    assert(after.limit_bytes==0);
}
static void test_memory_static_accounting() {
    CsMemoryStats before, after;
    cs_memory_stats_get(&before);
    cs_memory_account_static(128);
    cs_memory_stats_get(&after);
    assert(after.current_bytes==before.current_bytes+128);
    assert(after.peak_bytes>=after.current_bytes);
    assert(after.allocation_count==before.allocation_count+1);
    assert(after.failed_allocations==before.failed_allocations);
}

static void test_save_load() {
    const char *path="cpusim-test-project.bin";
    CsSim original, restored; cs_init(&original); cs_init(&restored);
    int in=cs_add_gate(&original,CS_INPUT,12,34,"INPUT_A");
    int gate=cs_add_gate(&original,CS_NOT,120,80,"INVERTER");
    int out=cs_add_gate(&original,CS_OUTPUT,220,80,"OUTPUT");
    assert(cs_connect(&original,in,gate,0)); assert(cs_connect(&original,gate,out,0));
    cs_set_input(&original,in,1); assert(cs_step(&original));
    assert(cs_set_breakpoint(&original,gate,1));
    assert(cs_set_watchpoint(&original,out,1,0));
    assert(cs_save(&original,path));
    CsMemoryStats memory_before,memory_after,rejected_load;
    cs_memory_stats_get(&memory_before);
    /* A load must fail atomically when its temporary workspace cannot fit:
       preserve the live design and report the memory-limit rejection. */
    int sentinel=cs_add_gate(&restored,CS_INPUT,7,9,"KEEP");
    assert(sentinel==0);
    cs_memory_set_limit(memory_before.current_bytes);
    assert(!cs_load(&restored,path));
    cs_memory_stats_get(&rejected_load);
    assert(cs_gate_count(&restored)==1 && cs_gate(&restored,sentinel)->x==7);
    assert(rejected_load.current_bytes==memory_before.current_bytes);
    assert(rejected_load.limit_rejections==memory_before.limit_rejections+1);
    cs_memory_set_limit(0);
    cs_memory_stats_reset_peak();
    assert(cs_load(&restored,path));
    cs_memory_stats_get(&memory_after);
    assert(memory_after.current_bytes==memory_before.current_bytes);
    assert(memory_after.peak_bytes>=sizeof(CsSim));
    assert(memory_after.allocation_count==memory_before.allocation_count+1);
    assert(memory_after.failed_allocations==memory_before.failed_allocations);
    /* Peak reset is non-destructive: current usage remains unchanged and the
       next peak starts at the live allocation baseline. */
    cs_memory_stats_reset_peak();
    CsMemoryStats memory_reset;
    cs_memory_stats_get(&memory_reset);
    assert(memory_reset.current_bytes==memory_after.current_bytes);
    assert(memory_reset.peak_bytes==memory_reset.current_bytes);
    assert(cs_gate_count(&restored)==3 && cs_wire_count(&restored)==2);
    assert(cs_ticks(&restored)==1 && cs_gate_value(&restored,out)==0);
    assert(cs_gate(&restored,gate)->x==120 && cs_gate(&restored,gate)->y==80);
    assert(restored.breakpoints[gate]==1 && restored.watchpoints[out]==1 && restored.watch_values[out]==0);
    assert(cs_step(&restored)); assert(cs_reverse(&restored));
    remove(path);
}

static void test_help_registry_is_complete() {
    assert(CS_HELP_COUNT >= 15);
    for (int i=0;i<CS_HELP_COUNT;i++) {
        const CsHelpEntry &entry=cs_help_entries[i];
        assert(entry.id && entry.id[0]);
        assert(entry.title && entry.title[0]);
        assert(entry.summary && entry.summary[0]);
        assert(entry.details && entry.details[0]);
        assert(strstr(entry.details,"WHAT IT DOES") || strstr(entry.details,"OVERVIEW"));
        assert(entry.android_status && entry.android_status[0]);
        assert(entry.psp_status && entry.psp_status[0]);
        for (int j=i+1;j<CS_HELP_COUNT;j++)
            assert(strcmp(entry.id,cs_help_entries[j].id)!=0);
    }
}

int main() {
    test_optimizer_analysis_report();
    test_profiling_and_optimization_levels();
    test_advanced_redpiler_passes();
    test_connection_link_normalization();
    test_logic_and_reverse();
    test_full_reverse_history();
    test_nested_visual_groups();
    test_custom_chip_instance_capacity();
    test_widened_custom_chip_binding_pool();
    test_engine_logic_fusion();
    test_compact_coordinate_bounds();
    test_compact_capacity_field_guards();
    test_template_compaction_allocation_failure_is_safe();
    test_widened_gate_and_wire_indices();
    test_psp1000_core_memory_envelope();
    test_shared_custom_chip_instances();
    test_custom_chip_copy_on_edit();
    test_chip_graph_equivalence_ignores_gate_order();
    test_instance_rejects_stateful_or_feedback_logic();
    test_nested_custom_chip_flattening();
    test_chip_authoring_from_selection();
    test_nested_chip_selection_authoring();
    test_multi_output_nested_chip_selection_expands_siblings();
    test_custom_chip_input_remapping();
    test_chip_instance_copy_on_edit_from_selection();
    test_dependency_trace();
    test_wire_path_trace();
    test_debug_stops();
    test_memory_allocation_overflow();
    test_memory_allocator_accounting();
    test_memory_static_accounting();
    test_chip_authoring_memory_limit_atomicity();
    test_memory_limit();
    test_save_load();
    test_help_registry_is_complete();
    return 0;
}

    CsSim s, restored; cs_init(&s); cs_init(&restored);
    int previous=cs_add_gate(&s,CS_INPUT,0,0,"SOURCE");
    assert(previous==0);
    for(int i=1;i<CS_MAX_GATES-1;i++){
        int gate=cs_add_gate(&s,CS_NOT,i*2,0,"INVERT");
        assert(gate==i);
        assert(cs_connect(&s,previous,gate,0));
        previous=gate;
    }
    int output=cs_add_gate(&s,CS_OUTPUT,(CS_MAX_GATES-1)*2,0,"OUTPUT");
    assert(output==CS_MAX_GATES-1);
    assert(cs_connect(&s,previous,output,0));
    assert(s.gate_count==CS_MAX_GATES);
    assert(s.wire_count==CS_MAX_GATES-1);
    assert(cs_add_gate(&s,CS_AND,0,0,"OVERFLOW")==-1);
    cs_set_input(&s,0,1);
    cs_set_optimization_level(&s,CS_OPTIMIZE_ADVANCED);
    assert(cs_step(&s));
    assert(cs_gate_value(&s,output)==1);
    assert(cs_save(&s,"cpusim-wide-index-test.bin"));
    assert(cs_load(&restored,"cpusim-wide-index-test.bin"));
    assert(restored.gate_count==CS_MAX_GATES&&restored.wire_count==CS_MAX_GATES-1);
    assert(cs_gate(&restored,output)->in_a==CS_MAX_GATES-2);
    remove("cpusim-wide-index-test.bin");
}


/* PSP-1000 has 32 MiB physical RAM; reserve 24 MiB for the simulator working set.
   Keep one core state bounded and exercise its
   largest fixed pools without placing CsSim objects on the test stack. */
static void test_psp1000_core_memory_envelope(){
    assert(CS_MEMORY_BUDGET_BYTES==24u*1024u*1024u);
    assert(CS_MEMORY_TARGET_BYTES<CS_MEMORY_WARNING_BYTES);
    assert(CS_MEMORY_WARNING_BYTES<CS_MEMORY_BUDGET_BYTES);
    assert(sizeof(CsSim)<=160u*1024u);
    CsSim *s=(CsSim*)malloc(sizeof(CsSim));
    CsSim *loaded=(CsSim*)malloc(sizeof(CsSim));
    assert(s&&loaded);
    cs_init(s);cs_init(loaded);
    int previous=cs_add_gate(s,CS_INPUT,0,0,"SOURCE");
    for(int i=1;i<CS_MAX_GATES-1;i++){
        int gate=cs_add_gate(s,CS_NOT,i*2,0,"STRESS");
        assert(gate==i&&cs_connect(s,previous,gate,0));
        previous=gate;
    }
    int output=cs_add_gate(s,CS_OUTPUT,600,0,"OUTPUT");
    assert(output==CS_MAX_GATES-1&&cs_connect(s,previous,output,0));
    assert(s->gate_count==CS_MAX_GATES&&s->wire_count==CS_MAX_GATES-1);
    uint8_t gate_flags[CS_MAX_GATES],wire_flags[CS_MAX_WIRES];
    assert(cs_trace_wire_compute(s,s->wire_count-1,gate_flags,CS_MAX_GATES,
                                 wire_flags,CS_MAX_WIRES));
    assert(wire_flags[s->wire_count-1]&4);
    cs_set_input(s,0,1);
    cs_set_optimization_level(s,CS_OPTIMIZE_ADVANCED);
    assert(cs_run_ticks(s,CS_HISTORY+8));
    assert(cs_gate_value(s,output)==1);
    assert(cs_save(s,"cpusim-psp1000-capacity.bin"));
    assert(cs_load(loaded,"cpusim-psp1000-capacity.bin"));
    assert(loaded->gate_count==CS_MAX_GATES&&loaded->wire_count==CS_MAX_GATES-1);
    assert(cs_gate_value(loaded,output)==1);
    remove("cpusim-psp1000-capacity.bin");
    free(loaded);free(s);
}

static void test_compact_coordinate_bounds() {
    CsSim s;cs_init(&s);
    assert(cs_add_gate(&s,CS_AND,32768,0,"BAD")==-1);
    int g=cs_add_gate(&s,CS_AND,32767,-32768,"EDGE");
    assert(g==0 && !cs_move_gate(&s,g,0,32768));
}

static void test_dependency_trace(){CsSim s;cs_init(&s);int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B"),n=cs_add_gate(&s,CS_NOT,60,0,"N"),o=cs_add_gate(&s,CS_OUTPUT,120,0,"O"),z=cs_add_gate(&s,CS_OR,60,60,"Z");assert(cs_connect(&s,a,n,0)&&cs_connect(&s,n,o,0)&&cs_connect(&s,b,z,0));int wa=-1,wn=-1;for(int i=0;i<s.wire_count;i++){if(s.wires[i].from==a)wa=i;if(s.wires[i].from==n)wn=i;}assert(cs_trace_gate_flags(&s,n,a)==1&&cs_trace_gate_flags(&s,n,o)==2&&cs_trace_gate_flags(&s,n,n)==7&&cs_trace_gate_flags(&s,n,b)==0);assert((cs_trace_wire_flags(&s,n,wa)&1)&&(cs_trace_wire_flags(&s,n,wn)&2));}
static void test_wire_path_trace(){CsSim s;cs_init(&s);int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),n=cs_add_gate(&s,CS_NOT,60,0,"N"),o=cs_add_gate(&s,CS_OUTPUT,120,0,"O"),side=cs_add_gate(&s,CS_OR,60,60,"SIDE");assert(cs_connect(&s,a,n,0)&&cs_connect(&s,n,o,0)&&cs_connect(&s,a,side,0));int selected=-1,up=-1,sidewire=-1;for(int i=0;i<s.wire_count;i++){if(s.wires[i].from==n&&s.wires[i].to==o)selected=i;if(s.wires[i].from==a&&s.wires[i].to==n)up=i;if(s.wires[i].to==side)sidewire=i;}uint8_t g[CS_MAX_GATES],w[CS_MAX_WIRES];assert(selected>=0&&cs_trace_wire_compute(&s,selected,g,CS_MAX_GATES,w,CS_MAX_WIRES));assert((g[a]&1)&&(g[o]&2)&&(g[n]&4));assert(w[selected]==4&&(w[up]&1));assert(sidewire>=0&&(w[sidewire]&1)==0);}
static void test_debug_stops() {
    CsSim s; cs_init(&s);
    int input=cs_add_gate(&s,CS_INPUT,0,0,"INPUT");
    int output=cs_add_gate(&s,CS_OUTPUT,80,0,"OUTPUT");
    assert(cs_connect(&s,input,output,0));
    assert(cs_set_breakpoint(&s,output,1));
    assert(cs_set_watchpoint(&s,input,1,1));
    cs_set_input(&s,input,1);
    assert(cs_step(&s));
    assert(cs_stop_reason(&s)==1 && cs_stop_gate(&s)==output);
    assert(cs_set_breakpoint(&s,output,0));
    cs_set_input(&s,input,0);
    assert(cs_step(&s));
    assert(cs_stop_reason(&s)==2 && cs_stop_gate(&s)==input);
    assert(cs_reverse(&s));
    assert(cs_stop_reason(&s)==0);
}


static void test_memory_allocation_overflow() {
    CsMemoryStats before,after;
    cs_memory_stats_get(&before);
    void *memory=cs_memory_alloc((size_t)-1);
    assert(memory==0);
    cs_memory_stats_get(&after);
    assert(after.current_bytes==before.current_bytes);
    assert(after.failed_allocations==before.failed_allocations+1);
    assert(after.limit_rejections==before.limit_rejections);
}

static void test_memory_allocator_accounting() {
    CsMemoryStats before, allocated, released;
    cs_memory_stats_get(&before);
    void *memory=cs_memory_alloc(64);
    assert(memory!=0);
    cs_memory_stats_get(&allocated);
    assert(allocated.current_bytes==before.current_bytes+64);
    assert(allocated.allocation_count==before.allocation_count+1);
    assert(allocated.peak_bytes>=allocated.current_bytes);
    assert(allocated.failed_allocations==before.failed_allocations);
    /* A wrong caller-supplied size must not corrupt tracked usage. */
    cs_memory_free(memory,1);
    cs_memory_stats_get(&released);
    assert(released.current_bytes==before.current_bytes);
    assert(released.allocation_count==allocated.allocation_count);
    assert(released.failed_allocations==allocated.failed_allocations);
}

static void test_chip_authoring_memory_limit_atomicity() {
    CsSim s, before;
    cs_init(&s);
    int a=cs_add_gate(&s,CS_INPUT,0,0,"A"), b=cs_add_gate(&s,CS_INPUT,0,40,"B");
    int andg=cs_add_gate(&s,CS_AND,60,20,"AND"), out=cs_add_gate(&s,CS_OUTPUT,120,20,"OUT");
    assert(cs_connect(&s,a,andg,0)&&cs_connect(&s,b,andg,1)&&cs_connect(&s,andg,out,0));
    int region[]={a,b,andg,out},proxies[4];
    assert(cs_create_custom_chip_from_selection(&s,region,4,240,20,"PAIR",proxies,4)==1);
    int c=cs_add_gate(&s,CS_INPUT,0,100,"C"), d=cs_add_gate(&s,CS_INPUT,0,140,"D");
    int org=cs_add_gate(&s,CS_OR,60,120,"OR"), oo=cs_add_gate(&s,CS_OUTPUT,120,120,"OUT2");
    assert(cs_connect(&s,c,org,0)&&cs_connect(&s,d,org,1)&&cs_connect(&s,org,oo,0));
    int replacement[]={c,d,org,oo};
    CsMemoryStats before_stats,after_stats;
    cs_memory_stats_get(&before_stats); before=s;
    cs_memory_set_limit(before_stats.current_bytes);
    assert(cs_create_custom_chip_from_selection(&s,replacement,4,360,20,"NEW",proxies,4)==0);
    cs_memory_stats_get(&after_stats);
    assert(memcmp(&s,&before,sizeof(s))==0 && after_stats.current_bytes==before_stats.current_bytes);
    assert(after_stats.limit_rejections==before_stats.limit_rejections+1);
    cs_memory_set_limit(0);
    cs_memory_stats_get(&before_stats); before=s;
    cs_memory_set_limit(before_stats.current_bytes);
    assert(cs_duplicate_custom_chip_instance(&s,0,420,20,"COPY",proxies,4)==0);
    cs_memory_stats_get(&after_stats);
    assert(memcmp(&s,&before,sizeof(s))==0 && after_stats.current_bytes==before_stats.current_bytes);
    assert(after_stats.limit_rejections==before_stats.limit_rejections+1);
    cs_memory_set_limit(0);
    cs_memory_stats_get(&before_stats); before=s;
    cs_memory_set_limit(before_stats.current_bytes);
    assert(!cs_update_custom_chip_instance_from_selection(&s,0,replacement,4));
    cs_memory_stats_get(&after_stats);
    assert(memcmp(&s,&before,sizeof(s))==0 && after_stats.current_bytes==before_stats.current_bytes);
    assert(after_stats.limit_rejections==before_stats.limit_rejections+1);
    cs_memory_set_limit(0);
}
static void test_memory_limit() {
    CsMemoryStats before,limited,after;
    cs_memory_stats_get(&before);
    cs_memory_set_limit(before.current_bytes+64);
    void *allowed=cs_memory_alloc(64);
    assert(allowed!=0);
    void *rejected=cs_memory_alloc(1);
    assert(rejected==0);
    cs_memory_stats_get(&limited);
    assert(limited.current_bytes==before.current_bytes+64);
    assert(limited.limit_rejections==before.limit_rejections+1);
    cs_memory_free(allowed,999);
    cs_memory_set_limit(0);
    cs_memory_stats_get(&after);
    assert(after.current_bytes==before.current_bytes);
    assert(after.limit_bytes==0);
}
static void test_memory_static_accounting() {
    CsMemoryStats before, after;
    cs_memory_stats_get(&before);
    cs_memory_account_static(128);
    cs_memory_stats_get(&after);
    assert(after.current_bytes==before.current_bytes+128);
    assert(after.peak_bytes>=after.current_bytes);
    assert(after.allocation_count==before.allocation_count+1);
    assert(after.failed_allocations==before.failed_allocations);
}

static void test_save_load() {
    const char *path="cpusim-test-project.bin";
    CsSim original, restored; cs_init(&original); cs_init(&restored);
    int in=cs_add_gate(&original,CS_INPUT,12,34,"INPUT_A");
    int gate=cs_add_gate(&original,CS_NOT,120,80,"INVERTER");
    int out=cs_add_gate(&original,CS_OUTPUT,220,80,"OUTPUT");
    assert(cs_connect(&original,in,gate,0)); assert(cs_connect(&original,gate,out,0));
    cs_set_input(&original,in,1); assert(cs_step(&original));
    assert(cs_set_breakpoint(&original,gate,1));
    assert(cs_set_watchpoint(&original,out,1,0));
    assert(cs_save(&original,path));
    CsMemoryStats memory_before,memory_after,rejected_load;
    cs_memory_stats_get(&memory_before);
    /* A load must fail atomically when its temporary workspace cannot fit:
       preserve the live design and report the memory-limit rejection. */
    int sentinel=cs_add_gate(&restored,CS_INPUT,7,9,"KEEP");
    assert(sentinel==0);
    cs_memory_set_limit(memory_before.current_bytes);
    assert(!cs_load(&restored,path));
    cs_memory_stats_get(&rejected_load);
    assert(cs_gate_count(&restored)==1 && cs_gate(&restored,sentinel)->x==7);
    assert(rejected_load.current_bytes==memory_before.current_bytes);
    assert(rejected_load.limit_rejections==memory_before.limit_rejections+1);
    cs_memory_set_limit(0);
    cs_memory_stats_reset_peak();
    assert(cs_load(&restored,path));
    cs_memory_stats_get(&memory_after);
    assert(memory_after.current_bytes==memory_before.current_bytes);
    assert(memory_after.peak_bytes>=sizeof(CsSim));
    assert(memory_after.allocation_count==memory_before.allocation_count+1);
    assert(memory_after.failed_allocations==memory_before.failed_allocations);
    /* Peak reset is non-destructive: current usage remains unchanged and the
       next peak starts at the live allocation baseline. */
    cs_memory_stats_reset_peak();
    CsMemoryStats memory_reset;
    cs_memory_stats_get(&memory_reset);
    assert(memory_reset.current_bytes==memory_after.current_bytes);
    assert(memory_reset.peak_bytes==memory_reset.current_bytes);
    assert(cs_gate_count(&restored)==3 && cs_wire_count(&restored)==2);
    assert(cs_ticks(&restored)==1 && cs_gate_value(&restored,out)==0);
    assert(cs_gate(&restored,gate)->x==120 && cs_gate(&restored,gate)->y==80);
    assert(restored.breakpoints[gate]==1 && restored.watchpoints[out]==1 && restored.watch_values[out]==0);
    assert(cs_step(&restored)); assert(cs_reverse(&restored));
    remove(path);
}

static void test_help_registry_is_complete() {
    assert(CS_HELP_COUNT >= 15);
    for (int i=0;i<CS_HELP_COUNT;i++) {
        const CsHelpEntry &entry=cs_help_entries[i];
        assert(entry.id && entry.id[0]);
        assert(entry.title && entry.title[0]);
        assert(entry.summary && entry.summary[0]);
        assert(entry.details && entry.details[0]);
        assert(strstr(entry.details,"WHAT IT DOES") || strstr(entry.details,"OVERVIEW"));
        assert(entry.android_status && entry.android_status[0]);
        assert(entry.psp_status && entry.psp_status[0]);
        for (int j=i+1;j<CS_HELP_COUNT;j++)
            assert(strcmp(entry.id,cs_help_entries[j].id)!=0);
    }
}

int main() {
    test_optimizer_analysis_report();
    test_profiling_and_optimization_levels();
    test_advanced_redpiler_passes();
    test_connection_link_normalization();
    test_logic_and_reverse();
    test_full_reverse_history();
    test_nested_visual_groups();
    test_custom_chip_instance_capacity();
    test_widened_custom_chip_binding_pool();
    test_engine_logic_fusion();
    test_compact_coordinate_bounds();
    test_widened_gate_and_wire_indices();
    test_psp1000_core_memory_envelope();
    test_shared_custom_chip_instances();
    test_custom_chip_copy_on_edit();
    test_chip_graph_equivalence_ignores_gate_order();
    test_instance_rejects_stateful_or_feedback_logic();
    test_nested_custom_chip_flattening();
    test_chip_authoring_from_selection();
    test_nested_chip_selection_authoring();
    test_multi_output_nested_chip_selection_expands_siblings();
    test_custom_chip_input_remapping();
    test_chip_instance_copy_on_edit_from_selection();
    test_dependency_trace();
    test_wire_path_trace();
    test_debug_stops();
    test_memory_allocation_overflow();
    test_memory_allocator_accounting();
    test_memory_static_accounting();
    test_chip_authoring_memory_limit_atomicity();
    test_memory_limit();
    test_save_load();
    test_help_registry_is_complete();
    return 0;
}
