/* DonutOS kernel for BIOS machines: VGA text mode, PIT timing, no interrupts. */
#include "donut.h"

#define VGA ((volatile unsigned short *)0xB8000)
#define TICKS_PER_FRAME 39773u              /* 1193182 Hz / 30 */

static inline void outb(unsigned short port, unsigned char v)
{
    __asm__ volatile("outb %0, %1" : : "a"(v), "Nd"(port));
}

static inline unsigned char inb(unsigned short port)
{
    unsigned char v;
    __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}

static unsigned short pit_read(void)
{
    outb(0x43, 0x00);                       /* latch channel 0 */
    unsigned lo = inb(0x40);
    unsigned hi = inb(0x40);
    return (unsigned short)(lo | (hi << 8));
}

void kmain(void)
{
    static char frame[ROWS * COLS];

    outb(0x3D4, 0x0A);                      /* hide the text cursor */
    outb(0x3D5, 0x20);

    outb(0x43, 0x34);                       /* PIT ch0, mode 2, count 65536 */
    outb(0x40, 0);
    outb(0x40, 0);

    unsigned short last = pit_read();
    unsigned elapsed = 0;

    for (;;) {
        donut_frame(frame);
        for (int i = 0; i < ROWS * COLS; i++)
            VGA[i] = (unsigned short)(0x0E00 | (unsigned char)frame[i]);

        while (elapsed < TICKS_PER_FRAME) { /* counter counts downwards */
            unsigned short now = pit_read();
            elapsed += (unsigned short)(last - now);
            last = now;
        }
        elapsed = 0;
    }
}
