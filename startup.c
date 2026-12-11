#include <stdint.h>
extern uint32_t _estack, _etext, _sdata, _edata, _sbss, _ebss;
int main(void);
void sh_exit(int code);
void Reset_Handler(void) {
    uint32_t *s = &_etext, *d = &_sdata;
    while (d < &_edata) *d++ = *s++;
    for (d = &_sbss; d < &_ebss; ) *d++ = 0;
    sh_exit(main());
}
void Default_Handler(void) { sh_exit(99); }
__attribute__((section(".vectors"), used))
void (*const vectors[16])(void) = {
    (void (*)(void))&_estack, Reset_Handler, Default_Handler, Default_Handler,
    Default_Handler, Default_Handler, Default_Handler, 0, 0, 0, 0,
    Default_Handler, Default_Handler, 0, Default_Handler, Default_Handler };
