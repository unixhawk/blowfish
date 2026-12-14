#ifndef BLOW_PORT_STDIO_H
#define BLOW_PORT_STDIO_H

#include <stdarg.h>
#include <stddef.h>

typedef struct _BlowFile FILE;

int snprintf(char *buf, size_t cap, const char *fmt, ...);
int vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap);

#endif
