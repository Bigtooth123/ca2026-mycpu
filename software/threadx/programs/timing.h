// Shared by the workloads: the SimCtrl markers, the output and the fixed seed.
// The seed, the generator and the ranges are the same in every configuration
// and are not changed after the first commit of this file.
#ifndef THREADX_TIMING_H
#define THREADX_TIMING_H

#define SIMCTRL_EXIT (*(volatile unsigned *) 0x10001000u)
#define SIMCTRL_PUTC (*(volatile unsigned *) 0x10001004u)
#define SIMCTRL_MARK (*(volatile unsigned *) 0x10001018u)

// A window is the cycles from the store of 1 to the store of 2; the retire log
// has a line for each of them.
#define MARK_START() (SIMCTRL_MARK = 1u)
#define MARK_STOP() (SIMCTRL_MARK = 2u)

#define TIMING_SEED 0x1F2E3D4Cu

// xorshift32
static inline unsigned timing_next(unsigned *state)
{
    unsigned x = *state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

// bp_walk: 64 nodes of a next pointer and six words, 1,000 traversals. The
// words are the first 384 outputs of the generator and the checksum is their
// sum modulo 2^32, computed on the host with the same seed.
#define WALK_NODES 64u
#define WALK_WORDS 6u
#define WALK_SAMPLES 1000u
#define WALK_CHECKSUM 0xf46085a6u

// bp_api, bp_irq and bp_jitter: samples
#define API_SAMPLES 1000u
#define IRQ_SAMPLES 1000u
#define JITTER_SAMPLES 1000u
// bp_switch: rounds
#define SWITCH_ROUNDS 10000u

// bp_irq: the next interrupt comes IRQ_MIN + (random & IRQ_MASK) cycles after
// the previous one was taken.
#define IRQ_MIN 2000u
#define IRQ_MASK 1023u

static inline void say(const char *s)
{
    while (*s)
        SIMCTRL_PUTC = (unsigned char) *s++;
}

static inline void say_num(unsigned n)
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

static inline __attribute__((noreturn)) void fail(const char *what)
{
    say("workload: ");
    say(what);
    say("\n");
    SIMCTRL_EXIT = 1;
    for (;;)
        ;
}

#endif
