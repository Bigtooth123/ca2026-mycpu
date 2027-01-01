// C3: p1 is allocated; store a byte at p0 + stride.
#include "fault.h"

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 4, 12);

void tx_application_define(void *first_unused_memory)
{
    unsigned p0, p1;

    (void) first_unused_memory;
    setup(&pool, mem, sizeof(mem), 12);
    p0 = grab(&pool);
    p1 = grab(&pool);
    adjacent(p0, p1);
    expect(p0 + STRIDE);
    store8(p0 + STRIDE);
    finish();
}
