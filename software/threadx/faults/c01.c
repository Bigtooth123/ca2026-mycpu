// C1: p1 is free; store a word at p0 + 12, then allocate.
#include "fault.h"

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 4, 12);

void tx_application_define(void *first_unused_memory)
{
    unsigned p0;
    VOID *b;
    UINT status;

    (void) first_unused_memory;
    setup(&pool, mem, sizeof(mem), 12);
    p0 = grab(&pool);
    expect(p0 + 12);
    store32(p0 + 12);
    status = tx_block_allocate(&pool, &b, TX_NO_WAIT);
    if (status)
        refused(status);
    finish();
}
