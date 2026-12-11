#include <stdint.h>
#include <stddef.h>
#define UART0_DR (*(volatile uint32_t *)0x4000C000)
void uart_puts(const char *s) { while (*s) UART0_DR = (uint32_t)*s++; }
void uart_putu(uint32_t v) {
    char b[11]; int i = 10; b[i] = 0;
    do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v);
    uart_puts(&b[i]);
}
void sh_exit(int code) {
    /* semihosting SYS_EXIT_EXTENDED (0x20) with reason ApplicationExit */
    uint32_t block[2] = { 0x20026, (uint32_t)code };
    register uint32_t r0 __asm__("r0") = 0x20;
    register uint32_t *r1 __asm__("r1") = block;
    __asm__ volatile ("bkpt 0xAB" : : "r"(r0), "r"(r1) : "memory");
    for (;;) {}
}
