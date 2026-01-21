#ifndef FORK_H
#define FORK_H

#include "types.h"

int execTask(task *t);
void run_principal(const char *root_dir);

#endif