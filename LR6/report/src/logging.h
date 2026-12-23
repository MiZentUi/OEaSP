#ifndef LR6_LOGGING_H
#define LR6_LOGGING_H

#include <stdbool.h>

int logging_init(const char *path, bool quiet);
void logging_close(void);
void log_event(const char *type, const char *format, ...)
    __attribute__((format(printf, 2, 3)));
void log_error(const char *type, const char *format, ...)
    __attribute__((format(printf, 2, 3)));

#endif
