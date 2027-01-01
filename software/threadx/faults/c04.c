// C4: blocks of 10 bytes, which the kernel rounds to 12; store byte 10.
#include "fault.h"

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 4, 12);

void tx_application_define(void *first_unused_memory)
{
    unsigned p0;

    (void) first_unused_memory;
    setup(&pool, mem, sizeof(mem), 10);
    if (pool.tx_block_pool_block_size != 12)
        invalid("the block size was not rounded to 12");
    p0 = grab(&pool);
    expect(p0 + 10);
    store8(p0 + 10);
    finish();
}
