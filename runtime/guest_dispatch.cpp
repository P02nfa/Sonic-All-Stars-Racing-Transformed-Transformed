// Indirect control transfer for lifted code: guest address -> lifted function or import.
// Every miss is fatal and loud; nothing is skipped.
#include <atomic>
#include <cstdio>
#include <cstdlib>

#include "guest_dispatch_table.h"
#include "guest_layout.h"
#include "lifted_rt.h"

// Optional hook run before aborting (test harnesses turn fatal errors into recoverable failures).
extern "C" {
void (*guest_fatal_hook)(const char* msg) = nullptr;
// per-thread exclusive monitor (lifted_rt.h)
GUEST_TLS uint32_t t_excl_addr = 0;
GUEST_TLS uint32_t t_excl_armed = 0;
GUEST_TLS uint64_t t_excl_val = 0;
}

static thread_local uint32_t t_last_guest_call_target = 0;

static void dump_state(const CPUState* c) {
    for (int i = 0; i < 16; ++i)
        std::fprintf(stderr, "  r%-2d = 0x%08x%s", i, c->r[i], (i % 4 == 3) ? "\n" : "");
    std::fprintf(stderr, "  NZCV = %u%u%u%u\n", c->n, c->z, c->c, c->v);
}

[[noreturn]] static void fatal(const CPUState* c, const char* msg) {
    if (guest_fatal_hook)
        guest_fatal_hook(msg);
    std::fprintf(stderr, "\n*** %s\n", msg);
    dump_state(c);
    std::fflush(stderr);
    std::abort();
}

extern "C" GUEST_NORETURN void guest_trap(CPUState* c, uint32_t site, const char* why) {
    static char msg[256];
    std::snprintf(msg, sizeof msg, "guest trap at 0x%08x: %s", site, why);
    fatal(c, msg);
}

extern "C" GUEST_NORETURN void guest_bad_return(CPUState* c, uint32_t expected, uint32_t site) {
    static thread_local char msg[768];
    int used = std::snprintf(msg, sizeof msg,
        "call at 0x%08x returned to 0x%08x, expected 0x%08x; last guest_call target 0x%08x; registers:",
        site, c->r[15], expected, t_last_guest_call_target);
    for (int i = 0; i < 16 && used > 0 && (size_t)used < sizeof msg; ++i)
        used += std::snprintf(msg + used, sizeof msg - (size_t)used, " r%d=0x%08x", i, c->r[i]);
    fatal(c, msg);
}

// A small shared cache in front of the binary search (owner's profile, 2026-11-11: guest_call 6% of the game threads' time -
// ~15 probes into a 570 KB table per indirect branch, mostly cache misses; the renderer's per-vertex SH kernels chain their
// blocks with `bx rN`). Direct-mapped, 4096 entries, shared by all threads with no thread-local storage (a thread_local
// cache cost 2.5% of the main thread in libdyld's TLV lookups - profile 5). An entry is one 64-bit word, address << 32 |
// (table index + 1), read and written atomically, so a reader sees a whole pair or nothing it can match; the table never
// changes at run time, so a matching entry is always right.
static std::atomic<uint64_t> g_call_cache[4096];
static LiftedFnPtr lookup_cached(uint32_t key) {
    std::atomic<uint64_t>& slot = g_call_cache[((key >> 2) ^ (key >> 14)) & 4095];
    const uint64_t e = slot.load(std::memory_order_relaxed);
    if ((uint32_t)(e >> 32) == key && (uint32_t)e) return lifted_fn_table[(uint32_t)e - 1].fn;
    uint32_t lo = 0, hi = lifted_fn_count;
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2, k = lifted_fn_table[mid].key;
        if (k == key) {
            slot.store((uint64_t)key << 32 | (mid + 1), std::memory_order_relaxed);
            return lifted_fn_table[mid].fn;
        }
        if (k < key) lo = mid + 1;
        else hi = mid;
    }
    return nullptr;
}

// Linux ARM kernel user helpers (the "kuser" page at 0xFFFF0F60-0xFFFF0FFF, see the kernel's
// Documentation/arm/kernel_user_helpers.rst). libgcc's __sync_* fallbacks call them with blx.
static void kuser_helper(CPUState* c, uint32_t target) {
    switch (target) {
    case 0xFFFF0FC0: {  // __kuser_cmpxchg(oldval r0, newval r1, ptr r2): r0 = 0 and C = 1 iff stored
        uint32_t expected = c->r[0];
        bool ok = __atomic_compare_exchange_n((uint32_t*)(g_guest_mem + c->r[2]), &expected, c->r[1], false,
                                              __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
        c->r[0] = ok ? 0 : 1;
        c->c = ok ? 1 : 0;
        break;
    }
    case 0xFFFF0F60: {  // __kuser_cmpxchg64(const u64* oldval r0, const u64* newval r1, u64* ptr r2)
        uint64_t expected = ld64(c->r[0]);
        bool ok = __atomic_compare_exchange_n((uint64_t*)(g_guest_mem + c->r[2]), &expected, ld64(c->r[1]), false,
                                              __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
        c->r[0] = ok ? 0 : 1;
        c->c = ok ? 1 : 0;
        break;
    }
    case 0xFFFF0FA0:  // __kuser_memory_barrier
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        break;
    default:  // __kuser_get_tls (0xFFFF0FE0) has no callers in this library
        guest_trap(c, target, "call to an unsupported kernel user helper");
    }
    c->r[15] = c->r[14];
}

extern "C" void guest_call(CPUState* c, uint32_t target) {
    if (target >= 0xFFFF0F60u && target < 0xFFFF1000u) {
        kuser_helper(c, target);
        return;
    }
    if (target >= guest::kImportCodeBase && target < guest::kImportCodeBase + guest::kImportCodeSize) {
        uint32_t off = target - guest::kImportCodeBase;
        if (off % guest::kImportCodeStride)
            guest_trap(c, target, "branch into the middle of an import trampoline");
        guest_import_call(c, off / guest::kImportCodeStride);
        return;
    }
    // bit0 selects Thumb (interworking branch); an ARM target must be word aligned
    if (!(target & 1) && (target & 2))
        guest_trap(c, target, "indirect branch to a misaligned ARM address");
    LiftedFnPtr fn = lookup_cached(target);
    if (!fn)
        guest_trap(c, target, "indirect branch to an address with no lifted function");
    fn(c);
    t_last_guest_call_target = target;
}
