// CLINT tick for ThreadX on MyCPU: one tick every TX_TICK_CYCLES mtime counts.
#include "timer.h"
#include <stdint.h>

#define CLINT_BASE 0x02000000u
#define MTIME_LO (*(volatile uint32_t *) (CLINT_BASE + 0xbff8))
#define MTIME_HI (*(volatile uint32_t *) (CLINT_BASE + 0xbffc))
#define MTIMECMP_LO (*(volatile uint32_t *) (CLINT_BASE + 0x4000))
#define MTIMECMP_HI (*(volatile uint32_t *) (CLINT_BASE + 0x4004))

// Read the high word twice so a carry between the two loads cannot tear mtime.
static uint64_t mtime_read(void)
{
    uint32_t hi, lo;

    do {
        hi = MTIME_HI;
        lo = MTIME_LO;
    } while (hi != MTIME_HI);
    return ((uint64_t) hi << 32) | lo;
}

// Park the low word at all ones first, so no half-written value is below mtime.
static void mtimecmp_write(uint64_t value)
{
    MTIMECMP_LO = 0xffffffffu;
    MTIMECMP_HI = (uint32_t) (value >> 32);
    MTIMECMP_LO = (uint32_t) value;
}

volatile uint32_t hwtimer_deadline;

int hwtimer_init(void)
{
    mtimecmp_write(mtime_read() + TX_TICK_CYCLES);
    return 0;
}

int hwtimer_handler(void)
{
    hwtimer_deadline = MTIMECMP_LO;
    // Advance from the previous deadline, so trap latency does not add up.
    uint64_t next =
        ((uint64_t) MTIMECMP_HI << 32 | MTIMECMP_LO) + TX_TICK_CYCLES;
    uint64_t now = mtime_read();

    if (next <= now)
        next = now + TX_TICK_CYCLES;
    mtimecmp_write(next);
    return 0;
}
