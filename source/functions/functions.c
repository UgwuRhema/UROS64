#include "functions.h"
#include "../VGA_funcs/VGA.h"
#include <stddef.h>

//send commands to port...
void 
outb(u16 port, u8 val)
{
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

//reads from port
u8
inb(u16 port)
{
	u8 val;
	__asm__ volatile ("inb %1, %0" : "=a"(val) : "Nd"(port));
	return val;
}

void
outw(u16 port, u16 val)
{
	__asm__ volatile ("outw %0, %1" : : "a"(val), "Nd"(port));
}

u16
inw(u16 port)
{
	u16 val;
	__asm__ volatile("inw %1, %0" : "=a"(val) : "Nd"(port));
	return val;
}

/* your typical memset */
void
memset(void *dest, u8 val, u32 len)
{
	u8 *ptr = (u8 *)dest;
	while (len--)
	{
		*ptr++ = (u8)val;
	}
}

__attribute__((optimize("no-tree-loop-distribute-patterns")))
void *memcpy(void * restrict dest, const void * restrict src, size_t n)
{
    uint8_t       *d = (uint8_t *)dest;
    const uint8_t *s = (const uint8_t *)src;
    while (n--) *d++ = *s++;
    return dest;
}

/* write to a 64 bit Model Specific Register */
void
wrmsr(u32 msr, u64 val)
{
	u32 low = (u32)val;
	u32 high = (u32)(val >> 32);
	__asm__ volatile ("wrmsr" :: "a"(low), "d"(high), "c"(msr));
}

/* read from a Model Specific Register */
u64
rdmsr(u32 msr)
{
	u32 low, high;
	__asm__ volatile ("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
	return ((u64)high << 32) | low;
}

int
strcmp(const char *str1, const char *str2)
{
	while(*str1 && (*str1 == *str2))
	{
		str1++;
		str2++;
	}
	return *(const unsigned char *)str1 - *(const unsigned char *)str2;
}

char *
string_concatenate (char *dest, const char *src)
{
	char *p = dest;
	while (*p)
		p++;
	while ((*p++ = *src++) != '\0');
	return dest;	
}

int
string_compare_count(const char *s1, const char *s2, size_t n)
{
	while (n && *s1 && (*s1 == *s2))
	{
		s1++;
		s2++;
		n--;
	}
	if (n == 0)
		return 0;
	return *(const unsigned char *)s1 - *(const unsigned char *)s2;
}

size_t
strlen(const char *str)
{
	size_t count = 0;
	while (*str++)
	    count++;
	return count;
}

int
kernel_string_compare(char *x, char *y)
{
	while (*x && *y)
	{
		if (*x++ != *y++)/*no match*/
			return 0;
	}
	return (*y == '\0');
}

char *
kernel_string_substring(char * haystack, char * needle)
{
	while (*haystack)
	{
		if (*haystack == *needle && kernel_string_compare(haystack, needle))
		{
			return haystack;
		}
		haystack++;
	}
	return NULL;
}

char *
kernel_string_character(const char *str, int c)
{
    char ch = (char)c;
    for (;;)
    {
        if (*str == ch)
            return (char *)str;/*match->return*/
        if (*str == '\0')
            return NULL;
        str++;
    }
}

size_t
kernel_string_span(const char *s, const char *accept)
{
    size_t n = 0;
    while (s[n] && kernel_string_character(accept, s[n]))
        n++;
    return n;
}

size_t
k_strcspn(const char *s, const char *reject)
{
    size_t n = 0;
    while (s[n] && !kernel_string_character(reject, s[n]))
        n++;
    return n;
}

char *
k_strtok_r(char *string, const char *delimiter, char **saveptr)
{
    /*resume where we left off*/
    if (string == NULL)
        string = *saveptr;
    if (string == NULL)
        return NULL;
    /*skip leading delimiters*/
    string += kernel_string_span(string, delimiter);
    /*hit the end?*/
    if (*string == '\0')
    {
        *saveptr = string;
        return NULL;
    }
    /*find end of this token*/
    char *end = string + k_strcspn(string, delimiter);
    if (*end == '\0')
        /*last token, no trailing delimiter*/
        *saveptr = end;
    else {
        *end = '\0';
        *saveptr = end + 1;/*terminate token*/
    }
    return string;
}

char *
kernel_string_token(char *string, const char * delimiter)
{
    static char *saveptr;
    return k_strtok_r(string, delimiter, &saveptr);
}

/*returns the number of bytes copied*/
int
kernel_string_copy(char *dest, const char *src)
{
   if (!src || !dest) return 1;
	int i = 0;
	while (src[i])
	{
		dest[i] = src[i];
		i++;
	}
	dest[i] = '\0';
	return i;
}

/*normal strncpy*/
int
kernel_string_copy_count(char *dest, const char *src, int n)
{
	if (!dest || !src) return 1;
	if (n <= 0) return 1;      /*nothing we can do, and don't touch dest*/
	int i = 0;
	/*copy at most n-1 bytes, stop at end of src, leave room for '\0'*/
	while (i < n - 1 && src[i])
	{
		dest[i] = src[i];
		++i;
	}
	dest[i] = '\0';            /*always terminate; never writes dest[n]*/
    return 0;
}

void
shutdown(void)
{
	outw(0x604, 0x2000);
	outw(0xb004, 0x2000);
}

int64_t string_to_int(const char* str)
{
	 int64_t result = 0;
	 int64_t sign = 1; //numbers are positive by default
	//skip whitespace
	while (*str == ' ' || *str == '\t' || *str == '\n')
	{
		str++;
	}
	//handle sign
	if (*str == '-')
	{
		sign = -1;
		str++;
	} else if (*str == '+'){
		str++;
	}
	//main conversion
	while (*str >= '0' && *str <= '9')
	{
		result = result * 10 + (*str - '0');
		str++;
	}
	return result * sign;
}

void
get_cpu_vendor_name(char *vendor)
{
	u32 eax, ebx, ecx, edx; /* the 32bit registers */
	/* ebx, ecx and edx store the string, while eax call the function 0x0 */
	__asm__ volatile ("cpuid" : "=b"(ebx), "=d"(edx), "=c"(ecx), "=a"(eax) : "a"(0)); /* call CPUID with eax=0x0 */
	*((u32 *)&vendor[0]) = ebx;
	*((u32 *)&vendor[4]) = edx;
	*((u32 *)&vendor[8]) = ecx;
	vendor[12] = '\0'; /* null terminate the string...some of these strings might be more than 12 characters */
}

void
get_cpu_brand_string(char *brand)
{
	u32 eax, ebx, ecx, edx;
	/* first we have to check if extended CPUID is available/supported */
	eax = 0x80000000;
	__asm__ volatile ("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(eax));
	/* eax now holds the max extended leaf */
	if (eax < 0x80000004)
	{
		brand[0] = '\0'; /* not supported*/
		return;
	}
	/* three leaves, 16 bytes each = 48 bytes */
	for (u32 leaf = 0x80000002; leaf <= 0x80000004; ++leaf)
	{
		u32 a = leaf;
		__asm__ volatile ("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(a));
	        u32 offset = (leaf - 0x80000002) * 16;
        *((u32 *)&brand[offset +  0]) = eax;
        *((u32 *)&brand[offset +  4]) = ebx;
        *((u32 *)&brand[offset +  8]) = ecx;
        *((u32 *)&brand[offset + 12]) = edx;	
	}
	brand[48] = '\0';
}

int
get_cpu_cores()
{
	uint32_t eax, ebx, ecx, edx;/*useful registers*/
	eax = 0;
	__asm__ volatile ("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(eax));
	if (eax < 0x0b)/*if th CPU doesn't support leaf 0x0b, fallback to one core*/
		return 1;
	eax = 0x0b;
	ecx = 0x1;
	__asm__ volatile ("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(eax), "c"(ecx));
	uint32_t level_type = (ecx >> 8) & 0xff;/*verify that the returned level type is actually "Core"*/
	if(level_type != 2)
		return 1;
	return (int)ebx;
}

/* just a generic default panic trigger */
void
panic(void)
{
	clear_screen();
	kprint("The Kernel has gone into a Panic!\n", PURPLE);
	__asm__ volatile ("cli");
	while (1)
		__asm__ volatile ("hlt");
}

/*simple k_strrchr*/
char *
k_strrchr(const char *p, int ch)
{
	char *save = NULL;
	for (; *p; p++)/*advance p; stop at the NUL terminator*/
	{
		if (*p == (char)ch)
			save = (char *)p;
	}
	/*return if the character is the null terminator*/
	if ((char)ch == '\0')
		return (char *)p;
	return save;/*NULL if no match*/
}
