/* DonutOS for UEFI machines (x86-64). We ask the firmware for a framebuffer,
 * calibrate the CPU timestamp counter, call ExitBootServices and from then on
 * own the machine: no firmware services, no interrupts. */
#include "donut.h"
#include "font.h"

typedef unsigned long long u64;
typedef unsigned int u32;
typedef u64 status_t;
typedef void *handle_t;

typedef struct { u32 d1; unsigned short d2, d3; unsigned char d4[8]; } guid_t;

typedef struct {
    u32 version, width, height, format, mask[4], stride;
} gop_info_t;

typedef struct {
    u32 max_mode, mode;
    gop_info_t *info;
    u64 info_size, fb_base, fb_size;
} gop_mode_t;

typedef struct {
    void *query_mode, *set_mode, *blt;
    gop_mode_t *mode;
} gop_t;

/* Only the members we use are typed; padding keeps the UEFI spec offsets. */
typedef struct {
    char hdr[24];
    void *pad0[4];
    status_t (*get_memory_map)(u64 *, void *, u64 *, u64 *, u32 *);   /* 56 */
    void *pad1[21];
    status_t (*exit_boot_services)(handle_t, u64);                    /* 232 */
    void *pad2;
    status_t (*stall)(u64);                                           /* 248 */
    status_t (*set_watchdog)(u64, u64, u64, void *);                  /* 256 */
    void *pad3[7];
    status_t (*locate_protocol)(guid_t *, void *, void **);           /* 320 */
} boot_services_t;

typedef struct {
    char hdr[24];
    void *vendor;
    u64 revision;
    void *con[6];
    void *runtime;
    boot_services_t *boot;                                            /* 96 */
} system_table_t;

_Static_assert(__builtin_offsetof(boot_services_t, exit_boot_services) == 232, "");
_Static_assert(__builtin_offsetof(boot_services_t, locate_protocol) == 320, "");
_Static_assert(__builtin_offsetof(system_table_t, boot) == 96, "");

static guid_t gop_guid = { 0x9042a9de, 0x23dc, 0x4a38,
    { 0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a } };

static unsigned char memory_map[64 * 1024] __attribute__((aligned(16)));
static char frame[ROWS * COLS], shown[ROWS * COLS];

static inline u64 rdtsc(void)
{
    u32 lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((u64)hi << 32) | lo;
}

/* One absolute pointer, so the linker emits a .reloc section and every
 * firmware is able to load the program at whatever address it likes. */
static void *volatile reloc_anchor = (void *)&reloc_anchor;

void timer_poll(void) { }       /* the timestamp counter never wraps */

static void halt(void)
{
    for (;;)
        __asm__ volatile("cli; hlt");
}

static void draw_char(volatile u32 *fb, u32 stride, u32 x, u32 y, u32 scale, char c)
{
    const unsigned char *glyph = 0;
    for (int i = 0; i < 12; i++)
        if (font_chars[i] == c)
            glyph = font[i];

    for (u32 py = 0; py < 16 * scale; py++) {
        unsigned bits = glyph ? glyph[py / (2 * scale)] : 0;
        volatile u32 *line = fb + (u64)(y + py) * stride + x;
        for (u32 px = 0; px < 8 * scale; px++)
            line[px] = (bits & (0x80 >> (px / scale))) ? 0x00FFFFFF : 0;
    }
}

status_t efi_main(handle_t image, system_table_t *st)
{
    boot_services_t *bs = st->boot;
    gop_t *gop = 0;

    (void)reloc_anchor;
    bs->set_watchdog(0, 0, 0, 0);
    if (bs->locate_protocol(&gop_guid, 0, (void **)&gop) || !gop)
        return 3;                               /* EFI_UNSUPPORTED */

    gop_info_t *info = gop->mode->info;
    u32 width = info->width, height = info->height, stride = info->stride;
    if (info->format > 2 || width < COLS * 8 || height < ROWS * 16)
        return 3;
    volatile u32 *fb = (volatile u32 *)gop->mode->fb_base;

    u64 t0 = rdtsc();
    bs->stall(100000);                          /* 100 ms */
    u64 ticks_per_frame = (rdtsc() - t0) / 3;   /* about 30 frames/s */

    int exited = 0;
    for (int attempt = 0; attempt < 8 && !exited; attempt++) {
        u64 size = sizeof memory_map, key = 0, desc_size = 0;
        u32 desc_version = 0;
        if (bs->get_memory_map(&size, memory_map, &key, &desc_size, &desc_version))
            break;
        exited = bs->exit_boot_services(image, key) == 0;
    }
    if (!exited)
        return 1;                               /* EFI_LOAD_ERROR */
    __asm__ volatile("cli");

    for (u32 y = 0; y < height; y++)
        for (u32 x = 0; x < width; x++)
            fb[(u64)y * stride + x] = 0;
    for (int i = 0; i < ROWS * COLS; i++)
        shown[i] = ' ';

    u32 sx = width / (COLS * 8), sy = height / (ROWS * 16);
    u32 scale = sx < sy ? sx : sy;
    u32 left = (width - COLS * 8 * scale) / 2;
    u32 top = (height - ROWS * 16 * scale) / 2;

    u64 start = rdtsc();
    u32 ticks = 1;
    for (;;) {
        donut_frame(frame, ticks);
        for (int i = 0; i < ROWS * COLS; i++) {
            if (frame[i] == shown[i])
                continue;                       /* redraw changes only */
            shown[i] = frame[i];
            draw_char(fb, stride, left + (i % COLS) * 8 * scale,
                      top + (i / COLS) * 16 * scale, scale, frame[i]);
        }

        u64 passed;
        while ((passed = rdtsc() - start) < ticks_per_frame)
            __asm__ volatile("pause");
        /* a slow machine skips ahead instead of spinning slower */
        u64 n = passed / ticks_per_frame;
        start += n * ticks_per_frame;
        ticks = n > 8 ? 8 : (u32)n;
    }
    halt();
}

/* the compiler may emit calls to this even in freestanding code */
void *memset(void *d, int c, u64 n)
{
    volatile unsigned char *p = d;
    while (n--)
        *p++ = (unsigned char)c;
    return d;
}
