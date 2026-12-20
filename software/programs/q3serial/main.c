// SPDX-License-Identifier: MIT
// T4 Q3: serialization. A loop that reads minstret with csrr in every round,
// and adds the reading to a sum right away: addi (the counter), csrr, add (uses
// the csrr's result), bnez. It is measured as perf does with n and with 2n
// rounds; the difference divided by the extra rounds is the cost of one round.
// The counts depend on the core and are printed on perf: lines; the other line
// holds on every core from T3 on: every csrr reads 4 more than the one before
// it, so the sum of the n readings is n * last - 2 * n * (n - 1).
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

// The loop: *sum is the sum of the readings, the result the last reading.
__attribute__((noipa)) static uint32_t rounds(uint32_t n, uint32_t *sum)
{
    uint32_t s = 0, last;

    __asm__ volatile(ZICSR_ON
                     "1:\n\t"
                     "addi %0, %0, -1\n\t"
                     "csrr %2, minstret\n\t"
                     "add  %1, %1, %2\n\t"
                     "bnez %0, 1b" ZICSR_OFF
                     : "+r"(n), "+r"(s), "=&r"(last));
    *sum = s;
    return last;
}

// Event 4 (load-use stall) on mhpmcounter6, event 5 (flush bubble) on
// mhpmcounter7 and event 8 (other) on mhpmcounter10: event n is on
// mhpmcounter<n + 2>. c: mcycle, minstret, events 4, 5 and 8.
static int measure(uint32_t n, uint32_t c[5])
{
    uint32_t sum, last;

    CSRW(mcountinhibit, INHIBIT_ALL);
    CSRW(mhpmevent6, HPM_EVENT_LOAD_USE_STALL);
    CSRW(mhpmevent7, HPM_EVENT_FLUSH_BUBBLE);
    CSRW(mhpmevent10, HPM_EVENT_OTHER);
    CSRW(mcycle, 0);
    CSRW(minstret, 0);
    CSRW(mhpmcounter6, 0);
    CSRW(mhpmcounter7, 0);
    CSRW(mhpmcounter10, 0);
    CSRW(mcountinhibit, 0);
    last = rounds(n, &sum);
    CSRW(mcountinhibit, INHIBIT_ALL);
    c[0] = CSRR(mcycle);
    c[1] = CSRR(minstret);
    c[2] = CSRR(mhpmcounter6);
    c[3] = CSRR(mhpmcounter7);
    c[4] = CSRR(mhpmcounter10);
    return sum == n * last - 2 * n * (n - 1);
}

int main(void)
{
    uint32_t a[5], b[5];

    int ok = measure(N1, a);
    ok &= measure(N2, b);
    CSRW(mcountinhibit, 0);

    printf("work: %s\n", ok ? "ok" : "bad");
    printf(
        "perf: %d rounds: mcycle %u minstret %u event 4 %u event 5 %u event 8 "
        "%u\n",
        N1, (unsigned) a[0], (unsigned) a[1], (unsigned) a[2], (unsigned) a[3],
        (unsigned) a[4]);
    printf(
        "perf: %d rounds: mcycle %u minstret %u event 4 %u event 5 %u event 8 "
        "%u\n",
        N2, (unsigned) b[0], (unsigned) b[1], (unsigned) b[2], (unsigned) b[3],
        (unsigned) b[4]);
    printf(
        "perf: per round: cycles %u instructions %u stalls %u flushes %u other "
        "%u\n",
        (unsigned) ((b[0] - a[0]) / (N2 - N1)),
        (unsigned) ((b[1] - a[1]) / (N2 - N1)),
        (unsigned) ((b[2] - a[2]) / (N2 - N1)),
        (unsigned) ((b[3] - a[3]) / (N2 - N1)),
        (unsigned) ((b[4] - a[4]) / (N2 - N1)));
    return ok && b[1] - a[1] == 4 * (N2 - N1) ? 0 : 1;
}
