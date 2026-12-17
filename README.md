# MiniOS

Operating Systems project: a minimal OS with its own bootloader and kernel, written in Assembly and C.

- `boot.asm`: 512-byte bootloader. Loads the kernel from disk and switches to 32-bit protected mode.
- `entry.asm`: calls the C kernel.
- `kernel.c`: memory manager (first fit, 64 KB in 1 KB blocks), process table, round robin scheduler, and a dashboard drawn on screen.

## Build and run
Needs `nasm`, `gcc`, `ld` and `qemu-system-i386`.
```
make
make run
```
