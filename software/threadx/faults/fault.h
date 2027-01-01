// Shared parts of the fault cases: the report lines and the injected accesses.
// A case ends in one of these lines, which fault-run.sh turns into the outcome:
//   done      the case ran to the end, nothing stopped it
//   api: <s>  a ThreadX call refused the request with status <s>
//   invalid:  a precondition of the case does not hold (exit code 6)
// A trap in the pools prints `tag:` (exit code 4), and the code of P2 prints
// `pdv:` (exit code 5).
#ifndef FAULT_H
#define FAULT_H

#include "pool.h"
#include "tx_api.h"

#define SIMCTRL_EXIT (*(volatile unsigned *) 0x10001000u)
#define SIMCTRL_PUTC (*(volatile unsigned *) 0x10001004u)

#define STRIDE POOL_STRIDE(12)
// The tag hardware puts the pointer tag in bits 25 to 22 of the address.
#define PHYS(a) ((a) & ~(0xfu << 22))

static inline void say(const char *s)
{
    while (*s)
        SIMCTRL_PUTC = (unsigned char) *s++;
}

// 0x and eight digits, as the trap handler prints an address
static inline void say_hex(unsigned v)
{
    say("0x");
    for (int i = 28; i >= 0; i -= 4)
        SIMCTRL_PUTC = "0123456789abcdef"[(v >> i) & 0xf];
}

static inline __attribute__((noreturn)) void end(unsigned code)
{
    SIMCTRL_EXIT = code;
    for (;;)
        ;
}

static inline __attribute__((noreturn)) void finish(void)
{
    say("done\n");
    end(0);
}

static inline __attribute__((noreturn)) void refused(UINT status)
{
    say("api: ");
    say_hex(status);
    say("\n");
    end(0);
}

static inline __attribute__((noreturn)) void invalid(const char *why)
{
    say("invalid: ");
    say(why);
    say("\n");
    end(6);
}

// The address the case is about to use, printed before the injection
static inline void expect(unsigned addr)
{
    say("expect ");
    say_hex(addr);
    say("\n");
}

// A pool of blocks of block_size bytes in mem
static inline void setup(TX_BLOCK_POOL *pool,
                         void *mem,
                         unsigned size,
                         unsigned block_size)
{
    if (tx_block_pool_create(pool, "p", block_size, mem, size))
        invalid("the pool was not created");
}

static inline unsigned grab(TX_BLOCK_POOL *pool)
{
    VOID *b;

    if (tx_block_allocate(pool, &b, TX_NO_WAIT))
        invalid("a block was not allocated");
    return (unsigned) b;
}

static inline void drop(unsigned p)
{
    if (tx_block_release((VOID *) p))
        invalid("a block was not released");
}

// p1 must be the block after p0, whatever the pointer tags are
static inline void adjacent(unsigned p0, unsigned p1)
{
    if (PHYS(p1) != PHYS(p0) + STRIDE)
        invalid("the blocks are not adjacent");
}

// The injected accesses: volatile, at an address computed as an integer
static inline void store32(unsigned addr)
{
    *(volatile unsigned *) addr = 0x5A5A5A5Au;
}

static inline void store8(unsigned addr)
{
    *(volatile unsigned char *) addr = 0x5A;
}

static inline unsigned load32(unsigned addr)
{
    return *(volatile unsigned *) addr;
}

// Each case is a program of its own, so the entry point is here.
int main(void)
{
    tx_kernel_enter();
    return 1;
}

#endif
