// C6: release p0, then load from p0.
#include "fault.h"

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 4, 12);

void tx_application_define(void *first_unused_memory)
{
    unsigned p0;

    (void) first_unused_memory;
    setup(&pool, mem, sizeof(mem), 12);
    p0 = grab(&pool);
    drop(p0);
    expect(p0);
    (void) load32(p0);
    finish();
}
