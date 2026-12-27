#pragma once
#include <chrono>
#include <cstdint>
namespace Perf01 {
using Tick=std::uint64_t;
inline Tick nowUs() {
    using namespace std::chrono;
    return static_cast<Tick>(duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count());
}
// One instance per preparation pass, including each repack attempt.
// As for pinned slots, source VRAM must be stable throughout this pass.
struct HashPass15 {
    unsigned sequence18=0;
    struct Entry {
        const void* ptr;
        std::uint32_t size,seed,value;
    };
    Entry entries[64];
    unsigned count=0;
};
}
// PERF39P: shared rendering mode flag, used to choose the retry delay.
#include <atomic>
namespace Perf19 {
inline std::atomic<unsigned>& threaded() {
    static std::atomic<unsigned> flag{0};
    return flag;
}
}
