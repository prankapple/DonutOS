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

static unsigned short last;
static unsigned elapsed;        /* PIT ticks since the last frame started */

void timer_poll(void)
{
    unsigned short now = pit_read();        /* counter counts downwards */
    elapsed += (unsigned short)(last - now);
    last = now;
}

void kmain(void)
{
    static char frame[ROWS * COLS], shown[ROWS * COLS];

    outb(0x3D4, 0x0A);                      /* hide the text cursor */
    outb(0x3D5, 0x20);

    outb(0x43, 0x34);                       /* PIT ch0, mode 2, count 65536 */
    outb(0x40, 0);
    outb(0x40, 0);
    last = pit_read();

    unsigned ticks = 1;
    for (;;) {
        donut_frame(frame, ticks);
        for (int i = 0; i < ROWS * COLS; i++) {
            if (frame[i] == shown[i])
                continue;       /* video memory is slow in VMs */
            shown[i] = frame[i];
            VGA[i] = (unsigned short)(0x0F00 | (unsigned char)frame[i]);
        }

        do
            timer_poll();
        while (elapsed < TICKS_PER_FRAME);

        /* a slow machine skips ahead instead of spinning slower */
        ticks = elapsed / TICKS_PER_FRAME;
        elapsed %= TICKS_PER_FRAME;
        if (ticks > 8)
            ticks = 8;
    }
}
