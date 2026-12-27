#include "sim.h"
#include <assert.h>
int main(){CsSim s;cs_init(&s);int a=cs_add_gate(&s,CS_INPUT,0,0,"A"),b=cs_add_gate(&s,CS_INPUT,0,40,"B"),g=cs_add_gate(&s,CS_AND,80,20,"AND"),o=cs_add_gate(&s,CS_OUTPUT,160,20,"OUT");assert(cs_connect(&s,a,g,0));assert(cs_connect(&s,b,g,1));assert(cs_connect(&s,g,o,0));cs_set_input(&s,a,1);cs_set_input(&s,b,1);cs_step(&s);assert(cs_gate_value(&s,o)==1);cs_set_input(&s,b,0);cs_step(&s);assert(cs_gate_value(&s,o)==0);assert(cs_reverse(&s));assert(cs_gate_value(&s,o)==1&&cs_ticks(&s)==1);return 0;}
