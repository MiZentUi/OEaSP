#ifndef LR6_STATS_H
#define LR6_STATS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "message.h"

typedef struct {
    bool active;
    uint32_t bucket_ms;
    size_t bucket_count;
    size_t max_buckets;
    uint64_t start_ns;
    uint64_t end_ns;
    uint64_t total;
    uint64_t timer_total;
    uint64_t x11_total;
    uint64_t bucket_overflow;
    uint64_t type_totals[MESSAGE_STATS_SLOTS];
    uint32_t *buckets;
    uint32_t *bucket_types;
    uint64_t dispatch_count;
    uint64_t dispatch_sum_ns;
    uint64_t dispatch_max_ns;
    uint64_t jitter_count;
    uint64_t jitter_sum_ns;
    uint64_t jitter_max_ns;
    uint64_t render_count;
    uint64_t render_sum_ns;
    uint64_t render_max_ns;
} stats_t;

typedef struct {
    int student_id;
    int seed;
    int variant;
    uint32_t rate_hz;
    uint64_t started_unix_ms;
    const char *window_title;
} stats_meta_t;

int stats_init(stats_t *stats, uint32_t bucket_ms, uint32_t max_duration_ms);
void stats_free(stats_t *stats);
void stats_clear(stats_t *stats);
void stats_start(stats_t *stats, uint64_t now_ns);
void stats_stop(stats_t *stats, uint64_t now_ns);
bool stats_active(const stats_t *stats);
void stats_record_message(stats_t *stats, const message_t *message);
void stats_record_dispatch(stats_t *stats, uint64_t duration_ns);
void stats_record_timer_jitter(stats_t *stats, uint64_t delta_ns,
                               uint64_t interval_ns);
void stats_record_render(stats_t *stats, uint64_t duration_ns);
double stats_elapsed_ms(const stats_t *stats);
size_t stats_peak_bucket(const stats_t *stats, size_t *index);
bool stats_check(const stats_t *stats, char *buffer, size_t size);
int stats_write_json(const stats_t *stats, const stats_meta_t *meta,
                     const char *path);
int stats_write_buckets_csv(const stats_t *stats, const char *path);

#endif
