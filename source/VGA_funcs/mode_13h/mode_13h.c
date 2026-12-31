#include "mode_13h.h"

#define FONT_W 5
#define FONT_H 8

static int cur_x = 0, cur_y = 0;
static unsigned char cur_fg = 15, cur_bg = 0;

/*just change the cursor*/
static void 
_set_cursor(int x, int y)
{
    cur_x = x;
    cur_y = y;
}

void
_put_pixel(int x, int y,
          unsigned char colr)
{
    if ((unsigned)x < ROWS && (unsigned)y < COLS)
        LFB[y * ROWS + x] = colr; /*from what i learnt
        the byte itself is the palette index*/
}

void
_put_char(char c)
{
    if (c == '\n') { cur_x = 0; cur_y += FONT_H; }
    else if (c == '\r') {cur_x = 0;}
    else if (c == '\b') { if (cur_x >= FONT_W) cur_x -= FONT_W; }
    else  {
        if (cur_x + FONT_W > ROWS) { cur_x = 0; cur_y += FONT_H; } /*wrap*/
        _draw_char(cur_x, cur_y, c, cur_fg, cur_bg);
        cur_x += FONT_W;
    }
    if (cur_y + FONT_H > 200) { /*scroll up FONT_H lines*/ }
}

void
_draw_str(const char *s)
{
    int start_x = x;
    for (; *s; s++)
    {
        if (*s == '\n') { x = start_x; y += FONT_H; }
        else { _draw_char(x, y, *s, fg, bg); x += FONT_W; }
    }
}
