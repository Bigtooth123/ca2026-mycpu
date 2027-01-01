#ifndef MYCPU_TIMER_H
#define MYCPU_TIMER_H

#include <stdint.h>

// mtime counts clock cycles with TICK_DIVISOR 1; one value for every build.
#ifndef TX_TICK_CYCLES
#define TX_TICK_CYCLES 10000u
#endif

int hwtimer_init(void);
int hwtimer_handler(void);

// The deadline (low word of mtimecmp) of the tick taken last, for bp_jitter.
extern volatile uint32_t hwtimer_deadline;
// A workload that owns the timer (bp_irq) sets this; the trap handler then
// calls it with the mtime it read first, instead of serving the tick.
extern void (*hwtimer_hook)(uint32_t now);

#endif
