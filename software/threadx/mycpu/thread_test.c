// One thread, one tick: checks the kernel start, the scheduler and the timer.
#include "tx_api.h"

#define SIMCTRL_EXIT (*(volatile unsigned *) 0x10001000u)
#define SIMCTRL_PUTC (*(volatile unsigned *) 0x10001004u)

static TX_THREAD thread;
static ULONG stack[512];

static void say(const char *s)
{
    while (*s)
        SIMCTRL_PUTC = (unsigned char) *s++;
}

static void entry(ULONG arg)
{
    (void) arg;
    say("thread start\n");
    tx_thread_sleep(2);  // needs two timer ticks
    say("thread ok\n");
    SIMCTRL_EXIT = 0;
}

void tx_application_define(void *first_unused_memory)
{
    (void) first_unused_memory;
    tx_thread_create(&thread, "t", entry, 0, stack, sizeof(stack), 1, 1,
                     TX_NO_TIME_SLICE, TX_AUTO_START);
}

int main(void)
{
    tx_kernel_enter();
    return 1;
}
