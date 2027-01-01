// C5: store a word at p0 - 4, then release p0.
#include "fault.h"

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 4, 12);

void tx_application_define(void *first_unused_memory)
{
    unsigned p0;
    UINT status;

    (void) first_unused_memory;
    setup(&pool, mem, sizeof(mem), 12);
    p0 = grab(&pool);
    expect(p0 - 4);
    store32(p0 - 4);
    status = tx_block_release((VOID *) p0);
    if (status)
        refused(status);
    finish();
}
