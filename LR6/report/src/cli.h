#ifndef LR6_CLI_H
#define LR6_CLI_H

#include <stdbool.h>
#include <stdint.h>

#include <limits.h>

typedef struct {
    uint32_t rate_hz;
    uint32_t bucket_ms;
    uint32_t duration_ms;
    uint32_t warmup_ms;
    bool auto_mode;
    bool quiet;
    bool show_help;
    char json_path[PATH_MAX];
    char buckets_path[PATH_MAX];
    char log_path[PATH_MAX];
} app_options_t;

enum {
    CLI_OK = 0,
    CLI_HELP = 1,
    CLI_ERROR = -1
};

void cli_defaults(app_options_t *options);
int cli_parse(int argc, char **argv, app_options_t *options);
const char *cli_usage(void);

#endif
