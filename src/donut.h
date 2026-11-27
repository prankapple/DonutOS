/* The donut: a torus rendered to 80x25 ASCII using integer maths only. */
#ifndef DONUT_H
#define DONUT_H
#define COLS 80
#define ROWS 25
void donut_frame(char out[ROWS * COLS]);   /* draw one frame and rotate */
#endif
