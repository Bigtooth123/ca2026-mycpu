// bp_walk: one traversal of 64 linked 28-byte nodes, interrupts off, 1,000
// samples. A visit reads the next pointer and reads and rewrites the six words.
#include "pool.h"
#include "timing.h"
#include "tx_api.h"

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, WALK_NODES, 28);
static TX_THREAD thread;
static ULONG stack[1024];

static void entry(ULONG arg)
{
    unsigned head = 0, prev = 0, seed = TIMING_SEED;

    (void) arg;
    for (unsigned i = 0; i < WALK_NODES; i++) {
        VOID *b;
        volatile unsigned *n;

        if (tx_block_allocate(&pool, &b, TX_NO_WAIT))
            fail("allocate failed");
        n = b;
        n[0] = 0;
        for (unsigned j = 0; j < WALK_WORDS; j++)
            n[1 + j] = timing_next(&seed);
        if (prev)
            *(volatile unsigned *) prev = (unsigned) b;
        else
            head = (unsigned) b;
        prev = (unsigned) b;
    }
    for (unsigned s = 0; s < WALK_SAMPLES; s++) {
        unsigned visits = 0, sum = 0;
        UINT posture = tx_interrupt_control(TX_INT_DISABLE);

        MARK_START();
        for (unsigned p = head; p;) {
            volatile unsigned *n = (volatile unsigned *) p;

            p = n[0];
            for (unsigned j = 0; j < WALK_WORDS; j++) {
                unsigned v = n[1 + j];

                n[1 + j] = v;
                sum += v;
            }
            visits++;
        }
        MARK_STOP();
        tx_interrupt_control(posture);
        if (visits != WALK_NODES || sum != WALK_CHECKSUM)
            fail("the walk is wrong");
    }
    say("bp_walk ok\n");
    SIMCTRL_EXIT = 0;
}

void tx_application_define(void *first_unused_memory)
{
    (void) first_unused_memory;
    if (tx_block_pool_create(&pool, "w", 28, mem, sizeof(mem)))
        fail("the pool was not created");
    tx_thread_create(&thread, "t", entry, 0, stack, sizeof(stack), 2, 2,
                     TX_NO_TIME_SLICE, TX_AUTO_START);
}

int main(void)
{
    tx_kernel_enter();
    return 1;
}
