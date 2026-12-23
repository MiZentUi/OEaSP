#include <stdio.h>
#include <stdlib.h>

#include "app.h"
#include "cli.h"

int main(int argc, char **argv)
{
    app_options_t options;
    int result = cli_parse(argc, argv, &options);

    if (result == CLI_HELP) {
        fputs(cli_usage(), stdout);
        return EXIT_SUCCESS;
    }
    if (result != CLI_OK) {
        fputs(cli_usage(), stderr);
        return 2;
    }
    return app_execute(&options);
}
