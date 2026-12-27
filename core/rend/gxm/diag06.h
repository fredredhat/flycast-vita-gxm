#define GUI06_CLOCKS 1
#pragma once
#include "perf01.h"
#include <atomic>
#include <cstdio>
#include <psp2/ctrl.h>
#if GUI06_CLOCKS
#include <psp2/kernel/threadmgr.h>
#endif
namespace Diag06 {
using Tick=Perf01::Tick;
enum Stage { ParseTA, Geometry, Textures, StartGxm, DrawGxm, EndGxm, FinishGxm,
             WaitScene, WaitRelease, Retry, CompileBlock, AudioBatch, DiscData, Count };
struct Metric {
    std::atomic<unsigned> calls{0},us{0},peak{0};
};
struct State {
    Metric data[Count];
    std::atomic<unsigned> active{0},writing{0};
    std::atomic<int> worker{-1};
};
inline State& state(){ static State instance; return instance; }
inline int tid(){
#if GUI06_CLOCKS
    return sceKernelGetThreadId();
#else
    return -1;
#endif
}
inline void identifyWorker(){state().worker.store(tid());}
inline bool cpu(int id,Tick& result){
#if GUI06_CLOCKS
    SceKernelThreadInfo info{};
    info.size=sizeof(info);
    if(id>0 && sceKernelGetThreadInfo(id,&info)>=0){
        static_assert(sizeof(info.runClocks)==sizeof(result),"thread clock size");
        __builtin_memcpy(&result,&info.runClocks,sizeof(result));
        return true;
    }
#else
    (void)id; (void)result;
#endif
    return false;
}
struct Scope {
    Stage index;
    unsigned epoch;
    Tick begin;
    explicit Scope(Stage s):index(s),epoch(state().active.load(std::memory_order_relaxed)),
        begin(epoch?Perf01::nowUs():0){}
    ~Scope(){
        if(!epoch) return;
        unsigned elapsed=unsigned(Perf01::nowUs()-begin);
        State& st=state();
        st.writing.fetch_add(1);
        if(st.active.load()==epoch){
            Metric& m=st.data[index];
            m.us.fetch_add(elapsed,std::memory_order_relaxed);
            m.calls.fetch_add(1,std::memory_order_relaxed);
            unsigned v=m.peak.load(std::memory_order_relaxed);
            while(v<elapsed && !m.peak.compare_exchange_weak(v,elapsed,std::memory_order_relaxed)){}
        }
        st.writing.fetch_sub(1);
    }
};
struct ThreadClock {
    int id=-1;
    Tick before=0,after=0;
    bool valid=false;
    void start(int key){ id=key; valid=cpu(id,before); }
    void finish(int key){valid=valid && id==key && cpu(id,after) && after>before;}
    void print(std::FILE* f,const char* label)const{
        if(valid) std::fprintf(f,"%s_runClocks_delta=%llu\n",label,(unsigned long long)(after-before));
        else std::fprintf(f,"%s_runClocks_delta=NA\n",label);
    }
};
struct Window {
    Tick started=0,held=0,duration=0;
    unsigned seq=0;
    bool latched=false,pending=false,threaded=false;
    ThreadClock ui,sh;
    void start(Tick now){
        State& st=state();
        for(auto& m:st.data){ m.calls.store(0); m.us.store(0); m.peak.store(0); }
        ui.start(tid());
        sh.start(st.worker.load());
        threaded=Perf19::threaded().load()!=0;
        started=now;
        if(++seq==0) ++seq;
        st.active.store(seq);
    }
    void stop(Tick now){
        state().active.store(0);
        duration=now-started;
        ui.finish(tid());
        sh.finish(state().worker.load());
        pending=true;
    }
    void save(){
        if(!pending || state().writing.load()!=0) return;
        pending=false;
        const char* labels[Count]={"TA_parse","geometry","textures_incl_finish","GXM_start_incl_finish",
         "GXM_draw","GXM_end_queue","GXM_finish_nested","render_wait_scene","SH4_wait_release",
         "retry_sleep","JIT_compile","AICA_update","GD_data_read"};
        std::FILE* f=std::fopen("ux0:/data/neon01_cpu.txt","a");
        if(!f) return;
        const unsigned frames=state().data[EndGxm].calls.load();
        std::fprintf(f,"\nNEON01 capture=%u start_us=%llu wall_us=%llu threaded=%u submitted=%u\n",
          seq,(unsigned long long)started,(unsigned long long)duration,unsigned(threaded),frames);
        ui.print(f,"main");
        if(threaded) sh.print(f,"SH4");
        else std::fputs("SH4=main (single thread)\n",f);
        std::fputs("stage,calls,total_wall_us,peak_us,us_per_submission\n",f);
        for(unsigned i=0;i<Count;i++){
            const Metric& m=state().data[i];
            unsigned total=m.us.load();
            std::fprintf(f,"%s,%u,%u,%u,",labels[i],m.calls.load(),total,m.peak.load());
            if(frames) std::fprintf(f,"%u\n",total/frames);
            else std::fputs("NA\n",f);
        }
        std::fputs("END NEON01\n",f);
        std::fclose(f);
    }
    void poll(){
        Tick now=Perf01::nowUs();
        if(state().active.load()){
            if(now-started>=20000000ULL){stop(now);save();}
            return;
        }
        if(pending){save();return;}
        SceCtrlData pad{};
        if(sceCtrlPeekBufferPositive(0,&pad,1)<=0){held=0;return;}
        if(!(pad.buttons&SCE_CTRL_SELECT)){latched=false;held=0;return;}
        if(latched)return;
        if(!held)held=now;
        if(now-held>=1000000ULL){latched=true;start(now);}
    }
};
}
