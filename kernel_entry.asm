[bits 32]
[global start]
[global irq1_asm]
[extern kmain]
[extern idt_install]
[extern kb_event]

start:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    call idt_install
    call kmain

.hang:
    hlt
    jmp .hang

irq1_asm:
    pusha
    call kb_event
    popa
    iretd
