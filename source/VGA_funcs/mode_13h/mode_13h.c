#include "mode_13h.h"

void
_put_pixel(int x, int y,
          unsigned char colr)
{
    if ((unsigned)x < ROWS && (unsigned)y < COLS)
        LFB[y * ROWS + x] = colr; /*from what i learnt
        the byte itself is the palette index*/
}

void
_draw_char(int x, int y, char ch,
           unsigned char fg,
           unsigned char bg)
{
    const unsigned char *glyph = font8x16[(unsigned char)ch];
    for (int row = 0; row < 16; ++row) {
        unsigned char bits = glyph[row];
        for (int col = 0; col < 8; col++) {
            _put_pixel(x + col, y + row, (bits & 0x80) ? fg : bg);
            bits = bits << 1;
        }
    }
}

void
_draw_str(int x, int y, const char *s,
          unsigned char fg,
          unsigned char bg)
{
    int start_x = x;
    for (; *s; s++)
    {
        if (*s == '\n') { x = start_x; y += 16; }
        else { _draw_char(x, y, *s, fg, bg); x += 8; }
    }
}
