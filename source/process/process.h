#ifndef PROCESS_H
#define PROCESS_H

#include "../filesystem/virtual_fs.h"

#define PROCS 64 /*maximum number of processes*/

typedef int PID;
/*context struct, used during software
 * context swicthing*/
struct context
{
	uint32_t edi;
	uint32_t esi;
	uint32_t ebx;
	uint32_t ebp;
	uint32_t eip;
};

enum process_state
{
	UNUSED, EMBRYO, SLEEPING,
	RUNNABLE, RUNNING, ZOMBIE
};

typedef uint64_t pde_t;

#define FILES_PER_PROC 16 /*16 open files per process*/

struct process_control_block 
{
	uint64_t mem_size; /*size of memory*/
	pde_t page_table;
	enum process_state proc_state;
	char *kernel_stack; /*bottom of kernel stack*/
	PID process_id;
	struct process_control_block *parent;
	uint8_t name[16]; /*debugging purposes*/
	struct context *context; /*registers values*/
	int killed;
	struct vfs_file_t *open_files[FILES_PER_PROC];
	struct vfs_node_t *cwd; /*current working directory*/
};

#endif
