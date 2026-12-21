#include "process.h"

struct ptable
{
	struct process_control_block proct[PROCS];
};
