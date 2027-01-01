// bp_switch: two threads of equal priority, each allocates, fills, releases and
// relinquishes; a window is one round of both, 10,000 rounds.
#include "pool.h"
#include "timing.h"
#include "tx_api.h"

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 64, 12);
static TX_THREAD thread[2];
static ULONG stack[2][1024];

static void work(void)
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
    tx_thread_relinquish();
}

static void entry(ULONG id)
{
    if (id == 0) {
        for (unsigned r = 0; r < SWITCH_ROUNDS; r++) {
            MARK_START();
            work();  // the other thread does its work before this returns
            MARK_STOP();
        }
        say("bp_switch ok\n");
        SIMCTRL_EXIT = 0;
    }
    for (;;)
        work();
}

void tx_application_define(void *first_unused_memory)
{
    (void) first_unused_memory;
    if (tx_block_pool_create(&pool, "s", 12, mem, sizeof(mem)))
        fail("the pool was not created");
    for (ULONG i = 0; i < 2; i++)
        tx_thread_create(&thread[i], "t", entry, i, stack[i], sizeof(stack[i]),
                         2, 2, TX_NO_TIME_SLICE, TX_AUTO_START);
}

int main(void)
{
    tx_kernel_enter();
    return 1;
}
