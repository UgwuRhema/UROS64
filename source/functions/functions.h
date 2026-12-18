#ifndef FUNCTIONS_H
#define FUNCTIONS_H

#include <stdint.h>
#include <stddef.h>

/* protos... */
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

/* writes and reads data from hardware ports respectively */
extern void outb(u16, u8);

extern u8 inb(u16);

extern void outw(u16, u16);
extern u16 inw(u16);
/*clear memory region with n number of bytes*/

extern void memset(void *, u8, u32);
/*copy data from one memory region to another*/

extern void *memcpy(void * restrict, const void * restrict, size_t);
extern void wrmsr(u32, u64);


extern u64 rdmsr(u32);
/*string functions*/
extern int strcmp(const char *, const char *);

extern char *string_concatenate(char *, const char *);

/*get string length*/
extern size_t strlen(const char *);

/*QEMU shutdown*/
extern void shutdown(void);
extern int64_t string_to_int(const char *);
extern int string_compare_count(const char *, const char *, size_t);

extern int kernel_string_compare(char *, char *);
extern char * kernel_string_character(const char *, int);
extern char *kernel_string_substring(char *, char *);

/*complex string functions*/
extern size_t kernel_string_span(const char *, const char *);
extern size_t k_strcspn(const char *, const char *);

extern char * k_strtok_r(char *, const char *, char **);
extern char *kernel_string_token(char *, const char *);
/*CPU functions*/
extern void get_cpu_vendor_name(char *);


extern void get_cpu_brand_string(char *);

extern int get_cpu_cores();
/*another string function*/

extern int kernel_string_copy(char *, const char *);

extern int kernel_string_copy_count(char *, const char *, int);

extern void panic(void);


extern char *k_strrchr(const char *, int);

#endif
