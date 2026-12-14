#ifndef BLOW_CLI_H
#define BLOW_CLI_H

#include <stdbool.h>

int cli_lex(const char *path);
int cli_parse(const char *path);
int cli_check(const char *path);
int cli_run(const char *path);
int cli_run_neb(const char *path);
int cli_build(const char *in, const char *out, bool link);
int cli_aot(const char *in, const char *out, bool exe);

#endif /* BLOW_CLI_H */
