#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "stats.h"

static int failures;

static void expect(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        failures++;
    }
}

int main(void)
{
    stats_t stats;
    message_t message;
    char check[256];
    const char *path = "/tmp/lr6_test_stats.json";
    FILE *stream;
    char content[8192];
    size_t length;

    memset(&stats, 0, sizeof(stats));
    memset(&message, 0, sizeof(message));
    expect(stats_init(&stats, 100, 1000) == 0, "init");
    expect(stats.bucket_count == 11, "bucket count");
    stats_start(&stats, 1000000000ULL);

    message.timer = true;
    message.received_ns = 1000000000ULL;
    stats_record_message(&stats, &message);
    message.received_ns = 1050000000ULL;
    stats_record_message(&stats, &message);
    message.received_ns = 1150000000ULL;
    stats_record_message(&stats, &message);

    message.timer = false;
    message.event.type = Expose;
    message.received_ns = 2000000000ULL;
    stats_record_message(&stats, &message);
    stats_record_dispatch(&stats, 2000000ULL);
    stats_record_dispatch(&stats, 4000000ULL);
    stats_record_timer_jitter(&stats, 50000000ULL, 100000000ULL);
    stats_record_timer_jitter(&stats, 150000000ULL, 100000000ULL);
    stats_record_render(&stats, 300000ULL);
    stats_record_render(&stats, 500000ULL);
    expect(stats.render_count == 2, "render count");
    expect(stats.render_max_ns == 500000ULL, "render max");

    expect(stats.total == 4, "total");
    expect(stats.timer_total == 3, "timer total");
    expect(stats.x11_total == 1, "x11 total");
    expect(stats.type_totals[0] == 3, "timer type");
    expect(stats.type_totals[Expose + 1] == 1, "expose type");
    expect(stats.buckets[0] == 2, "bucket 0");
    expect(stats.buckets[1] == 1, "bucket 1");
    expect(stats.buckets[10] == 1, "bucket 10");
    expect(stats_check(&stats, check, sizeof(check)), "check");
    expect(stats_peak_bucket(&stats, NULL) == 2, "peak");

    message.received_ns = 5000000000ULL;
    stats_record_message(&stats, &message);
    expect(stats.bucket_overflow == 1, "overflow");
    expect(stats_check(&stats, check, sizeof(check)), "check with overflow");

    stats_stop(&stats, 6000000000ULL);
    expect(stats_elapsed_ms(&stats) == 5000.0, "elapsed");
    {
        stats_meta_t meta = {103, 10991, 26, 10, 123, "test"};
        expect(stats_write_json(&stats, &meta, path) == 0, "write json");
        expect(stats_write_buckets_csv(&stats, "/tmp/lr6_test_buckets.csv")
               == 0, "write csv");
    }
    stream = fopen(path, "r");
    expect(stream != NULL, "read json");
    if (stream != NULL) {
        length = fread(content, 1, sizeof(content) - 1, stream);
        content[length] = '\0';
        fclose(stream);
        expect(strstr(content, "\"total_messages\": 5") != NULL,
               "json total");
        expect(strstr(content, "\"aggregation_check\": \"OK\"") != NULL,
               "json check");
        expect(strstr(content, "\"Timer\": 3") != NULL, "json timer");
    }
    unlink(path);
    unlink("/tmp/lr6_test_buckets.csv");
    stats_free(&stats);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
