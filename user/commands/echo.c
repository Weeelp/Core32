#include "command.h"

void command_echo(const char *args) {
    command_puts(command_skip_spaces(args));
    command_puts("\n");
}
