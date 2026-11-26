; =========================================================
; kernel.asm — наше ядро (грузится по адресу 0x10000)
; =========================================================
[org 0x10000]
[bits 32]

kernel_entry:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    ; чистим экран
    mov edi, 0xB8000
    mov ecx, 80 * 25
.clear:
    mov word [edi], 0x0720
    add edi, 2
    loop .clear

    ; печатаем строку ядра
    mov edi, 0xB8000
    mov esi, msg_kernel
.print:
    lodsb
    test al, al
    jz .done
    stosb
    mov al, 0x0F
    stosb
    jmp .print

.done:
    cli
.halt:
    hlt
    jmp .halt

msg_kernel db "My kernel is alive! Loaded from disk into PM.", 0

; добиваем ядро ровно до 2048 байт (4 сектора)
times 2048 - ($ - $$) db 0
