#include "sim.h"
#include <new>
#ifdef _WIN32
#define API extern "C" __declspec(dllexport)
#else
#define API extern "C"
#endif
struct NativeSim { CsSim sim; CsRenderSnapshot snapshot; };
API void* cpusim_create(){ NativeSim* n=new(std::nothrow) NativeSim(); if(!n)return nullptr; cs_init(&n->sim); return n; }
API void cpusim_destroy(void* p){ delete static_cast<NativeSim*>(p); }
API int cpusim_load(void* p,const char* path){return p&&path?cs_load(&static_cast<NativeSim*>(p)->sim,path):0;}
API int cpusim_save(void* p,const char* path){return p&&path?cs_save(&static_cast<NativeSim*>(p)->sim,path):0;}
API int cpusim_step(void* p){return p?cs_step(&static_cast<NativeSim*>(p)->sim):0;}
API int cpusim_reset(void* p){if(!p)return 0;cs_reset(&static_cast<NativeSim*>(p)->sim);return 1;}
API unsigned long long cpusim_ticks(void* p){return p?cs_ticks(&static_cast<NativeSim*>(p)->sim):0;}
API int cpusim_capture(void* p){if(!p)return 0;NativeSim*n=static_cast<NativeSim*>(p);return cs_render_snapshot_capture(&n->sim,&n->snapshot);}
API int cpusim_gate_count(void*p){return p?static_cast<NativeSim*>(p)->snapshot.gate_count:0;}
API int cpusim_wire_count(void*p){return p?static_cast<NativeSim*>(p)->snapshot.wire_count:0;}
API int cpusim_gate(void*p,int i,int* x,int*y,int*type,int*value){if(!p)return 0;auto&n=static_cast<NativeSim*>(p)->snapshot;if(i<0||i>=n.gate_count)return 0;const CsGate&g=n.gates[i];if(x)*x=g.x;if(y)*y=g.y;if(type)*type=g.type;if(value)*value=g.value;return 1;}
API int cpusim_wire(void*p,int i,int*from,int*to,int*input){if(!p)return 0;auto&n=static_cast<NativeSim*>(p)->snapshot;if(i<0||i>=n.wire_count)return 0;const CsWire&w=n.wires[i];if(from)*from=w.from;if(to)*to=w.to;if(input)*input=w.input;return 1;}
API int cpusim_memory(void*p,unsigned int*current,unsigned int*peak,unsigned int*limit){if(!p)return 0;CsMemoryStats s;cs_memory_stats_get(&s);if(current)*current=s.current_bytes;if(peak)*peak=s.peak_bytes;if(limit)*limit=s.limit_bytes;return 1;}
