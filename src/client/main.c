#include "cli.h"
#include <signal.h>

int main(void)
{
#ifdef SIGPIPE
    /* Report a dropped connection to the caller of send_frame. */
    signal(SIGPIPE, SIG_IGN);
#endif
    return cli_run();
}
