#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#ifdef __linux__
#include <pthread.h>
#include <sched.h>
#endif
#ifndef CACHE_LINE_SIZE
#define CACHE_LINE_SIZE 128
#endif
constexpr std::size_t line = CACHE_LINE_SIZE;
struct alignas(line) Adjacent { std::atomic<std::uint64_t> counters[2]{}; };
struct alignas(line) PaddedCounter { std::atomic<std::uint64_t> value{0}; };
struct Padded { PaddedCounter counters[2]; };
static_assert(sizeof(PaddedCounter) == line);
static_assert(sizeof(std::atomic<std::uint64_t>) * 2 <= line);
struct Result { double ms; bool affinity; std::array<int,2> start, end; };
Result run(std::atomic<std::uint64_t>& a, std::atomic<std::uint64_t>& b,
           std::uint64_t iterations, const std::array<int,2>& cpus) {
    a.store(0); b.store(0);
    std::atomic<int> ready{0};
    std::atomic<bool> go{false};
    std::array<bool,2> pinned{false,false};
    std::array<int,2> start{-1,-1}, end{-1,-1};
    auto work = [&](int id, std::atomic<std::uint64_t>& counter) {
#ifdef __linux__
        cpu_set_t set; CPU_ZERO(&set); CPU_SET(cpus[id], &set);
        pinned[id] = pthread_setaffinity_np(pthread_self(), sizeof(set), &set)==0;
#else
        (void)cpus; (void)id;
#endif
        ready.fetch_add(1);
        while (!go.load(std::memory_order_acquire)) std::this_thread::yield();
#ifdef __linux__
        start[id]=sched_getcpu();
#endif
        for (std::uint64_t i=0; i<iterations; ++i) counter.fetch_add(1, std::memory_order_relaxed);
#ifdef __linux__
        end[id]=sched_getcpu();
#endif
    };
    std::thread t0(work,0,std::ref(a)), t1(work,1,std::ref(b));
    while (ready.load()!=2) std::this_thread::yield();
    const auto begin=std::chrono::steady_clock::now();
    go.store(true,std::memory_order_release);
    t0.join(); t1.join();
    const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
    if (a.load()!=iterations || b.load()!=iterations) throw std::runtime_error("wrong counters");
    return {ms,pinned[0] && pinned[1],start,end};
}
int main(int argc,char** argv) {
    try {
        const std::string mode=argc>1 ? argv[1] : "both";
        if (mode!="both" && mode!="adjacent" && mode!="padded") throw std::runtime_error("mode: both|adjacent|padded");
        const std::uint64_t iterations=argc>2 ? std::stoull(argv[2]) : 100'000'000;
        std::array<int,2> cpus{0,1};
#ifdef __linux__
        cpu_set_t allowed; CPU_ZERO(&allowed);
        if (sched_getaffinity(0,sizeof(allowed),&allowed)!=0) throw std::runtime_error("sched_getaffinity failed");
        int found=0;
        for(int c=0;c<CPU_SETSIZE && found<2;++c) if(CPU_ISSET(c,&allowed)) cpus[found++]=c;
        if(found<2) throw std::runtime_error("need two allowed CPUs");
#endif
        Adjacent adjacent; Padded padded;
        if (!adjacent.counters[0].is_lock_free()) throw std::runtime_error("64-bit atomics must be lock-free");
        std::cout << "iterations=" << iterations << " line=" << line << " adjacent offsets=0,"
                  << sizeof(adjacent.counters[0]) << " padded offsets=0," << sizeof(PaddedCounter) << '\n';
        std::cout << "adjacent addresses=" << &adjacent.counters[0] << ',' << &adjacent.counters[1]
                  << " padded addresses=" << &padded.counters[0].value << ',' << &padded.counters[1].value << '\n';
        auto bench=[&](bool pad) {
            auto r=pad ? run(padded.counters[0].value,padded.counters[1].value,iterations,cpus)
                       : run(adjacent.counters[0],adjacent.counters[1],iterations,cpus);
            std::cout << (pad?"padded":"adjacent") << " ms=" << r.ms << " pinned=" << r.affinity
                      << " CPUs start=" << r.start[0] << ',' << r.start[1]
                      << " end=" << r.end[0] << ',' << r.end[1] << " counters OK\n";
            return r.ms;
        };
        if(mode!="both") { bench(mode=="padded"); return 0; }
        std::array<double,5> a{},b{};
        for(int r=0;r<5;++r) {
            if(r%2==0) { a[r]=bench(false); b[r]=bench(true); }
            else { b[r]=bench(true); a[r]=bench(false); }
        }
        std::sort(a.begin(),a.end()); std::sort(b.begin(),b.end());
        std::cout << "median adjacent=" << a[2] << " padded=" << b[2] << " speedup=" << a[2]/b[2]
                  << " min adjacent=" << a[0] << " padded=" << b[0] << '\n';
    } catch(const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
