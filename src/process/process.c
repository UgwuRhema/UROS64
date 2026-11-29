#include "process.h"

struct ptable
{
	/*number of processes*/
	struct process_control_block proct[PROCS];
};
