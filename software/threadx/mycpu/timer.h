#ifndef MYCPU_TIMER_H
#define MYCPU_TIMER_H

// mtime counts clock cycles with TICK_DIVISOR 1; one value for every build.
#ifndef TX_TICK_CYCLES
#define TX_TICK_CYCLES 10000u
#endif

int hwtimer_init(void);
int hwtimer_handler(void);

#endif
