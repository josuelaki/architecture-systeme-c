#ifndef TASKS_H
#define TASKS_H

#include "types.h"

void freeTask(task *t);
task *opentask(char *dirname, const char *id);
int checktime(task *t);
int count_tasks(const char *tasks_dir);

#endif