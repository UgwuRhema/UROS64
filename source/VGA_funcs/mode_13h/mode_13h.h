#ifndef MODE13H_H
#define MODE13H_H

#include <stdint.h>
#include <stddef.h>

/*8x16 fonts*/
#include "font5x8.h"

/*the VGA linear framebuffer for graphics
 * text was 0xb8000*/
#define LFB ((volatile uint8_t *)0xa0000)
#define ROWS 320
#define COLS 200

extern void _set_cursor(int, int);
extern void _put_pixel(int, int, unsigned char);
extern void _draw_char(int, int, char,
                       unsigned char,
                       unsigned char);
//extern void _draw_str(const char *);
extern void _put_char(char);
extern void _print(const char *);

#endif /*MODE13H_H*/
