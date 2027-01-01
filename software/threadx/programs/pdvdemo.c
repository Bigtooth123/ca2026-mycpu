// pdvdemo: three threads on three block pools (plain traffic, direct
// hand-offs, a timeout and a wait abort). Only thread 0 prints, so the output
// does not depend on how the threads interleave.
#include "pool.h"
#include "tx_api.h"

#define SIMCTRL_EXIT (*(volatile unsigned *) 0x10001000u)
#define SIMCTRL_PUTC (*(volatile unsigned *) 0x10001004u)

#define ROUNDS 20
#define HOLD_A 8
#define HOLD_B 4
#define HANDOFFS 100
#define SPIN_LIMIT 100000u

static POOL_ARRAY(mem_a, 64, 12);
static POOL_ARRAY(mem_b, 32, 28);
static POOL_ARRAY(mem_c, 1, 12);
static TX_BLOCK_POOL pool_a, pool_b, pool_c;
static TX_THREAD thread[3];
static ULONG stack[3][1024];

static volatile ULONG phase;     // set by thread 0, the others wait for it
static volatile ULONG done1;     // threads through the plain traffic
static volatile ULONG done2;     // threads through the hand-offs
static volatile ULONG handoffs;  // releases that gave the block to a waiter
static volatile ULONG aborted;   // set when thread 1 saw its wait aborted

static void say(const char *s)
{
    while (*s)
        SIMCTRL_PUTC = (unsigned char) *s++;
}

static void say_num(ULONG n)
{
    char buf[11];
    int i = sizeof(buf) - 1;

    buf[i] = 0;
    do {
        buf[--i] = '0' + n % 10;
        n /= 10;
    } while (n);
    say(buf + i);
}

static void fail(const char *what)
{
    say("pdvdemo: ");
    say(what);
    say("\n");
    SIMCTRL_EXIT = 1;
    for (;;)
        ;
}

static void wait_for(volatile ULONG *n, ULONG want)
{
    ULONG spins = 0;

    while (*n < want) {
        if (++spins > SPIN_LIMIT)
            fail("a wait did not end");
        tx_thread_relinquish();
    }
}

static int blocked_on_memory(TX_THREAD *t)
{
    UINT state = 0;

    tx_thread_info_get(t, TX_NULL, &state, TX_NULL, TX_NULL, TX_NULL, TX_NULL,
                       TX_NULL, TX_NULL);
    return state == TX_BLOCK_MEMORY;
}

static void wait_blocked(TX_THREAD *t)
{
    ULONG spins = 0;

    while (!blocked_on_memory(t)) {
        if (++spins > SPIN_LIMIT)
            fail("a thread never blocked");
        tx_thread_relinquish();
    }
}

static unsigned char pattern(ULONG id, ULONG r, ULONG k, ULONG j)
{
    return (id * 31 + r * 7 + k * 13 + j) & 0xff;
}

// Allocate, fill, verify and release blocks of one pool, with the threads
// interleaved between the fill and the verify.
static void traffic(ULONG id,
                    TX_BLOCK_POOL *pool,
                    unsigned char *mem,
                    ULONG size,
                    ULONG block_size,
                    ULONG hold)
{
    VOID *b[HOLD_A];

    for (ULONG r = 0; r < ROUNDS; r++) {
        for (ULONG k = 0; k < hold; k++) {
            unsigned char *p;
            ULONG off;

            if (tx_block_allocate(pool, &b[k], TX_NO_WAIT))
                fail("allocate failed");
            p = b[k];
            off = (ULONG) p - (ULONG) mem;
            if (off < POOL_HEADER || off >= size ||
                (off - POOL_HEADER) % POOL_STRIDE(block_size))
                fail("a block is outside its pool");
            for (ULONG j = 0; j < block_size; j++)
                p[j] = pattern(id, r, k, j);
        }
        tx_thread_relinquish();  // let the others fill their blocks too
        for (ULONG k = 0; k < hold; k++) {
            unsigned char *p = b[k];

            for (ULONG j = 0; j < block_size; j++)
                if (p[j] != pattern(id, r, k, j))
                    fail("a block changed");
            if (tx_block_release(b[k]))
                fail("release failed");
        }
    }
}

// Threads 1 and 2 pass the only block of pool c back and forth. The holder
// releases only when the other thread waits for memory, so the block goes to
// it directly and the free list stays empty.
static void handoff(ULONG id)
{
    TX_THREAD *other = &thread[3 - id];
    VOID *b;

    if (tx_block_allocate(&pool_c, &b, TX_WAIT_FOREVER))
        fail("first allocate failed");
    for (;;) {
        if (handoffs >= HANDOFFS) {
            if (tx_block_release(b))
                fail("release failed");
            return;
        }
        wait_blocked(other);
        if (tx_block_release(b))
            fail("release failed");
        if (pool_c.tx_block_pool_available)
            fail("the block was not handed over");
        handoffs++;
        if (tx_block_allocate(&pool_c, &b, TX_WAIT_FOREVER))
            fail("allocate failed");
    }
}

static void timeout_test(void)
{
    VOID *b, *c;
    ULONG t0;

    if (tx_block_allocate(&pool_c, &b, TX_NO_WAIT))
        fail("pool c is not free");
    t0 = tx_time_get();
    if (tx_block_allocate(&pool_c, &c, 2) != TX_NO_MEMORY)
        fail("the timeout did not come");
    if (tx_time_get() - t0 < 2)
        fail("the timeout came early");
    if (tx_block_release(b))
        fail("release failed");
}

static void abort_test(void)
{
    VOID *b;

    if (tx_block_allocate(&pool_c, &b, TX_NO_WAIT))
        fail("pool c is not free");
    phase = 4;  // thread 1 now waits for the block
    wait_blocked(&thread[1]);
    if (tx_thread_wait_abort(&thread[1]))
        fail("abort failed");
    wait_for(&aborted, 1);
    if (tx_block_release(b))
        fail("release failed");
}

static void check_free(ULONG a, ULONG b, ULONG c)
{
    if (pool_a.tx_block_pool_available != a ||
        pool_b.tx_block_pool_available != b ||
        pool_c.tx_block_pool_available != c)
        fail("a block is missing");
}

static void entry(ULONG id)
{
    VOID *b;

    traffic(id, &pool_a, mem_a, sizeof(mem_a), 12, HOLD_A);
    traffic(id, &pool_b, mem_b, sizeof(mem_b), 28, HOLD_B);
    done1++;
    if (id != 0) {
        wait_for(&phase, 2);
        handoff(id);
        done2++;
        if (id == 1) {
            wait_for(&phase, 4);
            if (tx_block_allocate(&pool_c, &b, TX_WAIT_FOREVER) !=
                TX_WAIT_ABORTED)
                fail("the wait was not aborted");
            aborted = 1;
        }
        return;
    }
    wait_for(&done1, 3);
    check_free(64, 32, 1);
    say("pools ok\n");
    phase = 2;
    wait_for(&done2, 2);
    check_free(64, 32, 1);
    say("handoffs ");
    say_num(handoffs);
    say("\n");
    timeout_test();
    say("timeout ok\n");
    abort_test();
    say("abort ok\n");
    check_free(64, 32, 1);
    say("ok\n");
    SIMCTRL_EXIT = 0;
}

void tx_application_define(void *first_unused_memory)
{
    (void) first_unused_memory;
    if (tx_block_pool_create(&pool_a, "a", 12, mem_a, sizeof(mem_a)) ||
        tx_block_pool_create(&pool_b, "b", 28, mem_b, sizeof(mem_b)) ||
        tx_block_pool_create(&pool_c, "c", 12, mem_c, sizeof(mem_c)))
        fail("a pool was not created");
    check_free(64, 32, 1);
    for (ULONG i = 0; i < 3; i++)
        if (tx_thread_create(&thread[i], "t", entry, i, stack[i],
                             sizeof(stack[i]), 2, 2, TX_NO_TIME_SLICE,
                             TX_AUTO_START))
            fail("a thread was not created");
}

int main(void)
{
    tx_kernel_enter();
    return 1;
}
