// C2: p1 is allocated; store a word at p0 + 12, then release p1.
#include "fault.h"

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 4, 12);

void tx_application_define(void *first_unused_memory)
{
    unsigned p0, p1;
    UINT status;

    (void) first_unused_memory;
    setup(&pool, mem, sizeof(mem), 12);
    p0 = grab(&pool);
    p1 = grab(&pool);
    adjacent(p0, p1);
    expect(p0 + 12);
    store32(p0 + 12);
    status = tx_block_release((VOID *) p1);
    if (status)
        refused(status);
    finish();
}
