/* The donut: a torus rendered to 80x25 ASCII using integer maths only. */
#ifndef DONUT_H
#define DONUT_H
#define COLS 80
#define ROWS 25
/* Rotate by `ticks` thirtieths of a second, then draw one frame. */
void donut_frame(char out[ROWS * COLS], unsigned ticks);
void timer_poll(void);          /* provided by the platform, called often */
#endif
