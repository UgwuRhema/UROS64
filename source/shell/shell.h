#ifndef SHELL_H
#define SHELL_H

#include "../interrupts/handlers.h"
#include "../functions/functions.h"

#define CMD_MAX_LEN 256

extern char cmd_buf[CMD_MAX_LEN]; /* command buffer */
extern size_t cmd_idx;

extern void execute_command(int, char **);
extern void shell_init(void);
extern void shell_update(void);

#endif
