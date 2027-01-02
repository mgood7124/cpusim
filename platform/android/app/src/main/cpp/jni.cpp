#include <jni.h>
#include "sim.h"
#include "cpusim_input.h"
#include "../../../../../../core/help.h"
#include <new>
#include <vector>
#include <string.h>
#include <stdio.h>
#include <time.h>
static CsInputContext* android_input=0;
static CsSim* sim(jlong p) { return reinterpret_cast<CsSim*>(p); }
static void android_input_submit(const CsInputEvent& event){
 if(android_input)cs_input_push(android_input,&event);
}
static uint64_t android_input_now_ms(void){
 struct timespec ts;if(clock_gettime(CLOCK_MONOTONIC,&ts)!=0)return 0;
 return (uint64_t)ts.tv_sec*1000ull+(uint64_t)ts.tv_nsec/1000000ull;
}
static void android_input_drain(uint64_t timestamp){
 if(!android_input)return;CsInputEvent queued{};
 while(cs_input_poll(android_input,&queued))cs_input_dispatch(android_input,&queued);
 cs_input_advance_time(android_input,timestamp);
}
extern "C" JNIEXPORT jlong JNICALL Java_org_cpusim_MainActivity_nativeCreate(JNIEnv*,jclass) {
    cs_memory_set_limit(CS_MEMORY_BUDGET_BYTES);
    CsSim* s = static_cast<CsSim*>(cs_memory_alloc(sizeof(CsSim))); if (!s) return 0;
    new(s) CsSim();
    if(!cs_load_builtin_demo(s)){s->~CsSim();cs_memory_free(s,sizeof(CsSim));return 0;}
    if(!android_input)android_input=cs_input_create();
    return reinterpret_cast<jlong>(s);
}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeDestroy(JNIEnv*,jclass,jlong p){if(p){CsSim*s=sim(p);s->~CsSim();cs_memory_free(s,sizeof(CsSim));}if(android_input){cs_input_destroy(android_input);android_input=0;}}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeInputPointer(JNIEnv*,jclass,jlong,jint type,jint pointer,jint x,jint y,jlong timestamp){
 CsInputEvent e={};e.type=(uint32_t)type;e.device=CS_DEVICE_TOUCH;e.source=CS_SOURCE_FINGER;e.pointer_id=(uint32_t)pointer;e.code=CS_BUTTON_PRIMARY;e.x=x;e.y=y;e.timestamp=(uint64_t)timestamp;android_input_submit(e);
}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeInputFocus(JNIEnv*,jclass,jlong,jint focused,jlong timestamp){
 CsInputEvent e={};e.type=CS_INPUT_FOCUS;e.device=CS_DEVICE_SYSTEM;e.value=focused;e.timestamp=(uint64_t)timestamp;android_input_submit(e);
}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeInputKey(JNIEnv*,jclass,jlong,jint type,jint key,jlong timestamp){
 CsInputEvent e={};e.type=(uint32_t)type;e.device=CS_DEVICE_KEYBOARD;e.source=CS_SOURCE_KEYBOARD;e.code=(uint32_t)key;e.timestamp=(uint64_t)timestamp;android_input_submit(e);
}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeInputGesture(JNIEnv*,jclass,jlong,jint gesture,jint contacts,jint x,jint y,jint dx,jint dy,jfloat scale,jfloat rotation,jlong timestamp){
 cs_input_finger_gesture(android_input,(uint32_t)gesture,(uint32_t)contacts,x,y,dx,dy,scale,rotation,(uint64_t)timestamp);
}
extern "C" JNIEXPORT jintArray JNICALL Java_org_cpusim_MainActivity_nativeWireRoutes(JNIEnv*e,jclass,jlong p){
 if(!p)return 0;CsRenderSnapshot snap{};if(!cs_render_snapshot_capture(sim(p),&snap))return 0;
 std::vector<jint> values;values.reserve(snap.wire_count*9);
 for(int i=0;i<snap.wire_count;i++){CsWireRoute route{};if(!cs_wire_route(&snap,i,&route))route.count=0;values.push_back(route.count);for(int k=0;k<route.count;k++){values.push_back(route.points[k].x);values.push_back(route.points[k].y);}}
 jintArray out=e->NewIntArray((jsize)values.size());if(out&&!values.empty())e->SetIntArrayRegion(out,0,(jsize)values.size(),values.data());return out;
}
extern "C" JNIEXPORT jlong JNICALL Java_org_cpusim_MainActivity_nativeCoreMemoryBytes(JNIEnv*,jclass,jlong){CsMemoryStats stats;cs_memory_stats_get(&stats);return (jlong)stats.current_bytes;}
extern "C" JNIEXPORT jlong JNICALL Java_org_cpusim_MainActivity_nativeCoreMemoryLimitBytes(JNIEnv*,jclass,jlong){CsMemoryStats stats;cs_memory_stats_get(&stats);return (jlong)stats.limit_bytes;}
extern "C" JNIEXPORT jlong JNICALL Java_org_cpusim_MainActivity_nativeCoreMemoryLimitRejections(JNIEnv*,jclass,jlong){CsMemoryStats stats;cs_memory_stats_get(&stats);return (jlong)stats.limit_rejections;}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeStep(JNIEnv*,jclass,jlong p){if(p)cs_step(sim(p));}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeReverse(JNIEnv*,jclass,jlong p){if(p)cs_reverse(sim(p));}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeReset(JNIEnv*,jclass,jlong p){if(p)cs_reset(sim(p));}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeToggleInput(JNIEnv*,jclass,jlong p,jint index){if(!p)return;CsSim*s=sim(p);for(int i=0;i<s->gate_count;i++)if(s->gates[i].type==CS_INPUT){if(index--==0){cs_activate_input(s,i);return;}}}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeInputMode(JNIEnv*,jclass,jlong p,jint gate){return p?cs_input_mode(sim(p),gate):-1;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeSetInputMode(JNIEnv*,jclass,jlong p,jint gate,jint mode){return p?cs_set_input_mode(sim(p),gate,mode):0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeActivateGateInput(JNIEnv*,jclass,jlong p,jint gate){return p?cs_activate_input(sim(p),gate):0;}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeSetGateInput(JNIEnv*,jclass,jlong p,jint gate,jint value){if(p)cs_set_input(sim(p),gate,value);}

static unsigned long long benchmark_level(const CsSim*source,int level,CsProfile*out){
 CsSim*bench=(CsSim*)cs_memory_alloc(sizeof(CsSim));if(!bench)return 0;
 *bench=*source;memset(bench->breakpoints,0,sizeof(bench->breakpoints));memset(bench->watchpoints,0,sizeof(bench->watchpoints));bench->stop_reason=0;bench->stop_gate=-1;
 cs_set_optimization_level(bench,level);cs_set_profiling(bench,1);cs_profile_reset(bench);
 if(!cs_run_ticks(bench,128)){cs_memory_free(bench,sizeof(CsSim));return 0;}cs_profile_reset(bench);
 struct timespec a,b;if(clock_gettime(CLOCK_MONOTONIC,&a)!=0){cs_memory_free(bench,sizeof(CsSim));return 0;}
 int ok=cs_run_ticks(bench,10000);if(clock_gettime(CLOCK_MONOTONIC,&b)!=0||!ok){cs_memory_free(bench,sizeof(CsSim));return 0;}
 unsigned long long start=(unsigned long long)a.tv_sec*1000000000ull+(unsigned long long)a.tv_nsec;
 unsigned long long end=(unsigned long long)b.tv_sec*1000000000ull+(unsigned long long)b.tv_nsec;
 if(end<start){cs_memory_free(bench,sizeof(CsSim));return 0;}cs_profile_get(bench,out);cs_memory_free(bench,sizeof(CsSim));return (end-start)/1000ull;
}
extern "C" JNIEXPORT jstring JNICALL Java_org_cpusim_MainActivity_nativeBenchmarkReport(JNIEnv*e,jclass,jlong p){
 if(!p)return e->NewStringUTF("No simulation loaded");
 CsProfile minimal,advanced;unsigned long long mu=benchmark_level(sim(p),CS_OPTIMIZE_MINIMAL,&minimal),au=benchmark_level(sim(p),CS_OPTIMIZE_ADVANCED,&advanced);
 if(!mu||!au)return e->NewStringUTF("Benchmark could not complete. Check that the circuit has no active debugger stop conditions.");
 char b[2048];double mr=10000000000.0/(double)mu,ar=10000000000.0/(double)au;
 snprintf(b,sizeof(b),"Isolated benchmark; active project is unchanged.\nCircuit: %d gates, %d wires\nTicks per level: 10,000 (after 128 warm-up ticks)\n\nMinimal: %llu us, %.1f ticks/s, %.2f evaluated gates/tick\nAdvanced: %llu us, %.1f ticks/s, %.2f evaluated gates/tick\n\nCompare results on the same device and circuit; timings include engine execution but exclude UI rendering.",cs_gate_count(sim(p)),cs_wire_count(sim(p)),mu,mr,(double)minimal.gates_evaluated/10000.0,au,ar,(double)advanced.gates_evaluated/10000.0);
 return e->NewStringUTF(b);
}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeSetOptimizationLevel(JNIEnv*,jclass,jlong p,jint level){if(p)cs_set_optimization_level(sim(p),level);}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeOptimizationLevel(JNIEnv*,jclass,jlong p){return p?cs_optimization_level(sim(p)):CS_OPTIMIZE_MINIMAL;}
extern "C" JNIEXPORT jstring JNICALL Java_org_cpusim_MainActivity_nativeOptimizerReport(JNIEnv*e,jclass,jlong p){if(!p)return e->NewStringUTF("No simulation loaded");char b[8192];cs_optimizer_report(sim(p),b,sizeof(b));return e->NewStringUTF(b);}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGateCount(JNIEnv*,jclass,jlong p){return p?cs_gate_count(sim(p)):0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGateType(JNIEnv*,jclass,jlong p,jint i){const CsGate*g=p?cs_gate(sim(p),i):0;return g?g->type:-1;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGateX(JNIEnv*,jclass,jlong p,jint i){const CsGate*g=p?cs_gate(sim(p),i):0;return g?g->x:0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGateY(JNIEnv*,jclass,jlong p,jint i){const CsGate*g=p?cs_gate(sim(p),i):0;return g?g->y:0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGateValue(JNIEnv*,jclass,jlong p,jint i){return p?cs_gate_value(sim(p),i):0;}

/* Packed immutable render snapshot: seven-int header, eight ints per gate,
   three per wire, 31 per group, then detached gate and wire trace flags. */
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeRenderSnapshot(JNIEnv*e,jclass,jlong p,jintArray output,jint traceRoot,jint traceWire){
 if(!p||!output)return 0;android_input_drain((uint64_t)android_input_now_ms());CsRenderSnapshot snapshot;if(!cs_render_snapshot_capture_with_trace(sim(p),&snapshot,traceRoot,traceWire))return 0;
 const int header=7,gate_stride=8,wire_stride=3,group_stride=31;
 const int count=header+snapshot.gate_count*gate_stride+snapshot.wire_count*wire_stride+snapshot.group_count*group_stride+snapshot.gate_count+snapshot.wire_count;
 if(e->GetArrayLength(output)<count)return 0;
 jint values[7+CS_MAX_GATES*9+CS_MAX_WIRES*4+CS_MAX_GROUPS*31];
 values[0]=snapshot.gate_count;values[1]=snapshot.wire_count;values[2]=snapshot.group_count;
 values[3]=(jint)(uint32_t)snapshot.ticks;values[4]=(jint)(uint32_t)(snapshot.ticks>>32);values[5]=snapshot.stop_reason;values[6]=snapshot.stop_gate;
 int at=header;
 for(int i=0;i<snapshot.gate_count;i++){const CsGate&g=snapshot.gates[i];values[at++]=g.x;values[at++]=g.y;values[at++]=g.type;values[at++]=g.value;values[at++]=g.in_a;values[at++]=g.in_b;values[at++]=snapshot.breakpoints[i];values[at++]=snapshot.watchpoints[i];}
 for(int i=0;i<snapshot.wire_count;i++){const CsWire&w=snapshot.wires[i];values[at++]=w.from;values[at++]=w.to;values[at++]=w.input;}
 for(int i=0;i<snapshot.group_count;i++){const CsGroup&g=snapshot.groups[i];values[at++]=g.active;values[at++]=g.parent;values[at++]=snapshot.group_bounds_valid[i];for(int q=0;q<4;q++)values[at++]=snapshot.group_bounds[i][q];for(int q=0;q<CS_NAME;q++)values[at++]=(unsigned char)g.name[q];}
 for(int i=0;i<snapshot.gate_count;i++)values[at++]=snapshot.trace_gates[i];
 for(int i=0;i<snapshot.wire_count;i++)values[at++]=snapshot.trace_wires[i];
 e->SetIntArrayRegion(output,0,count,values);return e->ExceptionCheck()?0:count;
}

extern "C" JNIEXPORT jlong JNICALL Java_org_cpusim_MainActivity_nativeTicks(JNIEnv*,jclass,jlong p){return p?(jlong)cs_ticks(sim(p)):0;}

extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGateInputA(JNIEnv*,jclass,jlong p,jint i){const CsGate*g=p?cs_gate(sim(p),i):0;return g?g->in_a:-1;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGateInputB(JNIEnv*,jclass,jlong p,jint i){const CsGate*g=p?cs_gate(sim(p),i):0;return g?g->in_b:-1;}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeMoveGate(JNIEnv*,jclass,jlong p,jint i,jint x,jint y){if(p)cs_move_gate(sim(p),i,x,y);}

extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeAddGate(JNIEnv*,jclass,jlong p,jint type,jint x,jint y){return p?cs_add_gate(sim(p),(CsGateType)type,x,y,"GATE"):-1;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeConnect(JNIEnv*,jclass,jlong p,jint from,jint to,jint pin){return p?cs_connect(sim(p),from,to,pin):0;}

extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeSetBreakpoint(JNIEnv*,jclass,jlong p,jint i,jint enabled){if(p)cs_set_breakpoint(sim(p),i,enabled);}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeIsBreakpoint(JNIEnv*,jclass,jlong p,jint i){const CsSim*s=p?sim(p):0;return s&&i>=0&&i<s->gate_count?s->breakpoints[i]:0;}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeSetWatchpoint(JNIEnv*,jclass,jlong p,jint i,jint enabled,jint value){if(p)cs_set_watchpoint(sim(p),i,enabled,value);}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeIsWatchpoint(JNIEnv*,jclass,jlong p,jint i){const CsSim*s=p?sim(p):0;return s&&i>=0&&i<s->gate_count?s->watchpoints[i]:0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeStopReason(JNIEnv*,jclass,jlong p){return p?cs_stop_reason(sim(p)):0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeStopGate(JNIEnv*,jclass,jlong p){return p?cs_stop_gate(sim(p)):-1;}

extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeSave(JNIEnv*env,jclass,jlong p,jstring path){if(!p||!path)return 0;const char*name=env->GetStringUTFChars(path,0);if(!name)return 0;int ok=cs_save(sim(p),name);env->ReleaseStringUTFChars(path,name);return ok;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeLoad(JNIEnv*env,jclass,jlong p,jstring path){if(!p||!path)return 0;const char*name=env->GetStringUTFChars(path,0);if(!name)return 0;int ok=cs_load(sim(p),name);env->ReleaseStringUTFChars(path,name);return ok;}

extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeWireCount(JNIEnv*,jclass,jlong p){return p?cs_wire_count(sim(p)):0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeWireFrom(JNIEnv*,jclass,jlong p,jint i){CsSim*s=p?sim(p):0;return s&&i>=0&&i<s->wire_count?s->wires[i].from:-1;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeWireTo(JNIEnv*,jclass,jlong p,jint i){CsSim*s=p?sim(p):0;return s&&i>=0&&i<s->wire_count?s->wires[i].to:-1;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeWirePin(JNIEnv*,jclass,jlong p,jint i){CsSim*s=p?sim(p):0;return s&&i>=0&&i<s->wire_count?s->wires[i].input:-1;}
extern "C" JNIEXPORT jintArray JNICALL Java_org_cpusim_MainActivity_nativeTraceWireSnapshot(JNIEnv*e,jclass,jlong p,jint wire){if(!p)return 0;CsSim*s=sim(p);uint8_t g[CS_MAX_GATES],w[CS_MAX_WIRES];if(!cs_trace_wire_compute(s,wire,g,CS_MAX_GATES,w,CS_MAX_WIRES))return 0;jint v[CS_MAX_GATES+CS_MAX_WIRES];for(int i=0;i<s->gate_count;i++)v[i]=g[i];for(int i=0;i<s->wire_count;i++)v[s->gate_count+i]=w[i];jintArray out=e->NewIntArray(s->gate_count+s->wire_count);if(out)e->SetIntArrayRegion(out,0,s->gate_count+s->wire_count,v);return out;}
extern "C" JNIEXPORT jintArray JNICALL Java_org_cpusim_MainActivity_nativeTraceSnapshot(JNIEnv*e,jclass,jlong p,jint root){if(!p)return 0;CsSim*s=sim(p);uint8_t g[CS_MAX_GATES],w[CS_MAX_WIRES];if(!cs_trace_compute(s,root,g,CS_MAX_GATES,w,CS_MAX_WIRES))return 0;jint values[CS_MAX_GATES+CS_MAX_WIRES];for(int i=0;i<s->gate_count;i++)values[i]=g[i];for(int i=0;i<s->wire_count;i++)values[s->gate_count+i]=w[i];jintArray out=e->NewIntArray(s->gate_count+s->wire_count);if(out)e->SetIntArrayRegion(out,0,s->gate_count+s->wire_count,values);return out;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeTraceGateFlags(JNIEnv*,jclass,jlong p,jint root,jint gate){return p?cs_trace_gate_flags(sim(p),root,gate):0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeTraceWireFlags(JNIEnv*,jclass,jlong p,jint root,jint wire){return p?cs_trace_wire_flags(sim(p),root,wire):0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeRemoveGate(JNIEnv*,jclass,jlong p,jint i){return p?cs_remove_gate(sim(p),i):0;}

extern "C" JNIEXPORT jstring JNICALL Java_org_cpusim_MainActivity_nativeGateName(JNIEnv*env,jclass,jlong p,jint i){const CsGate*g=p?cs_gate(sim(p),i):0;return g?env->NewStringUTF(g->name):env->NewStringUTF("");}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeSetGateValue(JNIEnv*,jclass,jlong p,jint i,jint value){CsSim*s=p?sim(p):0;if(s&&i>=0&&i<s->gate_count)s->gates[i].value=value?1:0;}

extern "C" JNIEXPORT jintArray JNICALL Java_org_cpusim_MainActivity_nativeCreateChipFromSelection(JNIEnv*e,jclass,jlong p,jintArray ids,jint x,jint y,jstring name){
 if(!p||!ids||!name)return 0;jsize n=e->GetArrayLength(ids);if(n<=0||n>CS_MAX_GATES)return 0;
 jint values[CS_MAX_GATES],outputs[CS_MAX_GATES];e->GetIntArrayRegion(ids,0,n,values);
 const char*label=e->GetStringUTFChars(name,0);if(!label)return 0;
 int count=cs_create_custom_chip_from_selection(sim(p),values,n,x,y,label,outputs,CS_MAX_GATES);
 e->ReleaseStringUTFChars(name,label);if(count<=0)return 0;
 jintArray result=e->NewIntArray(count);if(result)e->SetIntArrayRegion(result,0,count,outputs);return result;
}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeUpdateChipFromSelection(JNIEnv*e,jclass,jlong p,jint iid,jintArray ids){
 if(!p||!ids)return 0;jsize n=e->GetArrayLength(ids);if(n<=0||n>CS_MAX_GATES)return 0;jint values[CS_MAX_GATES];
 e->GetIntArrayRegion(ids,0,n,values);return cs_update_custom_chip_instance_from_selection(sim(p),iid,values,n);
}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGateInstance(JNIEnv*,jclass,jlong p,jint gate){return p?cs_gate_instance(sim(p),gate):-1;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeChipInputCount(JNIEnv*,jclass,jlong p,jint iid){return p?cs_custom_chip_input_count(sim(p),iid):-1;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeChipInputSource(JNIEnv*,jclass,jlong p,jint iid,jint pin){return p?cs_custom_chip_input_source(sim(p),iid,pin):-1;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeSetChipInputSource(JNIEnv*,jclass,jlong p,jint iid,jint pin,jint source){return p?cs_set_custom_chip_input_source(sim(p),iid,pin,source):0;}
extern "C" JNIEXPORT jintArray JNICALL Java_org_cpusim_MainActivity_nativeDuplicateChipInstance(JNIEnv*e,jclass,jlong p,jint iid,jint x,jint y,jstring name){
 if(!p||!name)return 0;const char*label=e->GetStringUTFChars(name,0);if(!label)return 0;jint outputs[CS_MAX_GATES];
 int count=cs_duplicate_custom_chip_instance(sim(p),iid,x,y,label,outputs,CS_MAX_GATES);e->ReleaseStringUTFChars(name,label);
 if(count<=0)return 0;jintArray result=e->NewIntArray(count);if(result)e->SetIntArrayRegion(result,0,count,outputs);return result;
}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeCreateGroup(JNIEnv*e,jclass,jlong p,jintArray ids,jstring name){if(!p||!ids||!name)return -1;jsize n=e->GetArrayLength(ids);if(n<=0||n>CS_MAX_GATES)return -1;jint values[CS_MAX_GATES];e->GetIntArrayRegion(ids,0,n,values);const char*s=e->GetStringUTFChars(name,0);if(!s)return -1;int id=cs_create_group(sim(p),values,n,s);e->ReleaseStringUTFChars(name,s);return id;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeUngroup(JNIEnv*,jclass,jlong p,jint id){return p?cs_ungroup(sim(p),id):0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGateGroup(JNIEnv*,jclass,jlong p,jint i){return p?cs_gate_group(sim(p),i):-1;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGroupCount(JNIEnv*,jclass,jlong p){return p?cs_group_count(sim(p)):0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGroupActive(JNIEnv*,jclass,jlong p,jint i){return p?cs_group_active(sim(p),i):0;}
extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeGroupBounds(JNIEnv*e,jclass,jlong p,jint i,jintArray out){if(!p||!out||e->GetArrayLength(out)<4)return 0;int v[4];if(!cs_group_bounds(sim(p),i,&v[0],&v[1],&v[2],&v[3]))return 0;jint a[4]={v[0],v[1],v[2],v[3]};e->SetIntArrayRegion(out,0,4,a);return 1;}
extern "C" JNIEXPORT jstring JNICALL Java_org_cpusim_MainActivity_nativeGroupName(JNIEnv*e,jclass,jlong p,jint i){return e->NewStringUTF(p?cs_group_name(sim(p),i):"");}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeSetGateName(JNIEnv*env,jclass,jlong p,jint i,jstring value){CsSim*s=p?sim(p):0;if(!s||i<0||i>=s->gate_count||!value)return;const char*n=env->GetStringUTFChars(value,0);if(!n)return;strncpy(s->gates[i].name,n,CS_NAME-1);s->gates[i].name[CS_NAME-1]=0;env->ReleaseStringUTFChars(value,n);}

extern "C" JNIEXPORT jint JNICALL Java_org_cpusim_MainActivity_nativeHelpCount(JNIEnv*,jclass){return CS_HELP_COUNT;}
extern "C" JNIEXPORT jstring JNICALL Java_org_cpusim_MainActivity_nativeHelpTitle(JNIEnv*e,jclass,jint i){return i>=0&&i<CS_HELP_COUNT?e->NewStringUTF(cs_help_entries[i].title):e->NewStringUTF("");}
extern "C" JNIEXPORT jstring JNICALL Java_org_cpusim_MainActivity_nativeHelpSummary(JNIEnv*e,jclass,jint i){return i>=0&&i<CS_HELP_COUNT?e->NewStringUTF(cs_help_entries[i].summary):e->NewStringUTF("");}
extern "C" JNIEXPORT jstring JNICALL Java_org_cpusim_MainActivity_nativeHelpDetails(JNIEnv*e,jclass,jint i){return i>=0&&i<CS_HELP_COUNT?e->NewStringUTF(cs_help_entries[i].details):e->NewStringUTF("");}
extern "C" JNIEXPORT jstring JNICALL Java_org_cpusim_MainActivity_nativeHelpAndroid(JNIEnv*e,jclass,jint i){return i>=0&&i<CS_HELP_COUNT?e->NewStringUTF(cs_help_entries[i].android_status):e->NewStringUTF("");}
extern "C" JNIEXPORT jstring JNICALL Java_org_cpusim_MainActivity_nativeHelpPsp(JNIEnv*e,jclass,jint i){return i>=0&&i<CS_HELP_COUNT?e->NewStringUTF(cs_help_entries[i].psp_status):e->NewStringUTF("");}

extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeSetProfiling(JNIEnv*,jclass,jlong p,jint enabled){if(p)cs_set_profiling(sim(p),enabled?1:0);}
extern "C" JNIEXPORT void JNICALL Java_org_cpusim_MainActivity_nativeResetProfile(JNIEnv*,jclass,jlong p){if(p)cs_profile_reset(sim(p));}
extern "C" JNIEXPORT jstring JNICALL Java_org_cpusim_MainActivity_nativeProfileReport(JNIEnv*e,jclass,jlong p){
 if(!p)return e->NewStringUTF("No simulation loaded");CsProfile v;if(!cs_profile_get(sim(p),&v))return e->NewStringUTF("Profiling unavailable");
 char b[2048];snprintf(b,sizeof(b),"Profiling: %s\\nTicks: %llu\\nGates evaluated: %llu\\nLogic operations: %llu\\nCustom-chip executions: %llu\\nFused operations: %llu\\nExecution-plan rebuilds: %llu\\nOptimized nodes: %llu\\nConstant folds: %llu\\nCoalesced nodes: %llu\\nDeduplicated links: %llu",
 sim(p)->profile_enabled?"enabled":"disabled",(unsigned long long)v.ticks,(unsigned long long)v.gates_evaluated,(unsigned long long)v.logic_operations,(unsigned long long)v.instance_executions,(unsigned long long)v.fused_operations,(unsigned long long)v.plan_rebuilds,(unsigned long long)v.optimized_nodes,(unsigned long long)v.constant_folds,(unsigned long long)v.coalesced_nodes,(unsigned long long)v.links_deduplicated);
 return e->NewStringUTF(b);
}
