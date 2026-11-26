#include <stdint.h>

extern void outb(uint16_t port, uint8_t val);
extern volatile int last_key;

void kb_event(void) {
    uint8_t sc;
    __asm__ volatile ("inb %1, %0" : "=a"(sc) : "Nd"(0x60));

    outb(0x20, 0x20);              /* EOI */

    if (sc & 0x80) return;         /* отпускание — игнорируем */

    if (sc == 0x01) { last_key = 27; return; }   /* ESC */

    static const char map[58] = {
        0,0, '1','2','3','4','5','6','7','8','9','0','-','=',
        '\b', 0, 'q','w','e','r','t','y','u','i','o','p','[',']','\n',
        0, 'a','s','d','f','g','h','j','k','l',';','\'','`',
        0, '\\', 'z','x','c','v','b','n','m',',','.','/', 0, 0, 0, ' '
    };
    if (sc < 58) {
        char c = map[sc];
        if (c) last_key = (unsigned char)c;
    }
}
