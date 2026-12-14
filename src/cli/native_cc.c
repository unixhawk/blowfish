#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "native_cc.h"

static char *read_all(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    size_t cap = 8192;
    size_t n = 0;
    char *buf = (char *)malloc(cap);
    while (buf) {
        if (n + 4096 + 1 > cap) {
            cap *= 2;
            char *p = (char *)realloc(buf, cap);
            if (!p) {
                free(buf);
                fclose(f);
                return NULL;
            }
            buf = p;
        }
        size_t r = fread(buf + n, 1, cap - n - 1, f);
        n += r;
        if (r == 0) {
            break;
        }
    }
    fclose(f);
    if (buf) {
        buf[n] = '\0';
    }
    return buf;
}

/* BLOW_CC must be a compiler executable path: it is exec'd directly with a
 * fixed argument vector, so it cannot carry flags, quoting or shell syntax. */
bool cli_native_link(const char *so_path, const char *bridge,
                     char **log_out) {
    *log_out = NULL;
    const char *cc = getenv("BLOW_CC");
    if (!cc || !*cc) {
        cc = "cc";
    }
    char tmp[] = "/tmp/blow-cc-XXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0) {
        fprintf(stderr, "blow: cannot create temporary file\n");
        return false;
    }
    char *argv[] = {(char *)cc,          "-shared", "-fPIC",
                    "-O2",               "-Wl,--no-undefined",
                    "-o",                (char *)so_path,
                    (char *)bridge,      "-lm",
                    NULL};
    pid_t pid = fork();
    if (pid < 0) {
        fprintf(stderr, "blow: cannot start compiler: %s\n", strerror(errno));
        close(fd);
        unlink(tmp);
        return false;
    }
    if (pid == 0) {
        if (dup2(fd, STDOUT_FILENO) < 0 || dup2(fd, STDERR_FILENO) < 0) {
            _exit(127);
        }
        if (fd != STDOUT_FILENO && fd != STDERR_FILENO) {
            close(fd);
        }
        execvp(cc, argv);
        {
            const char *msg = "blow: cannot execute compiler\n";
            ssize_t ignored = write(STDERR_FILENO, msg, strlen(msg));
            (void)ignored;
        }
        _exit(127);
    }
    close(fd);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            status = -1;
            break;
        }
    }
    *log_out = read_all(tmp);
    unlink(tmp);
    return status != -1 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

/* Compiles the generated AOT C file into a native executable. */
bool cli_native_exe(const char *c_path, const char *exe_path,
                    char **log_out) {
    *log_out = NULL;
    const char *cc = getenv("BLOW_CC");
    if (!cc || !*cc) cc = "cc";
    char tmp[] = "/tmp/blow-cc-XXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0) return false;
    char *argv[] = {(char *)cc, "-std=c11", "-O2", "-pthread", "-x", "c", "-o",
                    (char *)exe_path, (char *)c_path, "-lm", NULL};
    pid_t pid = fork();
    if (pid < 0) { close(fd); unlink(tmp); return false; }
    if (pid == 0) {
        if (dup2(fd, STDOUT_FILENO) < 0 || dup2(fd, STDERR_FILENO) < 0)
            _exit(127);
        if (fd != STDOUT_FILENO && fd != STDERR_FILENO) close(fd);
        execvp(cc, argv);
        _exit(127);
    }
    close(fd);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) { status = -1; break; }
    }
    *log_out = read_all(tmp);
    unlink(tmp);
    return status != -1 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}
