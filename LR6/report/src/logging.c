#include "logging.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "timing.h"

static FILE *g_file;
static bool g_quiet;

int logging_init(const char *path, bool quiet)
{
    g_quiet = quiet;
    if (path == NULL || path[0] == '\0') {
        g_file = NULL;
        return 0;
    }
    g_file = fopen(path, "a");
    if (g_file == NULL) {
        fprintf(stderr, "LOG_OPEN failed path=%s\n", path);
        return -1;
    }
    setvbuf(g_file, NULL, _IOLBF, 0);
    return 0;
}

void logging_close(void)
{
    if (g_file != NULL) {
        fclose(g_file);
        g_file = NULL;
    }
}

static void write_stream(FILE *stream, const char *type, const char *format,
                         va_list args)
{
    char timestamp[32];
    char message[1024];

    timing_format_now(timestamp, sizeof(timestamp));
    vsnprintf(message, sizeof(message), format, args);
    fprintf(stream, "[%s] %s %s\n", timestamp, type, message);
    fflush(stream);
}

void log_event(const char *type, const char *format, ...)
{
    va_list args;

    if (g_file != NULL) {
        va_start(args, format);
        write_stream(g_file, type, format, args);
        va_end(args);
    }
    if (!g_quiet) {
        va_start(args, format);
        write_stream(stdout, type, format, args);
        va_end(args);
    }
}

void log_error(const char *type, const char *format, ...)
{
    va_list args;

    if (g_file != NULL) {
        va_start(args, format);
        write_stream(g_file, type, format, args);
        va_end(args);
    }
    va_start(args, format);
    write_stream(stderr, type, format, args);
    va_end(args);
}
