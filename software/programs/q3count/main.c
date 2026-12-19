// SPDX-License-Identifier: MIT
// T3 Q3: the counters around my own function. q3work has a division and a
// loop. It is measured as perf does (event n on mhpmcounter<n + 2>: frozen,
// zeroed, released, frozen again), twice: in run A the final csrw
// mcountinhibit follows the work, in run B it moves one instruction later,
// after the read of mcycle. The counts depend on the core and are printed on
// perf: lines; the other lines hold on every core from T3 on.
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
#define N 20

// One division and one loop: acc += (acc ^ K) / i for i = 1..n.
__attribute__((noipa)) static uint32_t q3work(uint32_t n)
{
    uint32_t acc = 0x9e3779b9u;

    for (uint32_t i = 1; i <= n; i++)
        acc += (acc ^ 0x85ebca6bu) / i;
    return acc;
}

static void setup(void)
{
    CSRW(mcountinhibit, INHIBIT_ALL);
    CSRW(mhpmevent3, HPM_EVENT_DIVIDER_BUSY);
    CSRW(mhpmevent4, HPM_EVENT_TAKEN_BRANCH);
    CSRW(mhpmevent5, HPM_EVENT_TRAP_TAKEN);
    CSRW(mhpmevent6, HPM_EVENT_LOAD_USE_STALL);
    CSRW(mhpmevent7, HPM_EVENT_FLUSH_BUBBLE);
    CSRW(mhpmevent8, HPM_EVENT_INSTRUCTION_WAIT);
    CSRW(mhpmevent9, HPM_EVENT_DATA_WAIT);
    CSRW(mhpmevent10, HPM_EVENT_OTHER);
    CSRW(mcycle, 0);
    CSRW(minstret, 0);
    CSRW(mhpmcounter3, 0);
    CSRW(mhpmcounter4, 0);
    CSRW(mhpmcounter5, 0);
    CSRW(mhpmcounter6, 0);
    CSRW(mhpmcounter7, 0);
    CSRW(mhpmcounter8, 0);
    CSRW(mhpmcounter9, 0);
    CSRW(mhpmcounter10, 0);
}

static void report(const char *run, const uint32_t c[10])
{
    printf("perf: run %s mcycle %u\n", run, (unsigned) c[0]);
    printf("perf: run %s minstret %u\n", run, (unsigned) c[1]);
    for (int e = 1; e <= 8; e++)
        printf("perf: run %s event %d %u\n", run, e, (unsigned) c[e + 1]);
    uint32_t partition = c[2] + c[5] + c[6] + c[7] + c[8] + c[9];
    printf(
        "partition %s: mcycle - minstret %s the sum of events 1, 4, 5, 6, 7, "
        "8\n",
        run, c[0] - c[1] == partition ? "equals" : "differs from");
}

int main(void)
{
    uint32_t c[10], d[10];

    // run A: the final csrw comes before every read
    setup();
    CSRW(mcountinhibit, 0);
    uint32_t a = q3work(N);
    __asm__ volatile(ZICSR_ON
                     "csrw mcountinhibit, %2\n\t"
                     "csrr %0, mcycle\n\t"
                     "csrr %1, minstret" ZICSR_OFF
                     : "=&r"(c[0]), "=&r"(c[1])
                     : "r"(INHIBIT_ALL));
    c[2] = CSRR(mhpmcounter3);
    c[3] = CSRR(mhpmcounter4);
    c[4] = CSRR(mhpmcounter5);
    c[5] = CSRR(mhpmcounter6);
    c[6] = CSRR(mhpmcounter7);
    c[7] = CSRR(mhpmcounter8);
    c[8] = CSRR(mhpmcounter9);
    c[9] = CSRR(mhpmcounter10);

    // run B: the final csrw moves one instruction later, after the read of
    // mcycle
    setup();
    CSRW(mcountinhibit, 0);
    uint32_t b = q3work(N);
    __asm__ volatile(ZICSR_ON
                     "csrr %0, mcycle\n\t"
                     "csrw mcountinhibit, %2\n\t"
                     "csrr %1, minstret" ZICSR_OFF
                     : "=&r"(d[0]), "=&r"(d[1])
                     : "r"(INHIBIT_ALL));
    d[2] = CSRR(mhpmcounter3);
    d[3] = CSRR(mhpmcounter4);
    d[4] = CSRR(mhpmcounter5);
    d[5] = CSRR(mhpmcounter6);
    d[6] = CSRR(mhpmcounter7);
    d[7] = CSRR(mhpmcounter8);
    d[8] = CSRR(mhpmcounter9);
    d[9] = CSRR(mhpmcounter10);

    printf("work: %08x %08x\n", (unsigned) a, (unsigned) b);
    report("A", c);
    report("B", d);
    CSRW(mcountinhibit, 0);
    return a == b && c[0] - c[1] == c[2] + c[5] + c[6] + c[7] + c[8] + c[9] ? 0
                                                                            : 1;
}
