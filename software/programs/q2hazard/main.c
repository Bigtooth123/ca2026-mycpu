// SPDX-License-Identifier: MIT
// T4 Q2: one hazard in a loop of my own. Each round has add a1, t1, t1 and
// sw t1, 4(a1): a store whose address comes from the ALU instruction right
// before it. The loop counter is decremented first, so the branch that closes
// the loop is three instructions behind its producer and has no hazard.
// The loop is measured as perf does with n and with 2n rounds; the difference
// divided by the extra rounds is the cost of one round, free of the start
// and stop code. The counts depend on the core and are printed on perf: lines;
// the other line holds on every core from T3 on.
//
// Class privileged: the machine-mode counters and mcountinhibit, MyCPU with
// Zicsr only.

#include <mmio.h>
#include <stdint.h>
#include <stdio.h>

// Every program is built for every ARCH (also without Zicsr, where this one is
// never run): its CSR instructions are assembled with Zicsr enabled locally.
#define ZICSR_ON ".option push\n.option arch, +zicsr\n"
#define ZICSR_OFF "\n.option pop"

#define CSRR(csr)                                                         \
    ({                                                                    \
        uint32_t v_;                                                      \
        __asm__ volatile(ZICSR_ON "csrr %0, " #csr ZICSR_OFF : "=r"(v_)); \
        v_;                                                               \
    })
#define CSRW(csr, v) \
    __asm__ volatile(ZICSR_ON "csrw " #csr ", %0" ZICSR_OFF : : "r"(v))

#define INHIBIT_ALL 0x7fdu  // CY, IR, HPM3..HPM10
#define N1 100
#define N2 200

static volatile uint32_t buf[4] __attribute__((aligned(16)));

// The loop: half + half is the address of buf, so the store writes buf[1].
__attribute__((noipa)) static void rounds(uint32_t n, uint32_t half)
{
    __asm__ volatile(
        "1:\n\t"
        "addi %0, %0, -1\n\t"
        "add  a1, %1, %1\n\t"
        "sw   %1, 4(a1)\n\t"
        "bnez %0, 1b"
        : "+r"(n)
        : "r"(half)
        : "a1", "memory");
}

// Event 4 (load-use stall) on mhpmcounter6 and event 5 (flush bubble) on
// mhpmcounter7: event n is on mhpmcounter<n + 2>.
static void measure(uint32_t n, uint32_t half, uint32_t c[4])
{
    CSRW(mcountinhibit, INHIBIT_ALL);
    CSRW(mhpmevent6, HPM_EVENT_LOAD_USE_STALL);
    CSRW(mhpmevent7, HPM_EVENT_FLUSH_BUBBLE);
    CSRW(mcycle, 0);
    CSRW(minstret, 0);
    CSRW(mhpmcounter6, 0);
    CSRW(mhpmcounter7, 0);
    CSRW(mcountinhibit, 0);
    rounds(n, half);
    CSRW(mcountinhibit, INHIBIT_ALL);
    c[0] = CSRR(mcycle);
    c[1] = CSRR(minstret);
    c[2] = CSRR(mhpmcounter6);
    c[3] = CSRR(mhpmcounter7);
}

int main(void)
{
    uint32_t half = (uint32_t) (uintptr_t) buf / 2;
    uint32_t a[4], b[4];

    measure(N1, half, a);
    measure(N2, half, b);
    CSRW(mcountinhibit, 0);

    printf("work: %s\n", buf[1] == half ? "ok" : "bad");
    printf("perf: %d rounds: mcycle %u minstret %u event 4 %u event 5 %u\n", N1,
           (unsigned) a[0], (unsigned) a[1], (unsigned) a[2], (unsigned) a[3]);
    printf("perf: %d rounds: mcycle %u minstret %u event 4 %u event 5 %u\n", N2,
           (unsigned) b[0], (unsigned) b[1], (unsigned) b[2], (unsigned) b[3]);
    printf("perf: per round: cycles %u instructions %u stalls %u flushes %u\n",
           (unsigned) ((b[0] - a[0]) / (N2 - N1)),
           (unsigned) ((b[1] - a[1]) / (N2 - N1)),
           (unsigned) ((b[2] - a[2]) / (N2 - N1)),
           (unsigned) ((b[3] - a[3]) / (N2 - N1)));
    return buf[1] == half && b[1] - a[1] == 4 * (N2 - N1) ? 0 : 1;
}
