; first thing in the kernel, linker.ld puts it at 0x1000
[bits 32]
extern kernel_main
global _start

_start:
    call kernel_main
    cli
stop:
    hlt
    jmp stop
