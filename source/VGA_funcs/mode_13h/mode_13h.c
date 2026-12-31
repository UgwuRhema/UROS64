#include "mode_13h.h"
#include "font5x8.h"

#define FONT_W 5
#define FONT_H 8

static int cur_x = 0, cur_y = 0;
static unsigned char cur_fg = 15, cur_bg = 0;

/*legacy VGA text attrs (WHITE=0x07 etc.) -> mode13 palette indices*/
static unsigned char
_map_attr(unsigned char attr)
{
    return attr == 0x07 ? 15 : (unsigned char)(attr & 0x0F);
}

void
_set_color(unsigned char fg, unsigned char bg)
{
    cur_fg = _map_attr(fg);
    cur_bg = (unsigned char)(bg & 0x0F);
}

void
_clear_screen(void)
{
    cur_bg = 0;
    for (int i = 0; i < ROWS * COLS; ++i)
        LFB[i] = 0;
    cur_x = 0;
    cur_y = 0;
}

/*just change the cursor*/
void 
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
_draw_char(int x, int y, char c,
           unsigned char fg,
           unsigned char bg)
{
    /*get the current char's glyph*/
    const unsigned char *glyph = font5x8[(unsigned char)c];
    for (int row = 0; row < FONT_H; ++row) {
        unsigned char bits = glyph[row];
        for (int col = 0; col < FONT_W; ++col) {
            _put_pixel(x + col, y + row, (bits & 0x80) ? fg : bg);
            bits = bits << 1;
        }
    }
}

/*shift whole framebuffer up FONT_H pixel rows, clear bottom band.*/
static void
_scroll_up(void)
{
    /*forward copy is overlap-safe, dest trails src by FONT_H*ROWS*/
    for (int i = 0; i < (COLS - FONT_H) * ROWS; ++i)
        LFB[i] = LFB[i + FONT_H * ROWS];
    for (int i = (COLS - FONT_H) * ROWS; i < COLS * ROWS; ++i)
        LFB[i] = cur_bg;
    cur_y -= FONT_H;
}

void
_put_char(char c, unsigned char fg)
{
    cur_fg = _map_attr(fg);
    if (c == '\n') { cur_x = 0; cur_y += FONT_H; }
    else if (c == '\r') {cur_x = 0;}
    else if (c == '\b') { if (cur_x >= FONT_W) cur_x -= FONT_W; }
    else  {
        if (cur_x + FONT_W > ROWS) { cur_x = 0; cur_y += FONT_H; } /*wrap*/
        if (cur_y + FONT_H > COLS) _scroll_up(); /*before drawing, or char clips*/
        _draw_char(cur_x, cur_y, c, cur_fg, cur_bg);
        cur_x += FONT_W;
    }
    if (cur_y + FONT_H > COLS) _scroll_up(); /*newline past last row*/
}

/*prints to screen*/
void
_print(const char *s, unsigned char fg)
{
    _set_color(fg, 0);
    while (*s)
        _put_char(*s++, fg);
}

void
_print_number(uint64_t num, unsigned char fg)
{
    if (num == 0)
    {
        _put_char('0', fg);
        return;
    }
    char buf[21];
    int i = 20;
    buf[i] = '\0';
    while (num > 0 && i > 0)
    {
        buf[--i] = (char)((num % 10) + '0');
        num /= 10;
    }
    _print(&buf[i], fg);
}

void
_print_hexadecimal(uint64_t num, unsigned char fg)
{
    const char *hex = "0123456789ABCDEF";
    _print("0x", fg);
    for (int i = 15; i >= 0; i--)
    {
        unsigned char digit = (unsigned char)((num >> (i * 4)) & 0xf);
        _put_char(hex[digit], fg);
    }
}

static void
_print_integer(int64_t num, unsigned char fg)
{
    if (num < 0)
    {
        _put_char('-', fg);
        /* -(INT64_MIN) overflows, so negate after adding one */
        _print_number((uint64_t)(-(num + 1)) + 1, fg);
    }
    else
    {
        _print_number((uint64_t)num, fg);
    }
}

static void
_print_hex_raw(uint64_t num, unsigned char fg, int uppercase)
{
    const char *digits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
    char buf[16];
    int i = 0;

    if (num == 0)
    {
        _put_char('0', fg);
        return;
    }
    while (num > 0)
    {
        buf[i++] = digits[num & 0xf];
        num >>= 4;
    }
    while (i > 0)
        _put_char(buf[--i], fg);
}

/*print fmt with basic printf-style specifiers (ported from VGA.c)*/
static void
_variable_print(const char *fmt, va_list args, unsigned char fg)
{
    for (const char *p = fmt; *p; ++p)
    {
        if (*p != '%')
        {
            _put_char(*p, fg);
            continue;
        }
        ++p;
        if (*p == '\0')
        {
            _put_char('%', fg);
            break;
        }
        int is_64 = 0;
        while (*p == 'l') /*%l and %ll both mean 64-bit here*/
        {
            is_64 = 1;
            ++p;
        }
        if (*p == '\0')
        {
            _put_char('%', fg);
            break;
        }
        switch (*p)
        {
            case 'd':
            case 'i':
                if (is_64)
                    _print_integer(va_arg(args, int64_t), fg);
                else
                    _print_integer(va_arg(args, int), fg);
                break;
            case 'u':
                if (is_64)
                    _print_number(va_arg(args, uint64_t), fg);
                else
                    _print_number(va_arg(args, unsigned int), fg);
                break;
            case 'x':
            case 'X':
                if (is_64)
                    _print_hex_raw(va_arg(args, uint64_t), fg, *p == 'X');
                else
                    _print_hex_raw(va_arg(args, unsigned int), fg, *p == 'X');
                break;
            case 'p':
                _print_hexadecimal((uint64_t)(uintptr_t)va_arg(args, void *), fg);
                break;
            case 's':
            {
                char *str = va_arg(args, char *);
                _print(str ? str : "(null)", fg);
                break;
            }
            case 'c':
                _put_char((char)va_arg(args, int), fg);
                break;
            case '%':
                _put_char('%', fg);
                break;
            default:
                _put_char('%', fg);
                _put_char(*p, fg);
                break;
        }
    }
}

/*status uses enum status values from VGA.h: DONE=0, NOT_DONE=1, ONLINE=2*/
void
_print_log_variable(const char *fmt, int s, ...)
{
    va_list args;
    va_start(args, s);
    _print(" ", 0x07);
    _variable_print(fmt, args, 0x07);
    va_end(args);
    _print(" [", 0x07);
    if (s == 0)
        _print("good", 0x0A);
    else if (s == 1)
        _print("fail", 0x05);
    else
        _print("active", 0x0A);
    _print("] \n", 0x07);
}
