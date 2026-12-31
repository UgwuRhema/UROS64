#ifndef MODE13H_H
#define MODE13H_H

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

/*8x16 fonts*/
#include "font5x8.h"

/*the VGA linear framebuffer for graphics
 * text was 0xb8000*/
#define LFB ((volatile uint8_t *)0xa0000)
#define ROWS 320
#define COLS 200

extern void _set_cursor(int, int);
extern void _set_color(unsigned char, unsigned char); /*fg,bg palette indices (legacy WHITE=7 maps to 15)*/
extern void _clear_screen(void);
extern void _put_pixel(int, int, unsigned char);
extern void _draw_char(int, int, char,
                       unsigned char,
                       unsigned char);
extern void _put_char(char, unsigned char);
extern void _print(const char *, unsigned char);
/*formatted/log variants: status is enum status from VGA.h (DONE=0,NOT_DONE=1,ONLINE=2)*/
extern void _print_log_variable(const char *, int, ...);
extern void _print_hexadecimal(uint64_t, unsigned char);
extern void _print_number(uint64_t, unsigned char);

#endif /*MODE13H_H*/
