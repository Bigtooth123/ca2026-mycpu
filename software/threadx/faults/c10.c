// C10: a pool of one block: allocate p, release, allocate q, release p.
#include "fault.h"

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 1, 12);

void tx_application_define(void *first_unused_memory)
{
    unsigned p, q;
    UINT status;

    (void) first_unused_memory;
    setup(&pool, mem, sizeof(mem), 12);
    p = grab(&pool);
    drop(p);
    q = grab(&pool);
    if (PHYS(q) != PHYS(p))
        invalid("the block changed");
    expect(p);
    status = tx_block_release((VOID *) p);
    if (status)
        refused(status);
    finish();
}
