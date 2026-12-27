#include "sim.h"
#include <assert.h>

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

static void test_custom_chip_instance() {
    CsSim definition, machine; cs_init(&definition); cs_init(&machine);
    int pin=cs_add_gate(&definition,CS_INPUT,0,0,"IN");
    int inv=cs_add_gate(&definition,CS_NOT,60,0,"NOT");
    int out=cs_add_gate(&definition,CS_OUTPUT,120,0,"OUT");
    assert(cs_connect(&definition,pin,inv,0));
    assert(cs_connect(&definition,inv,out,0));
    int source=cs_add_gate(&machine,CS_INPUT,0,0,"SOURCE");
    int outputs[1]={-1};
    assert(cs_add_custom_chip(&machine,&definition,100,50,"INVERTER",&source,1,outputs,1)==1);
    assert(outputs[0]>=0);
    cs_set_input(&machine,source,0); cs_step(&machine);
    assert(cs_gate_value(&machine,outputs[0])==1);
    cs_set_input(&machine,source,1); cs_step(&machine);
    assert(cs_gate_value(&machine,outputs[0])==0);
    assert(cs_reverse(&machine));
    assert(cs_gate_value(&machine,outputs[0])==1);
}

int main() {
    test_logic_and_reverse();
    test_custom_chip_instance();
    return 0;
}
