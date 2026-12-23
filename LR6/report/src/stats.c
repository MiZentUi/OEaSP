#include "stats.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "timing.h"

#define STATS_MAX_BUCKETS 200000U

int stats_init(stats_t *stats, uint32_t bucket_ms, uint32_t max_duration_ms)
{
    size_t buckets;
    size_t cells;

    if (stats == NULL || bucket_ms == 0 || max_duration_ms == 0) {
        return -1;
    }
    memset(stats, 0, sizeof(*stats));
    buckets = (size_t)(max_duration_ms + bucket_ms - 1U) / bucket_ms + 1U;
    if (buckets > STATS_MAX_BUCKETS) {
        buckets = STATS_MAX_BUCKETS;
    }
    cells = buckets * MESSAGE_STATS_SLOTS;
    stats->buckets = calloc(buckets, sizeof(*stats->buckets));
    stats->bucket_types = calloc(cells, sizeof(*stats->bucket_types));
    if (stats->buckets == NULL || stats->bucket_types == NULL) {
        free(stats->buckets);
        free(stats->bucket_types);
        stats->buckets = NULL;
        stats->bucket_types = NULL;
        return -1;
    }
    stats->bucket_ms = bucket_ms;
    stats->bucket_count = buckets;
    stats->max_buckets = buckets;
    stats->active = false;
    return 0;
}

void stats_free(stats_t *stats)
{
    if (stats == NULL) {
        return;
    }
    free(stats->buckets);
    free(stats->bucket_types);
    stats->buckets = NULL;
    stats->bucket_types = NULL;
    stats->bucket_count = 0;
}

void stats_clear(stats_t *stats)
{
    size_t cells;

    if (stats == NULL || stats->buckets == NULL) {
        return;
    }
    memset(stats->type_totals, 0, sizeof(stats->type_totals));
    cells = stats->bucket_count * MESSAGE_STATS_SLOTS;
    memset(stats->buckets, 0, stats->bucket_count * sizeof(*stats->buckets));
    memset(stats->bucket_types, 0, cells * sizeof(*stats->bucket_types));
    stats->active = false;
    stats->start_ns = 0;
    stats->end_ns = 0;
    stats->total = 0;
    stats->timer_total = 0;
    stats->x11_total = 0;
    stats->bucket_overflow = 0;
    stats->dispatch_count = 0;
    stats->dispatch_sum_ns = 0;
    stats->dispatch_max_ns = 0;
    stats->jitter_count = 0;
    stats->jitter_sum_ns = 0;
    stats->jitter_max_ns = 0;
    stats->render_count = 0;
    stats->render_sum_ns = 0;
    stats->render_max_ns = 0;
}

void stats_start(stats_t *stats, uint64_t now_ns)
{
    stats_clear(stats);
    stats->active = true;
    stats->start_ns = now_ns;
}

void stats_stop(stats_t *stats, uint64_t now_ns)
{
    if (stats == NULL) {
        return;
    }
    stats->active = false;
    stats->end_ns = now_ns;
}

bool stats_active(const stats_t *stats)
{
    return stats != NULL && stats->active;
}

void stats_record_message(stats_t *stats, const message_t *message)
{
    uint64_t elapsed_ns;
    size_t index;
    int slot;

    if (stats == NULL || message == NULL || !stats->active) {
        return;
    }
    slot = message_stats_slot(message);
    stats->type_totals[slot]++;
    stats->total++;
    if (message->timer) {
        stats->timer_total++;
    } else {
        stats->x11_total++;
    }
    if (message->received_ns < stats->start_ns) {
        stats->bucket_overflow++;
        return;
    }
    elapsed_ns = message->received_ns - stats->start_ns;
    index = (size_t)(elapsed_ns / 1000000ULL) / stats->bucket_ms;
    if (index >= stats->bucket_count) {
        stats->bucket_overflow++;
        return;
    }
    stats->buckets[index]++;
    stats->bucket_types[(size_t)slot * stats->bucket_count + index]++;
}

void stats_record_dispatch(stats_t *stats, uint64_t duration_ns)
{
    if (stats == NULL || !stats->active) {
        return;
    }
    stats->dispatch_count++;
    stats->dispatch_sum_ns += duration_ns;
    if (duration_ns > stats->dispatch_max_ns) {
        stats->dispatch_max_ns = duration_ns;
    }
}

void stats_record_timer_jitter(stats_t *stats, uint64_t delta_ns,
                               uint64_t interval_ns)
{
    uint64_t deviation;

    if (stats == NULL || !stats->active || interval_ns == 0) {
        return;
    }
    deviation = delta_ns > interval_ns ? delta_ns - interval_ns
                                       : interval_ns - delta_ns;
    stats->jitter_count++;
    stats->jitter_sum_ns += deviation;
    if (deviation > stats->jitter_max_ns) {
        stats->jitter_max_ns = deviation;
    }
}

void stats_record_render(stats_t *stats, uint64_t duration_ns)
{
    if (stats == NULL || !stats->active) {
        return;
    }
    stats->render_count++;
    stats->render_sum_ns += duration_ns;
    if (duration_ns > stats->render_max_ns) {
        stats->render_max_ns = duration_ns;
    }
}

double stats_elapsed_ms(const stats_t *stats)
{
    uint64_t end_ns;

    if (stats == NULL || stats->start_ns == 0) {
        return 0.0;
    }
    end_ns = stats->active ? timing_now_ns() : stats->end_ns;
    return timing_diff_ms(stats->start_ns, end_ns);
}

size_t stats_peak_bucket(const stats_t *stats, size_t *index)
{
    size_t best = 0;
    size_t best_index = 0;
    size_t i;

    if (stats == NULL || stats->buckets == NULL) {
        if (index != NULL) {
            *index = 0;
        }
        return 0;
    }
    for (i = 0; i < stats->bucket_count; i++) {
        if (stats->buckets[i] > best) {
            best = stats->buckets[i];
            best_index = i;
        }
    }
    if (index != NULL) {
        *index = best_index;
    }
    return best;
}

bool stats_check(const stats_t *stats, char *buffer, size_t size)
{
    uint64_t type_sum = 0;
    uint64_t bucket_sum = 0;
    size_t i;

    if (stats == NULL || stats->buckets == NULL) {
        if (buffer != NULL && size > 0) {
            snprintf(buffer, size, "uninitialized");
        }
        return false;
    }
    for (i = 0; i < MESSAGE_STATS_SLOTS; i++) {
        type_sum += stats->type_totals[i];
    }
    for (i = 0; i < stats->bucket_count; i++) {
        bucket_sum += stats->buckets[i];
    }
    if (buffer != NULL && size > 0) {
        snprintf(buffer, size,
                 "total=%" PRIu64 " types=%" PRIu64 " buckets=%" PRIu64
                 " overflow=%" PRIu64,
                 stats->total, type_sum, bucket_sum, stats->bucket_overflow);
    }
    return type_sum == stats->total
        && bucket_sum + stats->bucket_overflow == stats->total
        && stats->timer_total + stats->x11_total == stats->total;
}

static void json_string(FILE *stream, const char *text)
{
    const unsigned char *cursor = (const unsigned char *)text;

    fputc('"', stream);
    while (*cursor != '\0') {
        switch (*cursor) {
        case '"':
            fputs("\\\"", stream);
            break;
        case '\\':
            fputs("\\\\", stream);
            break;
        case '\n':
            fputs("\\n", stream);
            break;
        case '\r':
            fputs("\\r", stream);
            break;
        case '\t':
            fputs("\\t", stream);
            break;
        default:
            if (*cursor < 0x20) {
                fprintf(stream, "\\u%04x", *cursor);
            } else {
                fputc(*cursor, stream);
            }
            break;
        }
        cursor++;
    }
    fputc('"', stream);
}

int stats_write_json(const stats_t *stats, const stats_meta_t *meta,
                     const char *path)
{
    FILE *stream;
    size_t peak_index;
    size_t peak;
    size_t i;
    int slot;
    bool first;
    char check[256];
    bool valid;

    if (stats == NULL || meta == NULL || path == NULL || path[0] == '\0') {
        return -1;
    }
    stream = fopen(path, "w");
    if (stream == NULL) {
        return -1;
    }
    peak = stats_peak_bucket(stats, &peak_index);
    valid = stats_check(stats, check, sizeof(check));
    fprintf(stream, "{\n");
    fprintf(stream, "  \"variant\": %d,\n", meta->variant);
    fprintf(stream, "  \"student_id\": %d,\n", meta->student_id);
    fprintf(stream, "  \"seed\": %d,\n", meta->seed);
    fprintf(stream, "  \"rate_hz\": %u,\n", meta->rate_hz);
    fprintf(stream, "  \"bucket_ms\": %u,\n", stats->bucket_ms);
    fprintf(stream, "  \"elapsed_ms\": %.3f,\n", stats_elapsed_ms(stats));
    fprintf(stream, "  \"started_unix_ms\": %" PRIu64 ",\n",
            meta->started_unix_ms);
    fprintf(stream, "  \"window_title\": ");
    json_string(stream, meta->window_title != NULL ? meta->window_title : "");
    fprintf(stream, ",\n");
    fprintf(stream, "  \"total_messages\": %" PRIu64 ",\n", stats->total);
    fprintf(stream, "  \"timer_messages\": %" PRIu64 ",\n",
            stats->timer_total);
    fprintf(stream, "  \"x11_messages\": %" PRIu64 ",\n", stats->x11_total);
    fprintf(stream, "  \"bucket_overflow\": %" PRIu64 ",\n",
            stats->bucket_overflow);
    fprintf(stream, "  \"peak_bucket\": %zu,\n", peak);
    fprintf(stream, "  \"peak_bucket_index\": %zu,\n", peak_index);
    fprintf(stream, "  \"type_counts\": {");
    first = true;
    for (slot = 0; slot < MESSAGE_STATS_SLOTS; slot++) {
        if (stats->type_totals[slot] == 0) {
            continue;
        }
        fprintf(stream, "%s\n    ", first ? "" : ",");
        json_string(stream, message_slot_name(slot));
        fprintf(stream, ": %" PRIu64, stats->type_totals[slot]);
        first = false;
    }
    fprintf(stream, "%s},\n", first ? "" : "\n  ");
    fprintf(stream, "  \"bucket_totals\": [");
    for (i = 0; i < stats->bucket_count; i++) {
        fprintf(stream, "%s%u", i == 0 ? "" : ", ", stats->buckets[i]);
    }
    fprintf(stream, "],\n");
    fprintf(stream, "  \"bucket_types\": {");
    first = true;
    for (slot = 0; slot < MESSAGE_STATS_SLOTS; slot++) {
        if (stats->type_totals[slot] == 0) {
            continue;
        }
        fprintf(stream, "%s\n    ", first ? "" : ",");
        json_string(stream, message_slot_name(slot));
        fprintf(stream, ": [");
        for (i = 0; i < stats->bucket_count; i++) {
            fprintf(stream, "%s%u", i == 0 ? "" : ", ",
                    stats->bucket_types[(size_t)slot * stats->bucket_count
                                        + i]);
        }
        fprintf(stream, "]");
        first = false;
    }
    fprintf(stream, "%s},\n", first ? "" : "\n  ");
    fprintf(stream, "  \"dispatch_count\": %" PRIu64 ",\n",
            stats->dispatch_count);
    fprintf(stream, "  \"dispatch_avg_ms\": %.4f,\n",
            stats->dispatch_count > 0
                ? (double)stats->dispatch_sum_ns
                    / (double)stats->dispatch_count / 1000000.0
                : 0.0);
    fprintf(stream, "  \"dispatch_max_ms\": %.4f,\n",
            (double)stats->dispatch_max_ns / 1000000.0);
    fprintf(stream, "  \"jitter_count\": %" PRIu64 ",\n",
            stats->jitter_count);
    fprintf(stream, "  \"jitter_avg_ms\": %.4f,\n",
            stats->jitter_count > 0
                ? (double)stats->jitter_sum_ns
                    / (double)stats->jitter_count / 1000000.0
                : 0.0);
    fprintf(stream, "  \"jitter_max_ms\": %.4f,\n",
            (double)stats->jitter_max_ns / 1000000.0);
    fprintf(stream, "  \"render_count\": %" PRIu64 ",\n",
            stats->render_count);
    fprintf(stream, "  \"render_avg_ms\": %.4f,\n",
            stats->render_count > 0
                ? (double)stats->render_sum_ns
                    / (double)stats->render_count / 1000000.0
                : 0.0);
    fprintf(stream, "  \"render_max_ms\": %.4f,\n",
            (double)stats->render_max_ns / 1000000.0);
    fprintf(stream, "  \"aggregation_check\": \"%s\",\n",
            valid ? "OK" : "FAIL");
    fprintf(stream, "  \"check_details\": ");
    json_string(stream, check);
    fprintf(stream, "\n}\n");
    if (fclose(stream) != 0) {
        return -1;
    }
    return 0;
}

int stats_write_buckets_csv(const stats_t *stats, const char *path)
{
    FILE *stream;
    int active_slots[MESSAGE_STATS_SLOTS];
    int active_count = 0;
    size_t i;
    int slot;

    if (stats == NULL || path == NULL || path[0] == '\0') {
        return -1;
    }
    stream = fopen(path, "w");
    if (stream == NULL) {
        return -1;
    }
    for (slot = 0; slot < MESSAGE_STATS_SLOTS; slot++) {
        if (stats->type_totals[slot] > 0) {
            active_slots[active_count++] = slot;
        }
    }
    fprintf(stream, "bucket,start_ms,total");
    for (i = 0; i < (size_t)active_count; i++) {
        fprintf(stream, ",%s", message_slot_name(active_slots[i]));
    }
    fprintf(stream, "\n");
    for (i = 0; i < stats->bucket_count; i++) {
        fprintf(stream, "%zu,%zu,%u", i, i * stats->bucket_ms,
                stats->buckets[i]);
        for (slot = 0; slot < active_count; slot++) {
            fprintf(stream, ",%u",
                    stats->bucket_types[(size_t)active_slots[slot]
                                        * stats->bucket_count + i]);
        }
        fprintf(stream, "\n");
    }
    if (fclose(stream) != 0) {
        return -1;
    }
    return 0;
}
