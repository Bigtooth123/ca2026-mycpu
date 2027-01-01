// C13(k): a pool of one block: allocate p, release, do k - 1 allocate and
// release pairs, allocate and hold, then store to p. k is -DK=<k>, 1 to 31.
#include "fault.h"

#ifndef K
#define K 1
#endif
_Static_assert(K >= 1 && K <= 31, "K is 1 to 31");

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 1, 12);

void tx_application_define(void *first_unused_memory)
{
    unsigned p, q;

    (void) first_unused_memory;
    setup(&pool, mem, sizeof(mem), 12);
    p = grab(&pool);
    drop(p);
    for (int i = 1; i < K; i++) {
        q = grab(&pool);
        drop(q);
    }
    q = grab(&pool);
    if (PHYS(q) != PHYS(p))
        invalid("the block changed");
    expect(p);
    store32(p);
    finish();
}
