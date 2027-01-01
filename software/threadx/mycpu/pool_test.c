// Pool check: a pool in .pools, one allocate and one release.
#include "pool.h"
#include "tx_api.h"

#define SIMCTRL_EXIT (*(volatile unsigned *) 0x10001000u)
#define SIMCTRL_PUTC (*(volatile unsigned *) 0x10001004u)
#define POOLS_START 0x80100000u
#define POOLS_END 0x80104000u

static TX_BLOCK_POOL pool;
static POOL_ARRAY(pool_mem, 64, 12);

static void say(const char *s)
{
    while (*s)
        SIMCTRL_PUTC = (unsigned char) *s++;
}

void tx_application_define(void *first_unused_memory)
{
    VOID *block;
    unsigned addr = (unsigned) pool_mem;

    (void) first_unused_memory;
    if (addr < POOLS_START || addr + sizeof(pool_mem) > POOLS_END ||
        (addr & 15u) || (POOL_STRIDE(12) & 15u)) {
        say("pool: bad layout\n");
        SIMCTRL_EXIT = 1;
    }
    if (tx_block_pool_create(&pool, "p", 12, pool_mem, sizeof(pool_mem)) ||
        pool.tx_block_pool_total != 64 ||
        tx_block_allocate(&pool, &block, TX_NO_WAIT) ||
        (unsigned) block != addr + POOL_HEADER || tx_block_release(block) ||
        pool.tx_block_pool_available != 64) {
        say("pool: failed\n");
        SIMCTRL_EXIT = 2;
    }
    say("pool ok\n");
    SIMCTRL_EXIT = 0;
}

int main(void)
{
    tx_kernel_enter();
    return 1;
}
