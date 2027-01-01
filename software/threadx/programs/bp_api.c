// bp_api: one allocate and, separately, one release, interrupts off, 1,000
// samples of each. The windows alternate: allocate, release, allocate, ...
#include "pool.h"
#include "timing.h"
#include "tx_api.h"

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 64, 12);
static TX_THREAD thread;
static ULONG stack[1024];

static void entry(ULONG arg)
{
    (void) arg;
    for (unsigned s = 0; s < API_SAMPLES; s++) {
        VOID *b;
        UINT got, put;
        UINT posture = tx_interrupt_control(TX_INT_DISABLE);

        MARK_START();
        got = tx_block_allocate(&pool, &b, TX_NO_WAIT);
        MARK_STOP();
        MARK_START();
        put = tx_block_release(b);
        MARK_STOP();
        tx_interrupt_control(posture);
        if (got || put)
            fail("a call failed");
    }
    say("bp_api ok\n");
    SIMCTRL_EXIT = 0;
}

void tx_application_define(void *first_unused_memory)
{
    (void) first_unused_memory;
    if (tx_block_pool_create(&pool, "a", 12, mem, sizeof(mem)))
        fail("the pool was not created");
    tx_thread_create(&thread, "t", entry, 0, stack, sizeof(stack), 2, 2,
                     TX_NO_TIME_SLICE, TX_AUTO_START);
}

int main(void)
{
    tx_kernel_enter();
    return 1;
}
