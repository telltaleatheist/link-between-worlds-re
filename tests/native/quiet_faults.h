// For test programs that run game code which can really fault: a fault (SIGSEGV, SIGBUS, SIGFPE, SIGILL) or an abort
// (SIGABRT: a failed assert, an uncaught exception) prints one line naming the signal and, where the system gives it,
// the faulting address, then ends the program with kExitTestFault. The program never dies by a signal, so the operating
// system writes no crash report and shows no crash dialog (docs/native-objects.md, "Stops and their exit codes").
#ifndef ALBW_TESTS_NATIVE_QUIET_FAULTS_H
#define ALBW_TESTS_NATIVE_QUIET_FAULTS_H

#include <signal.h>
#include <stdint.h>
#include <stdlib.h>

#include <initializer_list>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace albw_test {

constexpr int kExitTestFault = 93;

// Only what a signal handler may call: write() and _Exit().
inline void quietWrite(const char* s) {
    size_t n = 0;
    while (s[n]) ++n;
#ifdef _WIN32
    (void)_write(2, s, (unsigned)n);
#else
    (void)!write(2, s, n);
#endif
}

inline const char* signalName(int sig) {
    switch (sig) {
    case SIGSEGV: return "SIGSEGV";
#ifdef SIGBUS
    case SIGBUS: return "SIGBUS";
#endif
    case SIGFPE: return "SIGFPE";
    case SIGILL: return "SIGILL";
    case SIGABRT: return "SIGABRT";
    default: return "a signal";
    }
}

[[noreturn]] inline void quietStop(int sig, bool hasAddress, const void* address) {
    quietWrite("the test program faulted: ");
    quietWrite(signalName(sig));
    if (hasAddress) {
        char hex[2 + 16 + 1] = "0x";
        uintptr_t a = (uintptr_t)address;
        int digits = 2 * (int)sizeof a;
        for (int i = 0; i < digits; i++) hex[2 + i] = "0123456789ABCDEF"[(a >> (4 * (digits - 1 - i))) & 0xF];
        hex[2 + digits] = 0;
        quietWrite(" at ");
        quietWrite(hex);
    }
    quietWrite("\n");
    _Exit(kExitTestFault);
}

#ifdef _WIN32
inline void quietHandler(int sig) { quietStop(sig, false, nullptr); }
#else
// A memory fault the processor raised names the address it touched (0 for a write through null); a signal sent by a program
// (raise, kill: SI_USER on macOS, a code of 0 or below on Linux) has none.
inline void quietHandler(int sig, siginfo_t* info, void*) {
    const bool memory = sig == SIGSEGV || sig == SIGBUS;
    const bool fromCpu = info && info->si_code > 0 && info->si_code != SI_USER;
    quietStop(sig, memory && fromCpu, memory && fromCpu ? info->si_addr : nullptr);
}
#endif

// Installs the handler for every signal above; a program that catches one of them itself installs its own after.
inline void installQuietFaults() {
#ifdef _WIN32
    for (int sig : {SIGSEGV, SIGFPE, SIGILL, SIGABRT}) signal(sig, quietHandler);
#else
    struct sigaction sa = {};
    sa.sa_sigaction = quietHandler;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    for (int sig : {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT}) sigaction(sig, &sa, nullptr);
#endif
}

}  // namespace albw_test

#endif
