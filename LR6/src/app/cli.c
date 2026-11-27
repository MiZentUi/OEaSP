#include "cli.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *value_for(int argc, char **argv, int *index,
                             const char *argument, const char *name)
{
    size_t length = strlen(name);

    if (strcmp(argument, name) == 0) {
        if (*index + 1 >= argc) {
            return NULL;
        }
        (*index)++;
        return argv[*index];
    }
    if (strncmp(argument, name, length) == 0 && argument[length] == '=') {
        return argument + length + 1;
    }
    return NULL;
}

static int parse_u32(const char *text, uint32_t minimum, uint32_t maximum,
                     uint32_t *result)
{
    char *end = NULL;
    unsigned long value;

    if (text == NULL || text[0] == '\0') {
        return -1;
    }
    errno = 0;
    value = strtoul(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || value < minimum
        || value > maximum) {
        return -1;
    }
    *result = (uint32_t)value;
    return 0;
}

static int copy_path(char *target, const char *source)
{
    int length;

    if (source == NULL || source[0] == '\0') {
        return -1;
    }
    length = snprintf(target, PATH_MAX, "%s", source);
    return length > 0 && length < PATH_MAX ? 0 : -1;
}

static void derive_buckets_path(app_options_t *options)
{
    char *dot;
    size_t length;

    if (options->buckets_path[0] != '\0') {
        return;
    }
    dot = strrchr(options->json_path, '.');
    if (dot != NULL && strcmp(dot, ".json") == 0) {
        snprintf(options->buckets_path, PATH_MAX, "%.*s-buckets.csv",
                 (int)(dot - options->json_path), options->json_path);
        return;
    }
    length = strlen(options->json_path);
    if (length + 12 < PATH_MAX) {
        snprintf(options->buckets_path, PATH_MAX, "%s-buckets.csv",
                 options->json_path);
    }
}

void cli_defaults(app_options_t *options)
{
    memset(options, 0, sizeof(*options));
    options->rate_hz = 10;
    options->bucket_ms = 100;
    options->duration_ms = 5000;
    options->warmup_ms = 300;
    options->auto_mode = false;
    options->quiet = false;
    snprintf(options->json_path, sizeof(options->json_path), "lr6-result.json");
    snprintf(options->log_path, sizeof(options->log_path), "lr6-journal.log");
}

int cli_parse(int argc, char **argv, app_options_t *options)
{
    int index;

    cli_defaults(options);
    for (index = 1; index < argc; index++) {
        const char *argument = argv[index];
        const char *value;

        if (strcmp(argument, "--help") == 0 || strcmp(argument, "-h") == 0) {
            options->show_help = true;
            return CLI_HELP;
        }
        if (strcmp(argument, "--auto") == 0) {
            options->auto_mode = true;
            continue;
        }
        if (strcmp(argument, "--quiet") == 0) {
            options->quiet = true;
            continue;
        }
        value = value_for(argc, argv, &index, argument, "--rate");
        if (value != NULL) {
            if (parse_u32(value, 1, 1000, &options->rate_hz) != 0) {
                fprintf(stderr, "invalid --rate: %s\n", value);
                return CLI_ERROR;
            }
            continue;
        }
        value = value_for(argc, argv, &index, argument, "--bucket-ms");
        if (value != NULL) {
            if (parse_u32(value, 10, 60000, &options->bucket_ms) != 0) {
                fprintf(stderr, "invalid --bucket-ms: %s\n", value);
                return CLI_ERROR;
            }
            continue;
        }
        value = value_for(argc, argv, &index, argument, "--duration-ms");
        if (value != NULL) {
            if (parse_u32(value, 100, 3600000, &options->duration_ms) != 0) {
                fprintf(stderr, "invalid --duration-ms: %s\n", value);
                return CLI_ERROR;
            }
            continue;
        }
        value = value_for(argc, argv, &index, argument, "--warmup-ms");
        if (value != NULL) {
            if (parse_u32(value, 0, 60000, &options->warmup_ms) != 0) {
                fprintf(stderr, "invalid --warmup-ms: %s\n", value);
                return CLI_ERROR;
            }
            continue;
        }
        value = value_for(argc, argv, &index, argument, "--json");
        if (value != NULL) {
            if (copy_path(options->json_path, value) != 0) {
                fprintf(stderr, "invalid --json path\n");
                return CLI_ERROR;
            }
            continue;
        }
        value = value_for(argc, argv, &index, argument, "--buckets");
        if (value != NULL) {
            if (copy_path(options->buckets_path, value) != 0) {
                fprintf(stderr, "invalid --buckets path\n");
                return CLI_ERROR;
            }
            continue;
        }
        value = value_for(argc, argv, &index, argument, "--log");
        if (value != NULL) {
            if (copy_path(options->log_path, value) != 0) {
                fprintf(stderr, "invalid --log path\n");
                return CLI_ERROR;
            }
            continue;
        }
        fprintf(stderr, "unknown argument: %s\n", argument);
        return CLI_ERROR;
    }
    derive_buckets_path(options);
    if (options->auto_mode && options->bucket_ms > options->duration_ms) {
        fprintf(stderr, "bucket size exceeds experiment duration\n");
        return CLI_ERROR;
    }
    return CLI_OK;
}

const char *cli_usage(void)
{
    return
        "Usage: lr6 [options]\n"
        "  --rate HZ          timer frequency 1..1000 (default 10)\n"
        "  --bucket-ms MS     aggregation interval (default 100)\n"
        "  --duration-ms MS   monitored duration for --auto (default 5000)\n"
        "  --warmup-ms MS     uncounted warmup before --auto (default 300)\n"
        "  --auto             run one fixed-duration measurement and exit\n"
        "  --json PATH        aggregated result file (default lr6-result.json)\n"
        "  --buckets PATH     per-interval CSV (default derived from --json)\n"
        "  --log PATH         journal file (default lr6-journal.log)\n"
        "  --quiet            do not duplicate journal lines to stdout\n"
        "  --help             show this help\n";
}
