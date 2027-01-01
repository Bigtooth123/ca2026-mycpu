// Trap handler of ThreadX on MyCPU: the timer tick and every exception.
#include <stdint.h>
#include "timer.h"

#define SIMCTRL_EXIT (*(volatile uint32_t *) 0x10001000u)
#define SIMCTRL_PUTC (*(volatile uint32_t *) 0x10001004u)

#define MCAUSE_INT_BIT 0x80000000u
#define MCAUSE_MTI (MCAUSE_INT_BIT | 7u)
#define POOLS_START 0x80100000u
#define POOLS_END 0x80104000u
#define RAM_END 0x84000000u
#define MTIME_LO (*(volatile uint32_t *) 0x0200bff8u)

extern void _tx_timer_interrupt(void);

static void putc_(char c)
{
    SIMCTRL_PUTC = (unsigned char) c;
}

static void puts_(const char *s)
{
    while (*s)
        putc_(*s++);
}

static void put_hex(uint32_t v)
{
    putc_('0');
    putc_('x');
    for (int i = 28; i >= 0; i -= 4)
        putc_("0123456789abcdef"[(v >> i) & 0xf]);
}

static void report(const char *name,
                   uint32_t mcause,
                   uint32_t mepc,
                   uint32_t mtval)
{
    puts_(name);
    puts_(": ");
    if (name[0] == 't' && name[1] == 'a') {
        put_hex(mtval);
        puts_(" mcause=");
        put_hex(mcause);
        puts_(" mepc=");
        put_hex(mepc);
    } else {
        puts_("mcause=");
        put_hex(mcause);
        puts_(" mepc=");
        put_hex(mepc);
        puts_(" mtval=");
        put_hex(mtval);
    }
    putc_('\n');
}

// True when mtval lies in the pool region, directly or through an alias
// (alias bits 25 to 22 cleared, as the tag hardware does).
static int in_pools(uint32_t mtval)
{
    uint32_t phys = mtval;

    if (phys >= 0x80000000u && phys < RAM_END)
        phys &= ~(0xfu << 22);
    return phys >= POOLS_START && phys < POOLS_END;
}

void (*hwtimer_hook)(uint32_t now);

void trap_handler(uint32_t mcause, uint32_t mepc, uint32_t mtval)
{
    uint32_t now = MTIME_LO;  // read first, for bp_irq

    if (mcause == MCAUSE_MTI) {
        if (hwtimer_hook) {
            hwtimer_hook(now);
            return;
        }
        hwtimer_handler();
        _tx_timer_interrupt();
        return;
    }
    if (!(mcause & MCAUSE_INT_BIT) && (mcause == 5 || mcause == 7) &&
        in_pools(mtval)) {
        report("tag", mcause, mepc, mtval);
        SIMCTRL_EXIT = 4;
    } else {
        report("trap", mcause, mepc, mtval);
        SIMCTRL_EXIT = 63;
    }
    for (;;)
        ;
}
