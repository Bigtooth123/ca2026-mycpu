// C12: release the address of a stack array.
#include "fault.h"

static TX_BLOCK_POOL pool;
static POOL_ARRAY(mem, 4, 12);

void tx_application_define(void *first_unused_memory)
{
    unsigned char stack[16];
    UINT status;

    (void) first_unused_memory;
    setup(&pool, mem, sizeof(mem), 12);
    expect((unsigned) stack);
    status = tx_block_release((VOID *) stack);
    if (status)
        refused(status);
    finish();
}
