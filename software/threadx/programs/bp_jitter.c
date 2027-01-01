// bp_jitter: a high-priority thread is released every 2 ticks; a sample is
// mtime at the end of its job minus the deadline of the tick that released it
// (timer.c records it). A low-priority thread uses the pool all the time.
#include <stdint.h>
#include "pool.h"
#include "timer.h"
#include "timing.h"
#include "tx_api.h"

#define MTIME_LO (*(volatile uint32_t *) 0x0200bff8u)

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 64, 12);
static TX_THREAD high, low;
static ULONG stack_high[1024], stack_low[1024];

static unsigned samples[JITTER_SAMPLES];

// The job: allocate a block, fill it and release it
static void job(void)
{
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

static void entry_low(ULONG arg)
{
    (void) arg;
    for (;;)
        job();
}

static void entry_high(ULONG arg)
{
    ULONG release = tx_time_get();
    unsigned missed = 0, got = 0;

    (void) arg;
    for (unsigned n = 0; n < JITTER_SAMPLES; n++) {
        ULONG now;
        unsigned start, d;

        release += 2;
        now = tx_time_get();
        if (release <= now) {  // the tick of this release has passed
            missed++;
            continue;
        }
        tx_thread_sleep(release - now);
        start = hwtimer_deadline;
        job();
        d = MTIME_LO - start;
        samples[got++] = d;
        if (d > 2 * TX_TICK_CYCLES)
            missed++;
    }
    for (unsigned i = 0; i < got; i++) {
        say("bp_jitter ");
        say_num(samples[i]);
        say("\n");
    }
    say("bp_jitter missed ");
    say_num(missed);
    say("\nbp_jitter ok\n");
    SIMCTRL_EXIT = 0;
}

void tx_application_define(void *first_unused_memory)
{
    (void) first_unused_memory;
    if (tx_block_pool_create(&pool, "j", 12, mem, sizeof(mem)))
        fail("the pool was not created");
    tx_thread_create(&high, "h", entry_high, 0, stack_high, sizeof(stack_high),
                     1, 1, TX_NO_TIME_SLICE, TX_AUTO_START);
    tx_thread_create(&low, "l", entry_low, 0, stack_low, sizeof(stack_low), 3,
                     3, TX_NO_TIME_SLICE, TX_AUTO_START);
}

int main(void)
{
    tx_kernel_enter();
    return 1;
}
