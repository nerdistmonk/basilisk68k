#include <stdlib.h>
#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif
#include <signal.h>

static int handled_signal = 0;

void sigusr1_handler(int)
{
	handled_signal++;
}

#ifdef BII_USE_SIGACTION
typedef void (*signal_handler)(int);

static signal_handler mysignal(int sig, signal_handler handler)
{
	struct sigaction old_sa;
	struct sigaction new_sa;
	new_sa.sa_handler = handler;
	return ((sigaction(sig, &new_sa, &old_sa) < 0) ? SIG_IGN : old_sa.sa_handler);
}
#else
#define mysignal signal
#endif

/* Exit 0 when the handler ran only once, which means it must be reinstalled. */
int main(void)
{
	mysignal(SIGUSR1, sigusr1_handler);
	raise(SIGUSR1);
	raise(SIGUSR1);
	exit(handled_signal == 2);
}
