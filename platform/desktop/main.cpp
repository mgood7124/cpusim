#include "sim.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
static void usage(const char *exe) {
 std::printf("CPUSim portable simulator (Windows x64)\n\nUsage: %s [project.cps] [--ticks COUNT] [--save OUTPUT.cps]\n  --ticks COUNT  Advance by COUNT ticks\n  --save FILE    Save resulting project\n  --help         Show help\n",exe);
}
int main(int argc,char **argv) {
 const char *input=nullptr,*output=nullptr; unsigned int ticks=0;
 for(int i=1;i<argc;i++) {
  if(!std::strcmp(argv[i],"--help")||!std::strcmp(argv[i],"-h")){usage(argv[0]);return 0;}
  if(!std::strcmp(argv[i],"--ticks")) {
   if(++i>=argc||argv[i][0]=='-'){usage(argv[0]);return 2;}
   char *end=nullptr; unsigned long long n=std::strtoull(argv[i],&end,10);
   if(!end||*end||n>UINT_MAX){std::fprintf(stderr,"Invalid tick count.\n");return 2;}
   ticks=(unsigned int)n; continue;
  }
  if(!std::strcmp(argv[i],"--save")){if(++i>=argc){usage(argv[0]);return 2;}output=argv[i];continue;}
  if(argv[i][0]=='-'){std::fprintf(stderr,"Unknown option: %s\n",argv[i]);return 2;}
  if(input){std::fprintf(stderr,"Only one input project may be specified.\n");return 2;} input=argv[i];
 }
 CsSim *sim=(CsSim*)cs_memory_alloc(sizeof(CsSim));
 if(!sim){std::fprintf(stderr,"Unable to allocate simulator state.\n");return 3;}
 cs_init(sim);
 if(input&&!cs_load(sim,input)){std::fprintf(stderr,"Could not load project: %s\n",input);cs_memory_free(sim,sizeof(CsSim));return 4;}
 if(ticks&&!cs_run_ticks(sim,ticks)){std::fprintf(stderr,"Simulation stopped before completing requested ticks.\n");cs_memory_free(sim,sizeof(CsSim));return 5;}
 if(output&&!cs_save(sim,output)){std::fprintf(stderr,"Could not save project: %s\n",output);cs_memory_free(sim,sizeof(CsSim));return 6;}
 std::printf("CPUSim project: %s\n",input?input:"(new empty project)");
 std::printf("Gates: %d/%d  Wires: %d/%d\n",cs_gate_count(sim),CS_MAX_GATES,cs_wire_count(sim),CS_MAX_WIRES);
 std::printf("Ticks: %llu  Requested this run: %u\n",cs_ticks(sim),ticks);
 if(output)std::printf("Saved: %s\n",output);
 cs_memory_free(sim,sizeof(CsSim));return 0;
}
