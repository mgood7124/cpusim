#ifndef CPUSIM_SIM_H
#define CPUSIM_SIM_H
#ifdef __cplusplus
extern "C" {
#endif
#define CS_MEMORY_BUDGET_BYTES (24u * 1024u * 1024u)
#define CS_MEMORY_TARGET_BYTES (20u * 1024u * 1024u)
#define CS_MEMORY_WARNING_BYTES (22u * 1024u * 1024u)
#define CS_MAX_GATES 256
#define CS_MAX_WIRES 512
#define CS_HISTORY 256
#define CS_NAME 24
#define CS_MAX_GROUPS 32
#define CS_MAX_TEMPLATES 32
#define CS_MAX_INSTANCES 96
#define CS_MAX_TEMPLATE_GATES 4096
#define CS_MAX_BINDINGS (CS_MAX_INSTANCES * CS_MAX_GATES)
#define CS_OPTIMIZE_MINIMAL 1
#define CS_OPTIMIZE_ADVANCED 2
#include <stdint.h>
#include <stddef.h>
/* Keep pool capacities representable by their persisted in-memory index types. */
typedef char CsTemplatePoolOffsetFits[(CS_MAX_TEMPLATE_GATES <= 65535) ? 1 : -1];
typedef char CsBindingPoolOffsetFits[(CS_MAX_BINDINGS <= 65535) ? 1 : -1];
typedef char CsExecutionPlanIndexFits[(CS_MAX_GATES <= 256) ? 1 : -1];
typedef char CsGateReferenceFits[(CS_MAX_GATES <= 32768) ? 1 : -1];
/* Guard every compact field against accidental capacity growth without widening. */
typedef char CsGroupIndexFits[(CS_MAX_GROUPS <= 127) ? 1 : -1];
typedef char CsTemplateIndexFits[(CS_MAX_TEMPLATES <= 32767) ? 1 : -1];
typedef char CsInstanceIndexFits[(CS_MAX_INSTANCES <= 32767) ? 1 : -1];
typedef char CsTemplateGateIndexFits[(CS_MAX_TEMPLATE_GATES <= 32767) ? 1 : -1];
typedef char CsPinIndexFits[(CS_MAX_GATES <= 32767) ? 1 : -1];
typedef char CsWireInputFits[(2 <= 127) ? 1 : -1];
typedef enum { CS_INPUT=0,CS_OUTPUT,CS_AND,CS_OR,CS_XOR,CS_NOT,CS_NAND,CS_NOR,CS_CLOCK,CS_CUSTOM } CsGateType;
typedef enum { CS_INPUT_TOGGLE=0,CS_INPUT_PULSE=1 } CsInputMode;
typedef char CsGateTypeFits[(CS_CUSTOM <= 127) ? 1 : -1];
typedef struct { int16_t x,y,in_a,in_b,instance,pin; int8_t type,group; uint8_t value,previous,enabled,input_mode; char name[CS_NAME]; } CsGate;
typedef struct { int8_t parent; uint8_t active; char name[CS_NAME]; } CsGroup;
typedef struct { int16_t from,to; int8_t input; } CsWire;
#define CS_MAX_WIRE_ROUTE_POINTS 256
typedef struct { int16_t x,y; } CsRoutePoint;
typedef struct { CsRoutePoint points[CS_MAX_WIRE_ROUTE_POINTS]; int count; } CsWireRoute;
typedef struct { int16_t in_a,in_b; int8_t type; } CsTemplateGate;
typedef struct { uint16_t gate_offset,gate_count; uint32_t hash; } CsTemplate;
/* Immutable-by-convention frontend copy. Capture on the simulator owner thread;
   readers may render this copy without touching live CsSim storage. */
typedef struct { CsGate gates[CS_MAX_GATES]; CsGroup groups[CS_MAX_GROUPS]; int group_bounds[CS_MAX_GROUPS][4]; uint8_t group_bounds_valid[CS_MAX_GROUPS]; CsWire wires[CS_MAX_WIRES]; uint8_t breakpoints[CS_MAX_GATES],watchpoints[CS_MAX_GATES],trace_gates[CS_MAX_GATES],trace_wires[CS_MAX_WIRES]; int gate_count,group_count,wire_count; unsigned long long ticks; int stop_reason,stop_gate,trace_root,trace_wire; } CsRenderSnapshot;
typedef struct { int16_t template_id; uint8_t active; uint16_t binding_offset,input_count,output_count; } CsInstance;
typedef struct { int16_t gate; } CsBinding;
typedef struct { uint64_t ticks,gates_evaluated,logic_operations,instance_executions,fused_operations,plan_rebuilds,optimized_nodes,constant_folds,coalesced_nodes,links_deduplicated; } CsProfile;
typedef struct { uint32_t current_bytes,peak_bytes,allocation_count,failed_allocations,limit_bytes,limit_rejections; } CsMemoryStats;
typedef struct { CsGate gates[CS_MAX_GATES]; CsGroup groups[CS_MAX_GROUPS]; int group_count; CsWire wires[CS_MAX_WIRES]; CsTemplate templates[CS_MAX_TEMPLATES]; CsTemplateGate template_gates[CS_MAX_TEMPLATE_GATES]; CsInstance instances[CS_MAX_INSTANCES]; CsBinding bindings[CS_MAX_BINDINGS]; int gate_count,wire_count,template_count,template_gate_count,instance_count,binding_count; int16_t fused_consumer[CS_MAX_GATES]; uint8_t fusion_skip[(CS_MAX_GATES+7)/8],fusion_dirty; unsigned long long ticks,history_ticks[CS_HISTORY]; unsigned char history_values[CS_HISTORY][(CS_MAX_GATES+7)/8]; int history_head,history_count; unsigned long long total_steps; int optimization_level,profile_enabled; CsProfile profile; uint8_t execution_plan[CS_MAX_GATES]; uint16_t execution_plan_count; int16_t optimized_alias[CS_MAX_GATES],optimized_source[CS_MAX_GATES]; uint8_t optimized_kind[CS_MAX_GATES]; unsigned char breakpoints[CS_MAX_GATES],watchpoints[CS_MAX_GATES],watch_values[CS_MAX_GATES]; int stop_reason,stop_gate; /* Reused per-instance evaluation scratch; avoids a 4 KiB PSP stack allocation on every tick. */ uint8_t template_eval_values[CS_MAX_TEMPLATE_GATES]; } CsSim;
void *cs_memory_alloc(size_t); void cs_memory_free(void*,size_t); void cs_memory_account_static(size_t); void cs_memory_set_limit(uint32_t); void cs_memory_stats_get(CsMemoryStats*); void cs_memory_stats_reset_peak(void); void cs_init(CsSim*); void cs_set_optimization_level(CsSim*,int); int cs_optimization_level(const CsSim*); void cs_set_profiling(CsSim*,int); void cs_profile_reset(CsSim*); int cs_profile_get(const CsSim*,CsProfile*); int cs_optimizer_report(CsSim*,char*,int); int cs_run_ticks(CsSim*,unsigned int); int cs_create_group(CsSim*,const int*,int,const char*); int cs_ungroup(CsSim*,int); int cs_gate_group(const CsSim*,int); int cs_group_count(const CsSim*); int cs_group_active(const CsSim*,int); int cs_group_parent(const CsSim*,int); const char* cs_group_name(const CsSim*,int); int cs_group_bounds(const CsSim*,int,int*,int*,int*,int*); /* Creates a shared immutable acyclic-combinational template instance. Inputs map in definition gate order; output IDs are proxy gates in output gate order. */ int cs_add_custom_chip(CsSim*,const CsSim*,int,int,const char*,const int*,int,int*,int); /* Create a reusable chip from selected combinational gates. */ int cs_create_custom_chip_from_selection(CsSim*,const int*,int,int,int,const char*,int*,int); int cs_update_custom_chip_instance_from_selection(CsSim*,int,const int*,int); int cs_gate_instance(const CsSim*,int);
int cs_custom_chip_input_count(const CsSim*,int);
int cs_custom_chip_input_source(const CsSim*,int,int);
int cs_set_custom_chip_input_source(CsSim*,int,int,int); int cs_trace_gate_flags(const CsSim*,int,int); int cs_trace_wire_flags(const CsSim*,int,int); int cs_trace_compute(const CsSim*,int,uint8_t*,int,uint8_t*,int); int cs_trace_wire_compute(const CsSim*,int,uint8_t*,int,uint8_t*,int); int cs_duplicate_custom_chip_instance(CsSim*,int,int,int,const char*,int*,int); /* Copy-on-edit: materialize one instance's immutable template as an editable in-memory definition. */ int cs_copy_custom_chip_definition(const CsSim*,int,CsSim*,int*,int,int*,int); /* Replace only this instance's template; other instances keep the previous shared definition. Pin counts must remain unchanged. */ int cs_update_custom_chip_instance(CsSim*,int,const CsSim*); int cs_add_gate(CsSim*,CsGateType,int,int,const char*); int cs_connect(CsSim*,int,int,int); int cs_wire_route(const CsRenderSnapshot*,int,CsWireRoute*); int cs_disconnect(CsSim*,int,int); int cs_set_input(CsSim*,int,int); int cs_set_input_mode(CsSim*,int,int); int cs_input_mode(const CsSim*,int); int cs_activate_input(CsSim*,int); int cs_move_gate(CsSim*,int,int,int); int cs_move_gates(CsSim*,const int*,const int*,const int*,int); int cs_remove_gate(CsSim*,int); int cs_step(CsSim*); int cs_reverse(CsSim*); int cs_set_breakpoint(CsSim*,int,int); int cs_set_watchpoint(CsSim*,int,int,int); int cs_stop_reason(const CsSim*); int cs_stop_gate(const CsSim*); int cs_save(const CsSim*,const char*); int cs_load(CsSim*,const char*); int cs_load_builtin_demo(CsSim*); void cs_reset(CsSim*); unsigned long long cs_ticks(const CsSim*); int cs_gate_value(const CsSim*,int); int cs_gate_count(const CsSim*); int cs_wire_count(const CsSim*); const CsGate* cs_gate(const CsSim*,int); int cs_render_snapshot_capture(const CsSim*,CsRenderSnapshot*); int cs_render_snapshot_capture_with_trace(const CsSim*,CsRenderSnapshot*,int,int);
#ifdef __cplusplus
}
#endif
#endif
