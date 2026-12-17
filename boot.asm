; MiniOS bootloader
; the BIOS loads this sector (512 bytes) at 0x7C00 and runs it

[org 0x7c00]
[bits 16]

KERNEL_ADDR equ 0x1000
KERNEL_SECTORS equ 32       ; 32 sectors = 16 KB

start:
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00          ; stack goes below us
    mov [boot_drive], dl    ; BIOS gives us the boot drive in dl

    mov si, msg_start
    call print

    ; load the kernel from disk (BIOS int 13h, ah=2)
    mov ah, 0x02
    mov al, KERNEL_SECTORS
    mov ch, 0               ; cylinder
    mov cl, 2               ; sector (sector 1 is us)
    mov dh, 0               ; head
    mov dl, [boot_drive]
    mov bx, KERNEL_ADDR     ; load to es:bx
    int 0x13
    jc disk_error           ; carry flag = error

    mov si, msg_loaded
    call print
    mov si, msg_pm
    call print

    ; switch to 32-bit protected mode
    cli
    lgdt [gdt_descriptor]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp 0x08:start32

disk_error:
    mov si, msg_error
    call print
    jmp $

; print the string at si
print:
    lodsb
    cmp al, 0
    je print_done
    mov ah, 0x0e
    int 0x10
    jmp print
print_done:
    ret

; GDT with a null entry, a code segment and a data segment (both 0 - 4 GB)
gdt_start:
    dq 0
    dq 0x00CF9A000000FFFF   ; code, selector 0x08
    dq 0x00CF92000000FFFF   ; data, selector 0x10
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

[bits 32]
start32:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000
    jmp KERNEL_ADDR

boot_drive db 0
msg_start db "[BOOT] Bootloader started", 13, 10, 0
msg_loaded db "[BOOT] Kernel loaded at 0x1000", 13, 10, 0
msg_pm db "[BOOT] Switching to 32-bit protected mode", 13, 10, 0
msg_error db "[BOOT] Disk read error!", 0

times 510 - ($ - $$) db 0
dw 0xaa55
