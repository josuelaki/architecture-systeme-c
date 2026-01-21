#include "signals.h"

#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <errno.h>

volatile sig_atomic_t stop   = 0;
volatile sig_atomic_t reload = 0;

static void handle_stop(int sig)
{
    (void)sig;
    stop = 1;
}

static void handle_reload(int sig)
{
    (void)sig;
    reload = 1;
}

static void handle_sigchld(int sig)
{
    (void)sig;
    int saved_errno = errno;
    while (waitpid(-1, NULL, WNOHANG) > 0);
    errno = saved_errno;
}

void init_signals(void)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sigemptyset(&sa.sa_mask);

    sa.sa_handler = handle_stop;
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    sa.sa_handler = handle_reload;
    sigaction(SIGHUP, &sa, NULL);

    sa.sa_handler = handle_sigchld;
    sa.sa_flags   = SA_RESTART;
    sigaction(SIGCHLD, &sa, NULL);
}

void reset_child_signals(void)
{
    signal(SIGINT,  SIG_DFL);
    signal(SIGTERM, SIG_DFL);
    signal(SIGHUP,  SIG_DFL);
    signal(SIGCHLD, SIG_DFL);
}
