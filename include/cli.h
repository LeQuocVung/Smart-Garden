#ifndef SMART_GARDEN_CLI_H
#define SMART_GARDEN_CLI_H

#include <stddef.h>

int cli_run(void);
/* 1 for a complete nonempty line, 0 for invalid input, -1 at EOF or on I/O error. */
int cli_read_line(const char *prompt, char *output, size_t capacity);
int cli_choose(const char *prompt, int maximum, int *choice);

#endif
