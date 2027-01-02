#include "sim.h"
#include <new>
#include <mutex>
#ifdef _WIN32
#define API extern "C" __declspec(dllexport)
#else
#define API extern "C"
#endif
struct NativeSim { CsSim sim; CsRenderSnapshot snapshot; std::mutex mutex; NativeSim* parent=nullptr; int parent_instance=-1; };
API void* cpusim_create(){
 NativeSim* n=new(std::nothrow) NativeSim();
 if(!n)return nullptr;
 try { if(!cs_load_builtin_demo(&n->sim)){delete n;return nullptr;} cs_render_snapshot_capture(&n->sim,&n->snapshot); }
 catch (...) { delete n; return nullptr; }
 return n;
}
API void cpusim_destroy(void* p){ delete static_cast<NativeSim*>(p); }
API int cpusim_load(void* p,const char* path){if(!p||!path)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);return cs_load(&n->sim,path);}
API int cpusim_save(void* p,const char* path){if(!p||!path)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);return cs_save(&n->sim,path);}
API int cpusim_step(void* p){if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);return cs_step(&n->sim);}
API int cpusim_reset(void* p){if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);cs_reset(&n->sim);return 1;}
API unsigned long long cpusim_ticks(void* p){if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);return cs_ticks(&n->sim);}
API int cpusim_capture(void* p){if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);return cs_render_snapshot_capture(&n->sim,&n->snapshot);}
API int cpusim_gate_count(void*p){if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);return n->snapshot.gate_count;}
API int cpusim_wire_count(void*p){if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);return n->snapshot.wire_count;}
API int cpusim_gate(void*p,int i,int* x,int*y,int*type,int*value){if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);auto&s=n->snapshot;if(i<0||i>=s.gate_count)return 0;const CsGate&v=s.gates[i];if(x)*x=v.x;if(y)*y=v.y;if(type)*type=v.type;if(value)*value=v.value;return 1;}
API int cpusim_wire(void*p,int i,int*from,int*to,int*input){if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);auto&s=n->snapshot;if(i<0||i>=s.wire_count)return 0;const CsWire&v=s.wires[i];if(from)*from=v.from;if(to)*to=v.to;if(input)*input=v.input;return 1;}
API int cpusim_memory(void*p,unsigned int*current,unsigned int*peak,unsigned int*limit){if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);CsMemoryStats s;cs_memory_stats_get(&s);if(current)*current=s.current_bytes;if(peak)*peak=s.peak_bytes;if(limit)*limit=s.limit_bytes;return 1;}
API int cpusim_add_gate(void*p,int type,int x,int y,const char*name){
 if(!p||type<CS_INPUT||type>CS_CLOCK)return -1;NativeSim*n=static_cast<NativeSim*>(p);
 std::lock_guard<std::mutex>g(n->mutex);int id=cs_add_gate(&n->sim,(CsGateType)type,x,y,name?name:"");
 if(id>=0)cs_render_snapshot_capture(&n->sim,&n->snapshot);return id;
}
API int cpusim_create_chip(void*p,const int*ids,int count,int x,int y,const char*name){
 if(!p||!ids||count<=0||count>CS_MAX_GATES)return 0;NativeSim*n=static_cast<NativeSim*>(p);
 std::lock_guard<std::mutex>g(n->mutex);int outputs[CS_MAX_GATES];
 int made=cs_create_custom_chip_from_selection(&n->sim,ids,count,x,y,name?name:"CHIP",outputs,CS_MAX_GATES);
 if(made>0)cs_render_snapshot_capture(&n->sim,&n->snapshot);return made;
}
API int cpusim_connect(void*p,int from,int to,int input){
 if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);
 int ok=cs_connect(&n->sim,from,to,input);if(ok)cs_render_snapshot_capture(&n->sim,&n->snapshot);return ok;
}
API int cpusim_gate_instance(void*p,int gate){
 if(!p)return -1;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);
 return cs_gate_instance(&n->sim,gate);
}
API void* cpusim_chip_editor_create(void*p,int gate){
 if(!p)return nullptr;NativeSim*parent=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>guard(parent->mutex);
 int iid=cs_gate_instance(&parent->sim,gate);if(iid<0)return nullptr;
 NativeSim*editor=new(std::nothrow) NativeSim();if(!editor)return nullptr;
 int inputs[CS_MAX_GATES],outputs[CS_MAX_GATES];
 int count=cs_copy_custom_chip_definition(&parent->sim,iid,&editor->sim,inputs,CS_MAX_GATES,outputs,CS_MAX_GATES);
 if(count<=0){delete editor;return nullptr;}
 editor->parent=parent;editor->parent_instance=iid;
 if(!cs_render_snapshot_capture(&editor->sim,&editor->snapshot)){delete editor;return nullptr;}
 return editor;
}
API int cpusim_chip_editor_commit(void*p){
 if(!p)return 0;NativeSim*editor=static_cast<NativeSim*>(p);NativeSim*parent=editor->parent;
 if(!parent)return 0;
 std::scoped_lock<std::mutex,std::mutex>guard(parent->mutex,editor->mutex);
 int ok=cs_update_custom_chip_instance(&parent->sim,editor->parent_instance,&editor->sim);
 if(ok)cs_render_snapshot_capture(&parent->sim,&parent->snapshot);return ok;
}
API int cpusim_duplicate_chip(void*p,int gate,int x,int y,const char*name){
 if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);std::lock_guard<std::mutex>g(n->mutex);
 int iid=cs_gate_instance(&n->sim,gate);if(iid<0)return 0;int outputs[CS_MAX_GATES];
 int count=cs_duplicate_custom_chip_instance(&n->sim,iid,x,y,name?name:"CHIP",outputs,CS_MAX_GATES);
 if(count>0)cs_render_snapshot_capture(&n->sim,&n->snapshot);return count;
}

struct CsUiGate { int x, y, type, value; };
struct CsUiWire { int from, to, input; };
API int cpusim_snapshot_copy(void* p, CsUiGate* gates, int gate_capacity, CsUiWire* wires, int wire_capacity, int* gate_count, int* wire_count, unsigned long long* ticks) {
 if (!p || !gate_count || !wire_count || !ticks) return 0;
 NativeSim* n=static_cast<NativeSim*>(p); std::lock_guard<std::mutex> g(n->mutex);
 const CsRenderSnapshot& s=n->snapshot;
 if (s.gate_count<0 || s.gate_count>gate_capacity || s.wire_count<0 || s.wire_count>wire_capacity || (s.gate_count && !gates) || (s.wire_count && !wires)) return 0;
 for(int i=0;i<s.gate_count;++i) gates[i]={s.gates[i].x,s.gates[i].y,s.gates[i].type,s.gates[i].value};
 for(int i=0;i<s.wire_count;++i) wires[i]={s.wires[i].from,s.wires[i].to,s.wires[i].input};
 *gate_count=s.gate_count; *wire_count=s.wire_count; *ticks=s.ticks; return 1;
}
