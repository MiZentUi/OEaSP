#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cli.h"

static int failures;

static void expect(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        failures++;
    }
}

static int parse(char *line, app_options_t *options)
{
    char *arguments[16];
    char buffer[256];
    int count = 0;
    char *token;
    char *save = NULL;

    snprintf(buffer, sizeof(buffer), "%s", line);
    token = strtok_r(buffer, " ", &save);
    arguments[count++] = "lr6";
    while (token != NULL && count < 16) {
        arguments[count++] = token;
        token = strtok_r(NULL, " ", &save);
    }
    return cli_parse(count, arguments, options);
}

int main(void)
{
    app_options_t options;
    char line[256];

    expect(parse("", &options) == CLI_OK, "defaults");
    expect(options.rate_hz == 10, "default rate");
    expect(options.bucket_ms == 100, "default bucket");
    expect(strcmp(options.buckets_path, "lr6-result-buckets.csv") == 0,
           "derived buckets");

    snprintf(line, sizeof(line), "--rate 50 --duration-ms 7000 --auto");
    expect(parse(line, &options) == CLI_OK, "valid options");
    expect(options.rate_hz == 50, "rate");
    expect(options.duration_ms == 7000, "duration");
    expect(options.auto_mode, "auto");

    expect(parse("--rate 0", &options) == CLI_ERROR, "rate lower bound");
    expect(parse("--rate 1001", &options) == CLI_ERROR, "rate upper bound");
    expect(parse("--bucket-ms 5", &options) == CLI_ERROR, "bucket lower");
    expect(parse("--duration-ms 10", &options) == CLI_ERROR, "duration lower");
    expect(parse("--unknown", &options) == CLI_ERROR, "unknown option");
    expect(parse("--json", &options) == CLI_ERROR, "missing value");
    expect(parse("--help", &options) == CLI_HELP, "help");

    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
