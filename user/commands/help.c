#include "command.h"

void command_help(const char *args) {
    (void)args;
    command_puts("help ls [-R] cd cat clear clean echo pwd ps\n");
}
