// iOS session log and crash log, the counterpart of platform/desktop/crash_handler.cpp.
//   - stderr (all host_log output and the game's own log) goes to Documents/logs/session.txt; the previous
//     session's log is kept as session_prev.txt (older ones as session_prev2..7.txt). Visible in the Files app.
//   - fatal signals (SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT) and guest fatal errors write
//     Documents/logs/crash_<time>.txt with the host backtrace. Lifted functions are named fn_<guest address>,
//     so each such frame names the guest function; match it against analysis/ASN_functions.csv on the desktop.
//   - hang watchdog: no frame presented for kHangSeconds while the game is not paused (owner's Casino Park freeze,
//     2026-10-25, left nothing but "pause not delivered") writes Documents/logs/hang_<time>.txt with the backtrace of
//     every guest thread (each is sent SIGUSR2 in turn and writes its own backtrace).
#import <Foundation/Foundation.h>

#include <atomic>
#include <chrono>
#include <ctime>
#include <cstdio>
#include <algorithm>
#include <map>
#include <mach/mach.h>
#include <mutex>
#include <pthread.h>
#include <thread>
#include <cstring>
#include <dlfcn.h>
#include <execinfo.h>
#include <fcntl.h>
#include <signal.h>
#include <string>
#include <unistd.h>

#include "game_app.h"
#include "gl_bridge.h"
#include "imports.h"
#include "imports_internal.h"
#include "ios_platform.h"

extern "C" void (*guest_fatal_hook)(const char* msg);

namespace {

char g_crash_path[1024];
// guest_fatal_hook writes the useful diagnostic first; the ensuing SIGABRT must not truncate it.
volatile sig_atomic_t g_guest_fatal_reported = 0;

void write_report(int fd, const char* what) {
    dprintf(fd, "*** %s\n    backtrace:\n", what);
    void* frames[64];
    int n = backtrace(frames, 64);
    for (int i = 0; i < n; ++i) {
        Dl_info info{};
        if (dladdr(frames[i], &info) && info.dli_sname)
            dprintf(fd, "  #%02d %s+0x%lx\n", i, info.dli_sname, (unsigned long)((char*)frames[i] - (char*)info.dli_saddr));
        else
            dprintf(fd, "  #%02d %p\n", i, frames[i]);
    }
}

void open_and_report(const char* what) {
    int fd = open(g_crash_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        write_report(fd, what);
        close(fd);
    }
    write_report(STDERR_FILENO, what);
}

void on_signal(int sig, siginfo_t* si, void*) {
    char what[128];
    snprintf(what, sizeof what, "signal %d (%s) at address %p", sig, strsignal(sig), si ? si->si_addr : nullptr);
    if (sig == SIGABRT && g_guest_fatal_reported) {
        // Keep the guest-fatal report intact; only mirror the abort backtrace to session stderr.
        write_report(STDERR_FILENO, what);
    } else {
        open_and_report(what);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

void on_guest_fatal(const char* msg) {
    g_guest_fatal_reported = 1;
    std::string what = std::string("guest fatal: ") + msg;
    open_and_report(what.c_str());
}

// ---- hang watchdog
constexpr int kHangSeconds = 6;
std::mutex g_thr_mu;
std::map<uint32_t, pthread_t> g_threads;  // guest thread id -> host thread
std::atomic<int> g_hang_fd{-1};
std::atomic<bool> g_hang_done{false};

void on_thread_start(uint32_t id) {
    std::lock_guard<std::mutex> lk(g_thr_mu);
    g_threads[id] = pthread_self();
}
void on_thread_exit(uint32_t id) {
    std::lock_guard<std::mutex> lk(g_thr_mu);
    g_threads.erase(id);
}
// The thread's guest registers and the guest code addresses on its stack (owner, 2026-11-01: a physics worker spun
// at the start of a GP race; the host backtrace names only the lifted function, not its loop or its guest callers).
// Registers are as last stored to the state (the lifted code may hold some in host registers meanwhile); the stack
// words between 0x100000 and 0x900000 are mostly return addresses (match them against analysis/ASN_functions.csv).
void guest_state(int fd) {
    CPUState* c = guest::thread_cpu_if_any();
    if (!c || !g_guest_mem) return;
    dprintf(fd, "    guest registers:");
    for (int i = 0; i < 16; ++i) dprintf(fd, "%s r%d=%08x", i % 8 ? "" : "\n     ", i, c->r[i]);
    dprintf(fd, "\n     NZCV %u%u%u%u  s0..s3 %g %g %g %g\n", c->n, c->z, c->c, c->v, (double)*(float*)&c->s[0],
            (double)*(float*)&c->s[1], (double)*(float*)&c->s[2], (double)*(float*)&c->s[3]);
    const uint32_t sp = c->r[13];
    if (sp < 0x1000 || sp > 0xfff00000u) return;
    dprintf(fd, "    guest stack code addresses (sp %08x + offset):", sp);
    // read with vm_read_overwrite, page by page: it fails instead of faulting past the stack's top (owner, 2026-11-01:
    // a plain read ran off the main thread's stack - bus error, and the app closed instead of reporting the freeze)
    int n = 0;
    for (uint32_t o = 0; o < 0x800 && n < 40;) {
        const uint32_t a = sp + o, chunk = std::min<uint32_t>(0x800 - o, 0x1000 - (a & 0xfff));
        uint32_t buf[0x400];
        vm_size_t got = 0;
        if (vm_read_overwrite(mach_task_self(), (vm_address_t)(g_guest_mem + a), chunk, (vm_address_t)buf, &got) != KERN_SUCCESS)
            break;
        for (uint32_t k = 0; k + 4 <= got && n < 40; k += 4) {
            const uint32_t v = buf[k / 4];
            if (v >= 0x100000 && v < 0x900000) dprintf(fd, "%s +%03x:%08x", n++ % 6 ? "" : "\n     ", o + k, v);
        }
        o += chunk;
    }
    dprintf(fd, "\n");
}
void on_hang_signal(int) {
    int fd = g_hang_fd.load();
    if (fd >= 0) {
        write_report(fd, "this thread");
        guest_state(fd);
    }
    g_hang_done = true;
}

void hang_report(uint64_t frame, int idle, const char* why = nullptr) {
    time_t t = time(nullptr);
    struct tm tmv;
    localtime_r(&t, &tmv);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", &tmv);
    std::string path = ios::logs_dir() + "/hang_" + stamp + ".txt";
    int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return;
    if (why) dprintf(fd, "*** THREAD DUMP: %s (frame %llu)\n", why, (unsigned long long)frame);
    else dprintf(fd, "*** HANG: no frame presented for %d s (frame %llu)\n", idle, (unsigned long long)frame);
    std::map<uint32_t, pthread_t> threads;
    {
        std::lock_guard<std::mutex> lk(g_thr_mu);
        threads = g_threads;
    }
    std::map<uint32_t, std::string> labels;
    for (auto& e : guest::guest_threads_snapshot()) labels[e.first] = e.second;
    g_hang_fd = fd;
    for (auto& e : threads) {
        dprintf(fd, "\n  guest thread %u (%s):\n", e.first, labels.count(e.first) ? labels[e.first].c_str() : "?");
        g_hang_done = false;
        if (pthread_kill(e.second, SIGUSR2) != 0) { dprintf(fd, "    (gone)\n"); continue; }
        for (int i = 0; i < 100 && !g_hang_done; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        if (!g_hang_done) dprintf(fd, "    (no answer)\n");
    }
    g_hang_fd = -1;
    close(fd);
    char b[300];
    snprintf(b, sizeof b, "[hang] no frame for %d s at frame %llu: thread backtraces in %s\n", idle,
             (unsigned long long)frame, path.c_str());
    guest::host_log(b);
}

void watchdog() {
    uint64_t last = 0;
    auto since = std::chrono::steady_clock::now();
    bool reported = false;
    for (;;) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        uint64_t f = guest::gl_frame_count();
        {
            std::string why;
            if (guest::take_thread_dump_request(&why)) hang_report(f, 0, why.c_str());
        }
        auto now = std::chrono::steady_clock::now();
        if (f != last || app::paused() || f == 0) {
            last = f, since = now, reported = false;
            continue;
        }
        int idle = (int)std::chrono::duration_cast<std::chrono::seconds>(now - since).count();
        if (idle >= kHangSeconds && !reported) {
            reported = true;
            hang_report(f, idle);
        }
    }
}

}  // namespace

namespace ios {

void start_session_log() {
    std::string dir = logs_dir();
    [[NSFileManager defaultManager] createDirectoryAtPath:[NSString stringWithUTF8String:dir.c_str()]
                              withIntermediateDirectories:YES attributes:nil error:nil];
    // the last 8 sessions: session.txt (this one), session_prev.txt, session_prev2.txt .. session_prev7.txt (a crash
    // or hang followed by two relaunches lost its log with only two kept, owner 2026-10-26)
    std::string cur = dir + "/session.txt", prev = dir + "/session_prev.txt";
    for (int k = 7; k >= 2; --k) {
        std::string from = k == 2 ? prev : dir + "/session_prev" + std::to_string(k - 1) + ".txt";
        std::string to = dir + "/session_prev" + std::to_string(k) + ".txt";
        std::rename(from.c_str(), to.c_str());
    }
    std::rename(cur.c_str(), prev.c_str());
    if (std::freopen(cur.c_str(), "w", stderr)) setvbuf(stderr, nullptr, _IOLBF, 0);
}

void install_crash_handler() {
    time_t t = time(nullptr);
    struct tm tmv;
    localtime_r(&t, &tmv);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", &tmv);
    snprintf(g_crash_path, sizeof g_crash_path, "%s/crash_%s.txt", logs_dir().c_str(), stamp);
    struct sigaction sa{};
    sa.sa_sigaction = on_signal;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    static char altstack[64 * 1024];
    stack_t ss{};
    ss.ss_sp = altstack;
    ss.ss_size = sizeof altstack;
    sigaltstack(&ss, nullptr);
    for (int s : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) sigaction(s, &sa, nullptr);
    guest_fatal_hook = on_guest_fatal;
    struct sigaction hs{};
    hs.sa_handler = on_hang_signal;
    hs.sa_flags = SA_ONSTACK | SA_RESTART;
    sigemptyset(&hs.sa_mask);
    sigaction(SIGUSR2, &hs, nullptr);
    guest::set_thread_hooks(on_thread_start, on_thread_exit);
    std::thread(watchdog).detach();
}

}  // namespace ios
