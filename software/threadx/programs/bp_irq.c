// bp_irq: the cycles from the deadline in mtimecmp to the first read of mtime
// in the C trap handler, for 1,000 interrupts, while a thread allocates and
// releases blocks. The kernel tick is off: this program owns mtimecmp, and its
// hook takes the place of the tick. mtime stays below 2^32 in a run.
#include <stdint.h>
#include "pool.h"
#include "timer.h"
#include "timing.h"
#include "tx_api.h"

#define MTIME_LO (*(volatile uint32_t *) 0x0200bff8u)
#define MTIMECMP_LO (*(volatile uint32_t *) 0x02004000u)
#define MTIMECMP_HI (*(volatile uint32_t *) 0x02004004u)

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 64, 12);
static TX_THREAD thread;
static ULONG stack[1024];

static volatile unsigned samples[IRQ_SAMPLES];
static volatile unsigned count;
static volatile unsigned deadline;
static unsigned seed = TIMING_SEED;

// Park the low word at all ones first, so no half-written value is below mtime.
static void mtimecmp_set(unsigned lo, unsigned hi)
{
    MTIMECMP_LO = 0xffffffffu;
    MTIMECMP_HI = hi;
    MTIMECMP_LO = lo;
}

static void next_deadline(unsigned now)
{
    deadline = now + IRQ_MIN + (timing_next(&seed) & IRQ_MASK);
    mtimecmp_set(deadline, 0);
}

static void irq_hook(uint32_t now)
{
    unsigned i = count;

    samples[i] = now - deadline;
    count = i + 1;
    if (count == IRQ_SAMPLES)
        mtimecmp_set(0xffffffffu, 0xffffffffu);  // no more interrupts
    else
        next_deadline(now);
}

static void entry(ULONG arg)
{
    (void) arg;
    next_deadline(MTIME_LO);  // interrupts are on now
    while (count < IRQ_SAMPLES) {
        volatile unsigned *n;
        VOID *b;

        if (tx_block_allocate(&pool, &b, TX_NO_WAIT))
            fail("allocate failed");
        n = b;
        for (unsigned j = 0; j < 3; j++)
            n[j] = 0x5A5A5A5Au;
        if (tx_block_release(b))
            fail("release failed");
    }
    for (unsigned i = 0; i < IRQ_SAMPLES; i++) {
        say("bp_irq ");
        say_num(samples[i]);
        say("\n");
    }
    say("bp_irq ok\n");
    SIMCTRL_EXIT = 0;
}

void tx_application_define(void *first_unused_memory)
{
    (void) first_unused_memory;
    if (tx_block_pool_create(&pool, "i", 12, mem, sizeof(mem)))
        fail("the pool was not created");
    hwtimer_hook = irq_hook;
    mtimecmp_set(0xffffffffu, 0xffffffffu);  // the first tick of the kernel
    tx_thread_create(&thread, "t", entry, 0, stack, sizeof(stack), 2, 2,
                     TX_NO_TIME_SLICE, TX_AUTO_START);
}

int main(void)
{
    tx_kernel_enter();
    return 1;
}
