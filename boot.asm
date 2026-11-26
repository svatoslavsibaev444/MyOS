[bits 16]
[org 0x7C00]

CODE_SEG equ 0x08
DATA_SEG equ 0x10

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti

    mov [bootdrv], dl

    mov si, msg_boot
    call bios_print

    ; --- проверяем поддержку LBA-чтения ---
    mov ah, 0x41
    mov bx, 0x55AA
    int 0x13
    jc disk_error
    cmp bx, 0xAA55
    jne disk_error

    ; --- читаем ядро: 128 секторов (64 КБ) по 8 через LBA ---
    mov dl, [bootdrv]
    mov cx, 16
lba_loop:
    push cx
    mov ah, 0x42
    mov si, dap
    int 0x13
    pop cx
    jc disk_error
    add word [dap+8], 8      ; следующий LBA
    add word [dap+6], 0x100  ; следующий сегмент приёмника
    loop lba_loop

    mov si, msg_ok
    call bios_print

    ; --- копируем шрифт BIOS 8x8 в 0x8000 ---
    push ds
    mov ax, 0x1130
    mov bh, 3
    int 0x10
    mov si, bp
    mov ax, es
    mov ds, ax
    push es
    mov ax, 0x0800
    mov es, ax
    xor di, di
    mov cx, 2048
    cld
    rep movsb
    pop es
    pop ds

    ; --- A20 ---
    mov ax, 0x2401
    int 0x15

    cli
    lgdt [gdt_descriptor]
    mov eax, cr0
    or eax, 1
    mov cr0, eax

    jmp dword CODE_SEG:pm_start

disk_error:
    mov si, msg_err
    call bios_print
.halt:
    hlt
    jmp .halt

bios_print:
    lodsb
    or al, al
    jz .done
    mov ah, 0x0E
    int 0x10
    jmp bios_print
.done:
    ret

[bits 32]
pm_start:
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    jmp 0x10000

gdt_begin:
    dq 0
    dq 0x00CF9A000000FFFF
    dq 0x00CF92000000FFFF
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_begin - 1
    dd gdt_begin

dap:
    db 0x10, 0
    dw 8                ; секторов за раз
    dw 0                ; offset
    dw 0x1000           ; segment
    dq 1                ; начальный LBA 1 (сразу за загрузчиком)

bootdrv db 0

msg_boot db "Booting my OS...", 0
msg_ok   db "Kernel loaded, entering PM", 13, 10, 0
msg_err  db "DISK ERROR!", 0

times 510 - ($ - $$) db 0
dw 0xAA55
