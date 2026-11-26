#include <stdint.h>

void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static void outw(uint16_t port, uint16_t val) {
    __asm__ volatile ("outw %0, %1" : : "a"(val), "Nd"(port));
}

#define VGA ((volatile uint16_t*)0xB8000)
#define W 80
#define H 25

/* Последняя нажатая клавиша (заполняет keyboard.c, читает kmain) */
volatile int last_key = 0;

/* ---------------- Вывод ---------------- */

static int cx = 0, cy = 0;

void kputc(char c) {
    if (c == '\b') {
        if (cx > 0) { cx--; VGA[cy * W + cx] = 0x0720; }
        return;
    }
    if (c == '\n') { cx = 0; cy++; }
    else {
        VGA[cy * W + cx] = (uint16_t)c | (0x0F << 8);
        if (++cx >= W) { cx = 0; cy++; }
    }
    if (cy >= H) {
        for (int i = 0; i < W * (H - 1); i++) VGA[i] = VGA[i + W];
        for (int i = W * (H - 1); i < W * H; i++) VGA[i] = 0x0720;
        cy = H - 1;
    }
}

void kprint(const char *s) { while (*s) kputc(*s++); }

static void print_uint(unsigned v) {
    char b[11];
    int i = 10;
    b[i] = 0;
    if (v == 0) { kputc('0'); return; }
    while (v) { b[--i] = (char)('0' + v % 10); v /= 10; }
    kprint(&b[i]);
}

static int kstrcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

static void vga_clear(void) {
    for (int i = 0; i < W * H; i++) VGA[i] = 0x0720;
    cx = 0; cy = 0;
}

/* ---------------- Splash ---------------- */

static void splash(void) {
    for (int y = 0; y < H; y++) {
        uint16_t cell = 0x20 | (((y / 2) & 0x0F) << 12);
        for (int x = 0; x < W; x++) VGA[y * W + x] = cell;
    }
    for (int x = 15; x < 65; x++)
        for (int y = 10; y < 14; y++)
            VGA[y * W + x] = 0x201F;

    const char *t = "   M Y O S   ---   booting...   ";
    for (int i = 0; t[i]; i++)
        VGA[11 * W + 19 + i] = (uint16_t)t[i] | (0x1F << 8);

    volatile unsigned long d;
    for (d = 0; d < 200000000UL; d++);
}

/* ---------------- IDT ---------------- */

void default_handler(void) {
    __asm__ volatile ("cli; hlt");
    for (;;);
}

static uint64_t idt[256];

static void idt_set(int n, uint32_t handler) {
    uint8_t *e = (uint8_t *)&idt[n];
    e[0] = handler & 0xFF;
    e[1] = (handler >> 8) & 0xFF;
    e[2] = 0x08;
    e[3] = 0;
    e[4] = 0;
    e[5] = 0x8E;
    e[6] = (handler >> 16) & 0xFF;
    e[7] = (handler >> 24) & 0xFF;
}

extern void irq1_asm(void);

void idt_install(void) {
    for (int i = 0; i < 256; i++) idt_set(i, (uint32_t)default_handler);
    idt_set(0x21, (uint32_t)irq1_asm);

    struct { uint16_t limit; uint32_t base; } __attribute__((packed)) idtr
        = { 256 * 8 - 1, (uint32_t)idt };
    __asm__ volatile ("lidt %0" : : "m"(idtr));

    outb(0x20, 0x11); outb(0xA0, 0x11);
    outb(0x21, 0x20); outb(0xA1, 0x28);
    outb(0x21, 0x04); outb(0xA1, 0x02);
    outb(0x21, 0x01); outb(0xA1, 0x01);
    outb(0x21, 0xFD);
    outb(0xA1, 0xFF);

    __asm__ volatile ("sti");
}

/* ---------------- GUI-примитивы ---------------- */

static uint16_t scr_backup[W * H];

/* Окно: рамка + заголовок. Содержимое рисует вызывающий код */
static void gui_window(int x, int y, int w, int h, const char *title) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            VGA[j * W + i] = 0x2017;              /* тело: серым по синему */

    for (int i = x; i < x + w; i++)               /* строка заголовка */
        VGA[y * W + i] = 0x201F;
    for (int i = 0; title[i]; i++)
        VGA[y * W + x + 2 + i] = (uint16_t)title[i] | 0x1F00;

    for (int i = x; i < x + w; i++) {             /* верх/низ рамки */
        VGA[(y + h - 1) * W + i] = (uint16_t)'-' | 0x1F00;
    }
    for (int j = y + 1; j < y + h; j++) {         /* бока */
        VGA[j * W + x] = (uint16_t)'|' | 0x1F00;
        VGA[j * W + x + w - 1] = (uint16_t)'|' | 0x1F00;
    }
}

static void gui_close_restore(void) {
    for (int i = 0; i < W * H; i++) VGA[i] = scr_backup[i];
}

static void gui_wait_esc(void) {
    for (;;) {
        int k = last_key;
        if (k == 27) { last_key = 0; return; }
        if (k) last_key = 0;                      /* прочее жмём в пол */
        __asm__ volatile ("hlt");
    }
}

/* ---------------- Приложение: Explorer ---------------- */

static void gui_explorer(void) {
    for (int i = 0; i < W * H; i++) scr_backup[i] = VGA[i];

    int x = 15, y = 4, w = 50, h = 16;
    gui_window(x, y, w, h, " My Explorer ");

    static const char *files[] = {
        "readme.txt", "kernel.c", "boot.asm",
        "keyboard.c", "autoexec.sys", "logo.bmp"
    };
    for (int f = 0; f < 6; f++) {
        const char *s = files[f];
        for (int i = 0; s[i]; i++)
            VGA[(y + 2 + f) * W + x + 4 + i] = (uint16_t)s[i] | 0x0F00;
        VGA[(y + 2 + f) * W + x + 3] = (uint16_t)'>' | 0x0E00;
    }

    const char *hint = " [ESC] close ";
    for (int i = 0; hint[i]; i++)
        VGA[(y + h - 2) * W + x + 2 + i] = (uint16_t)hint[i] | 0x0A00;

    gui_wait_esc();
    gui_close_restore();
}

/* ---------------- Команды ---------------- */

static void cmd_info(void) {
    uint32_t a, b, c, d;
    __asm__ volatile ("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0));
    char vendor[13];
    *(uint32_t *)(vendor + 0) = b;
    *(uint32_t *)(vendor + 4) = d;
    *(uint32_t *)(vendor + 8) = c;
    vendor[12] = 0;

    unsigned mem = *(volatile const uint16_t *)0x413;  /* BIOS: базовая память, КБ */

    kprint("=== MyOS v0.2 ===\n");
    kprint("Video : VGA text 80x25\n");
    kprint("CPU   : "); kprint(vendor); kputc('\n');
    kprint("Mem   : "); print_uint(mem); kprint(" KB\n");
    kprint("Input : PS/2 keyboard (IRQ1)\n");
}

static void cmd_shutdown(void) {
    kprint("Shutting down...\n");
    outw(0x604, 0x2000);      /* QEMU: ACPI PM1a control */
    outw(0xB004, 0x2000);     /* Bochs-совместимый порт */
    kprint("ACPI shutdown not supported here. Close QEMU window.\n");
    __asm__ volatile ("cli; hlt");
    for (;;);
}

static void cmd_reboot(void) {
    kprint("Rebooting...\n");
    for (volatile int i = 0; i < 1000000; i++);
    outb(0x64, 0xFE);         /* 8042: pulse reset */
    for (;;);
}

static void cmd_sleep(void) {
    kprint("Sleeping... press any key to wake up.\n");
    for (;;) {
        if (last_key) { last_key = 0; break; }
        __asm__ volatile ("hlt");
    }
    kprint("Woke up!\n");
}

static void shell_exec(const char *cmd) {
    if (cmd[0] == 0) { kprint("MyOS> "); return; }

    if      (!kstrcmp(cmd, "info.system"))   cmd_info();
    else if (!kstrcmp(cmd, "open.explorer")) gui_explorer();
    else if (!kstrcmp(cmd, "power.shutdown")) cmd_shutdown();
    else if (!kstrcmp(cmd, "power.restart"))  cmd_reboot();
    else if (!kstrcmp(cmd, "power.sleep"))    cmd_sleep();
    else if (!kstrcmp(cmd, "clear"))          { vga_clear(); }
    else if (!kstrcmp(cmd, "help")) {
        kprint("Commands:\n");
        kprint("  info.system    - system info\n");
        kprint("  open.explorer  - file explorer window (ESC to close)\n");
        kprint("  power.shutdown - power off\n");
        kprint("  power.restart  - reboot\n");
        kprint("  power.sleep    - sleep until keypress\n");
        kprint("  clear          - clear screen\n");
    }
    else {
        kprint("Unknown command: "); kprint(cmd); kputc('\n');
        kprint("Type 'help' for list.\n");
    }

    kprint("MyOS> ");
}

/* ---------------- Оболочка ---------------- */

static char inbuf[64];
static int inlen = 0;

static void shell_key(int k) {
    if (k == '\n') {
        kputc('\n');
        inbuf[inlen] = 0;
        shell_exec(inbuf);
        inlen = 0;
    } else if (k == '\b') {
        if (inlen > 0) { inlen--; kputc('\b'); }
    } else if (k == 27) {
        /* ESC в шелле игнорируем */
    } else if (k >= 32 && k < 127) {
        if (inlen < 63) { inbuf[inlen++] = (char)k; kputc((char)k); }
    }
}

void kmain(void) {
    splash();
    vga_clear();
    kprint("MyOS v0.2 - C kernel + GUI shell\n");
    kprint("Type 'help' for commands.\n");
    kprint("MyOS> ");

    for (;;) {
        int k = last_key;
        if (k) { last_key = 0; shell_key(k); }
        __asm__ volatile ("hlt");
    }
}
