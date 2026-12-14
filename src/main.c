#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "cli.h"

#ifdef BLOW_PROFILE_RUNNER

static void usage(void) {
    fputs("usage: blow-runner run <file.neb>\n", stderr);
}

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "run") == 0) {
        return cli_run_neb(argv[2]);
    }
    usage();
    return 2;
}

#else

static void usage(void) {
    fputs("usage: blow lex|parse|check|run <file>\n"
          "       blow build [--link] <file.x> [file.neb]\n"
          "       blow aot <file.x> <out.c>\n",
          stderr);
}

int main(int argc, char **argv) {
    if (argc < 3) {
        usage();
        return 2;
    }
    if (strcmp(argv[1], "build") == 0) {
        int i = 2;
        bool link = false;
        if (i < argc && strcmp(argv[i], "--link") == 0) {
            link = true;
            i++;
        }
        if (i >= argc) {
            usage();
            return 2;
        }
        return cli_build(argv[i], i + 1 < argc ? argv[i + 1] : NULL, link);
    }
    if (strcmp(argv[1], "aot") == 0) {
        if (argc != 4) {
            usage();
            return 2;
        }
        return cli_aot(argv[2], argv[3]);
    }
    if (strcmp(argv[1], "lex") == 0) {
        return cli_lex(argv[2]);
    }
    if (strcmp(argv[1], "parse") == 0) {
        return cli_parse(argv[2]);
    }
    if (strcmp(argv[1], "check") == 0) {
        return cli_check(argv[2]);
    }
    if (strcmp(argv[1], "run") == 0) {
        return cli_run(argv[2]);
    }
    usage();
    return 2;
}

#endif /* BLOW_PROFILE_RUNNER */
