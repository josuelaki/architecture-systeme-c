#ifndef SIGNALS_H
#define SIGNALS_H

#include <signal.h>
#include <errno.h>

extern volatile sig_atomic_t stop;
extern volatile sig_atomic_t reload;

void init_signals(void);

void reset_child_signals(void);

#endif