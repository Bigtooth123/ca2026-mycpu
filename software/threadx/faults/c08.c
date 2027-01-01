// C8: release p0, store a word at p0 - 4, then allocate.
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
    drop(p0);
    expect(p0 - 4);
    store32(p0 - 4);
    status = tx_block_allocate(&pool, &b, TX_NO_WAIT);
    if (status)
        refused(status);
    finish();
}
