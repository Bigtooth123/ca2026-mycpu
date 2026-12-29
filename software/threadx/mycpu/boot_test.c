// Boot check: print a line through SimCtrl PUTC and exit with 0.
#define SIMCTRL_PUTC (*(volatile unsigned *) 0x10001004u)

int main(void)
{
    const char *s = "boot ok\n";
    while (*s)
        SIMCTRL_PUTC = (unsigned char) *s++;
    return 0;
}
