#include "donut.h"
#include "sintab.h"         /* generated: 1024-step sine table, Q14 */

#define ONE     (1 << 14)
#define MUL(a, b) (((a) * (b)) >> 14)
#define SIN(i)  ((int)sintab[(i) & 1023])
#define COS(i)  SIN((i) + 256)

static unsigned short zbuf[ROWS * COLS];
static unsigned angle_a, angle_b;

void donut_frame(char out[ROWS * COLS], unsigned ticks)
{
    angle_a = (angle_a + 10 * ticks) & 1023;
    angle_b = (angle_b + 5 * ticks) & 1023;

    int sa = SIN(angle_a), ca = COS(angle_a);
    int sb = SIN(angle_b), cb = COS(angle_b);

    for (int i = 0; i < ROWS * COLS; i++) {
        out[i] = ' ';
        zbuf[i] = 0;
    }

    for (int theta = 0; theta < 1024; theta += 12) {        /* around tube  */
        int st = SIN(theta), ct = COS(theta);
        int cx = 2 * ONE + ct, cy = st;     /* R2 = 2, R1 = 1 */
        timer_poll();

        for (int phi = 0; phi < 1024; phi += 5) {           /* around ring  */
            int sp = SIN(phi), cp = COS(phi);

            int x = MUL(cx, MUL(cb, cp) + MUL(MUL(sa, sb), sp))
                  - MUL(cy, MUL(ca, sb));
            int y = MUL(cx, MUL(sb, cp) - MUL(MUL(sa, cb), sp))
                  + MUL(cy, MUL(ca, cb));
            int z = 5 * ONE + MUL(ca, MUL(cx, sp)) + MUL(cy, sa);
            int ooz = (1 << 28) / z;        /* 1/z: bigger is closer */

            int col = COLS / 2 + ((30 * MUL(x, ooz)) >> 14);
            int row = ROWS / 2 - ((14 * MUL(y, ooz)) >> 14);
            if (col < 0 || col >= COLS || row < 0 || row >= ROWS)
                continue;

            int pos = row * COLS + col;
            if (ooz <= zbuf[pos])
                continue;
            zbuf[pos] = (unsigned short)ooz;

            /* surface normal . light direction, range about -1.41..1.41 */
            int lum = MUL(MUL(cp, ct), sb)
                    - MUL(MUL(ca, ct), sp)
                    - MUL(sa, st)
                    + MUL(cb, MUL(ca, st) - MUL(MUL(ct, sa), sp));
            int shade = lum > 0 ? (lum * 8) >> 14 : 0;
            if (shade > 11)
                shade = 11;
            out[pos] = ".,-~:;=!*#$@"[shade];
        }
    }
}
