// Copyright (c) RISC OS Technologies 2026. All rights reserved.
// SPDX-License-Identifier: CDDL-1.0
#pragma once
#include "arm/arm.h"
#include "arm/vfp.h"
#include "jit/jit.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>
#include <memory>
#include <cstdio>
#include <cstdlib>

namespace corev5te::a15jobs {
using U=uint32_t;
constexpr U signature=0x4131354a;
// Read only on the main emulator thread. Durations are elapsed wall time
// per worker and include translation and any host scheduling delay.
struct Stats {
    uint64_t us[4]{};
    U batches=0,items=0,fallback=0,faults=0;
};
inline thread_local Stats stats;
inline uint64_t micros(){
    using namespace std::chrono;
    return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}
struct Request { U fn,arg,start,count,width,stack,size,loop,done; };
struct Team {
    ARM &main;
    Request q;
    std::mutex gate;
    std::atomic<bool> stop{false};
    std::chrono::steady_clock::time_point until;
    Team(ARM &a, Request r):main(a),q(r),until(std::chrono::steady_clock::now()+std::chrono::seconds(4)) {}
    // The guest is paused. Serialise translation and never expose I/O.
    bool map(U va,U& pa,bool write=false,bool code=false) {
        std::lock_guard<std::mutex> lock(gate);
        if (code) return main.try_job_fetch(va,pa);
        return main.try_user_phys(va,write,pa);
    }
};
struct Page {
    U pa=0;
    uint8_t *original=nullptr;
    bool dirty=false,code=false;
    alignas(16) uint8_t buf[4096];
};
struct Lane final:Bus {
    Team &team;
    std::unordered_map<U,Page> pages;
    std::unordered_map<U,U> aliases;
    bool fault=false,retry=false,completed=false;
    uint64_t elapsed=0;
    U begin,end,low,top,accessed=0,current=0;
    Lane(Team &t,U a,U b,U i):team(t),begin(a),end(b),
        low(t.q.stack+i*t.q.size),top(low+t.q.size) {}
    Page* fail(bool unsupported=false,int line=__builtin_LINE()) {
        if(getenv("A15_JOBS_TRACE") && !team.stop)
            fprintf(stderr,"lane fault line=%d start=%u va=%08x current=%08x sp=%08x\n",line,begin,accessed,current,top);
        if (unsupported) retry=true; else fault=true;
        team.stop=true;
        return nullptr;
    }
    Page* page(U a,bool wr=false,bool code=false) {
        if(team.stop)return nullptr;
        accessed=a; U va=a&~4095u;
        auto it=pages.find(va);
        if(it==pages.end()){
            if(pages.size()>=2048)return fail(true);
            U pa;
            if(!team.map(va,pa))return fail();
            if(pa&4095)return fail(true);
            for(U k=1024;k<4096;k+=1024){
                U x;
                if(!team.map(va+k,x)||x!=pa+k)return fail(true);
            }
            uint8_t *raw=team.main.bus().host_ram_span(pa,4096);
            if(!raw || !aliases.emplace(pa,va).second)return fail(true);
            it=pages.try_emplace(va).first;
            it->second.pa=pa;
            it->second.original=raw;
            std::memcpy(it->second.buf,raw,4096);
        }
        auto &p=it->second;
        if((code&&!p.code)||(wr&&!p.dirty)){
            for(U k=0;k<4096;k+=1024){
                U x;
                if(!team.map(va+k,x,wr,code)||x!=p.pa+k)return fail();
            }
            p.code|=code;
            p.dirty|=wr;
        }
        return &p;
    }
    void jit_mark_code_page(U a) override {page(a,false,true);}
    const uint8_t* host_ptr(U a) override {
        Page *p=page(a);return p?p->buf+(a&4095):nullptr;
    }
    uint8_t* host_ptr_mut(U a) override {
        Page *p=page(a,true);return p?p->buf+(a&4095):nullptr;
    }
    template<class T> T read(U a,Access *status) {
        T n=0;
        for(U i=0;i<sizeof(T);i++){
            auto b=host_ptr(a+i);
            if(!b){if(status)*status=Access::Abort;return 0;}
            n|=U(*b)<<(8*i);
        }
        if(status)*status=Access::Ok;
        return n;
    }
    template<class T> void write(U a,T value,Access *status) {
        for(U i=0;i<sizeof(T);i++){
            auto b=host_ptr_mut(a+i);
            if(!b){if(status)*status=Access::Abort;return;}
            *b=uint8_t(value>>(8*i));
        }
        if(status)*status=Access::Ok;
    }
    uint8_t read8(U a,Access*s)override{return read<uint8_t>(a,s);}
    uint16_t read16(U a,Access*s)override{return read<uint16_t>(a,s);}
    U read32(U a,Access*s)override{return read<U>(a,s);}
    void write8(U a,uint8_t v,Access*s)override{write(a,v,s);}
    void write16(U a,uint16_t v,Access*s)override{write(a,v,s);}
    void write32(U a,U v,Access*s)override{write(a,v,s);}
    void run() {
        auto start=micros();
        run_batch();
        elapsed=micros()-start;
    }
    void run_batch() {
        try {
            auto cpu=std::make_unique<ARM>(*this);
            cpu->set_arch_v7(true);
            cpu->job_worker=true;
            cpu->set_cpsr_raw(MODE_USR);
            cpu->set_swi_hook([](U,ARM&,void *ctx){
                static_cast<Lane*>(ctx)->fail(true);return true;
            },this);
            cpu->set_reg(4,team.q.fn);cpu->set_reg(5,team.q.arg);
            cpu->set_reg(6,begin);cpu->set_reg(7,end);
            cpu->set_reg(8,team.q.width);cpu->set_reg(10,low+1024);cpu->set_reg(13,top);
            cpu->set_reg(15,team.q.loop);
            auto jit=std::make_unique<Jit>();
            if(!jit->ok()){fail(true);return;}
            while(!team.stop){
                jit->run(*cpu,32768);current=cpu->reg(15);
                if(team.stop)return;
                if(cpu->mode()!=MODE_USR){fail();return;}
                if(cpu->reg(15)==team.q.done && cpu->reg(6)==end &&
                    cpu->reg(13)==top){completed=true;return;}
                if(std::chrono::steady_clock::now()>team.until){fail();return;}
            }
        } catch(...){fail(true);}
    }
};
// No guest stores are published until every worker has stopped. Independent
// items may write adjacent bytes in the same page. Conflicts retry serially.
inline int execute(ARM &cpu,Request q){
    Team team(cpu,q);
    std::vector<std::unique_ptr<Lane>> lanes;
    std::vector<std::thread> threads;
    lanes.reserve(q.width);threads.reserve(q.width);
    for(U i=0;i<q.width;++i){
        U first=q.start+i;
        U items=1+(q.count-i-1)/q.width;
        lanes.emplace_back(new Lane(team,first,first+items*q.width,i));
    }
    try { for(auto &l:lanes) threads.emplace_back(&Lane::run,l.get()); }
    catch(...) {team.stop=true;}
    for(auto &t:threads)t.join();
    if(threads.size()!=q.width)return 0;
    for(U i=0;i<q.width;++i)stats.us[i]+=lanes[i]->elapsed;
    for(auto &l:lanes)if(l->retry)return 0;
    for(auto &l:lanes)if(!l->completed)return -1;
    struct Output {
        uint8_t *dst=nullptr;
        std::array<uint8_t,4096> bytes;
        std::array<bool,4096> changed{};
    };
    std::unordered_map<U,Output> out;
    for(auto &l:lanes)for(auto &entry:l->pages){
        auto &p=entry.second;
        if(!p.dirty)continue;
        auto &o=out[p.pa];
        if(!o.dst){o.dst=p.original;std::memcpy(o.bytes.data(),p.original,4096);}
        for(U i=0;i<4096;++i){
            U va=entry.first+i;
            if(va>=l->low && va<l->top)continue;
            if(p.buf[i]==p.original[i])continue;
            if(o.changed[i])return 0;
            o.changed[i]=true;
            o.bytes[i]=p.buf[i];
        }
    }
    for(auto &kv:out){
        auto &o=kv.second;
        for(U i=0;i<4096;){
            if(!o.changed[i]){++i;continue;}
            U first=i;
            while(i<4096&&o.changed[i])++i;
            std::memcpy(o.dst+first,o.bytes.data()+first,i-first);
            cpu.bus().jit_note_write_range(kv.first+first,i-first);
        }
    }
    return int(q.count);
}
inline bool service(ARM &cpu){
    if(cpu.mode()!=MODE_USR||!cpu.arch_v7()||cpu.reg(1)!=signature)return false;
    if(getenv("A15_NO_JOBS")) { cpu.set_reg(0,0);cpu.set_cpsr_raw(cpu.cpsr()&~PSR_V);return true; }
    U addr=cpu.reg(0);
    static const U limit=std::min(4u,std::max(1u,std::thread::hardware_concurrency()/2));
    int result=int(limit);
    if(addr>=U(-9)){
        U index=0-addr;
        if(index==1)result=U(micros()/100);
        else if(index<=5)result=U(stats.us[index-2]/100);
        else if(index==6)result=stats.batches;
        else if(index==7)result=stats.items;
        else if(index==8)result=stats.fallback;
        else result=stats.faults;
    } else if(addr){
        // A recognised but malformed call must not escape to the OS dispatcher.
        auto reject=[&cpu](){
            ++stats.faults;
            cpu.set_reg(0,U(-1));
            cpu.set_cpsr_raw(cpu.cpsr()&~PSR_V);
            return true;
        };
        Request q{};
        if((addr&3)||addr>0xffffff00u)return reject();
        for(U i=0;i<sizeof q;i+=4){
            U pa;
            if(!cpu.try_user_phys(addr+i,false,pa))return reject();
            auto p=cpu.bus().host_ram_span(pa,4);
            if(!p)return reject();
            std::memcpy(reinterpret_cast<uint8_t*>(&q)+i,p,4);
        }
        q.width=std::min({limit,q.width,q.count});
        if(!q.width||q.count>0x1000000||uint64_t(q.start)+q.count+q.width>0x7fffffffu||
           ((q.loop|q.done|q.fn)&3)||(q.stack&7)||(q.size&7)||
           q.size<4096||q.size>1048576||uint64_t(q.stack)+uint64_t(q.size)*q.width>=0x100000000ull)return reject();
        auto start=micros();
        try {result=execute(cpu,q);} catch(...){result=0;}
        if(result>0){++stats.batches;stats.items+=result;}
        else if(result==0)++stats.fallback;
        else ++stats.faults;
        if(getenv("A15_JOBS_TRACE"))std::fprintf(stderr,"A15Jobs lanes=%u first=%u count=%u result=%d elapsed_us=%llu\n",q.width,q.start,q.count,result,(unsigned long long)(micros()-start));
    }
    cpu.set_reg(0,U(result));cpu.set_cpsr_raw(cpu.cpsr()&~PSR_V);return true;
}
}
