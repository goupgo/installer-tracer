#pragma once
#include <psapi.h>
#include <iostream>
#include <iomanip>
#include "../src/session.hpp"
#pragma comment(lib,"psapi")
namespace it::testing {
inline U privateBytes(HANDLE p){
    PROCESS_MEMORY_COUNTERS_EX c{};
    if(!GetProcessMemoryInfo(p,(PROCESS_MEMORY_COUNTERS*)&c,sizeof(c)))throw std::runtime_error("memory counter");
    return c.PrivateUsage;
}
inline U cpuTime(HANDLE p){
    FILETIME b{},e{},k{},u{};
    if(!GetProcessTimes(p,&b,&e,&k,&u))throw std::runtime_error("cpu counter");
    return ((U(k.dwHighDateTime)<<32)|k.dwLowDateTime)+((U(u.dwHighDateTime)<<32)|u.dwLowDateTime);
}
inline U writes(HANDLE p){
    IO_COUNTERS counts{};
    if(!GetProcessIoCounters(p,&counts))throw std::runtime_error("io counter");
    return counts.WriteTransferCount;
}
inline int benchmark(const W&fixture){
    using Ms=std::chrono::duration<double,std::milli>;
    for(int round=0;round<10;round++){
        bool enabled=(round%2!=0);
        W key=guid();auto dir=fs::temp_directory_path()/(L"IT-Test-"+key);
        if(!fs::create_directory(dir))return 2;
        struct Cleanup {fs::path dir;~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}} cleanup{dir};
        HANDLE ui=GetCurrentProcess();
        U cpu0=cpuTime(ui),writes0=writes(ui),peak=0;
        std::vector<Row> rows;
        Session s([&](Row r){rows.push_back(std::move(r));});
        auto before=Clock::now();
        if(enabled){s.prepare();s.arm();}
        auto launch=Clock::now();
        Handle plainRun;
        if(enabled)s.launch(fixture,L"batch "+key);
        else plainRun=startExe(fixture,L"batch "+key,false,SW_HIDE);
        auto p=enabled?s.target.h:plainRun.h;
        auto until=launch+30s;
        do{
            if(enabled){
                peak=std::max(peak,privateBytes(ui)+privateBytes(s.helper.h));
                s.pump();
            }
            if(WaitForSingleObject(p,2)==WAIT_OBJECT_0)break;
        }while(Clock::now()<until);
        auto exited=Clock::now();
        DWORD code=0;if(!GetExitCodeProcess(p,&code)||code)return 3;
        FILETIME birth{},finish{},kernel{},user{};
        if(!GetProcessTimes(p,&birth,&finish,&kernel,&user))return 6;
        U startTicks=(U(birth.dwHighDateTime)<<32)|birth.dwLowDateTime;
        U endTicks=(U(finish.dwHighDateTime)<<32)|finish.dwLowDateTime;
        if(enabled)s.stop();
        auto finished=Clock::now();
        if(!fs::exists(dir/L"99.txt"))return 4;
        if(enabled&&(s.stats.size()!=12||s.stats[8]!=L"1"||s.stats[9]!=L"1"))return 5;
        U totalCpu=cpuTime(ui)-cpu0+(enabled?cpuTime(s.helper.h):0);
        U totalWrites=writes(ui)-writes0+(enabled?writes(s.helper.h):0);
        std::cout<<std::fixed<<std::setprecision(2)<<"MEASURE pair="<<round/2+1<<" capture="<<enabled
            <<" prepare_ms="<<Ms(launch-before).count()<<" elapsed_ms="<<Ms(exited-launch).count()
            <<" process_ms="<<double(endTicks-startTicks)/10000<<" stop_ms="<<Ms(finished-exited).count()<<" private_sample="<<peak
            <<" cpu_ms="<<double(totalCpu)/10000<<" io_written="<<totalWrites<<" rows="<<rows.size()<<std::endl;
    }
    return 0;
}
}
