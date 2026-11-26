#ifndef LR6_UI_H
#define LR6_UI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <X11/Xlib.h>

typedef enum {
    UI_ACTION_START = 0,
    UI_ACTION_STOP,
    UI_ACTION_RESET,
    UI_ACTION_RATE_10,
    UI_ACTION_RATE_50,
    UI_ACTION_RATE_100
} ui_action_t;

typedef struct {
    bool monitoring;
    uint32_t rate_hz;
    uint32_t bucket_ms;
    uint64_t total;
    uint64_t timer_total;
    uint64_t x11_total;
    uint64_t peak_bucket;
    double dispatch_avg_ms;
    double dispatch_max_ms;
    double jitter_avg_ms;
    double jitter_max_ms;
    const uint32_t *buckets;
    size_t bucket_count;
} ui_snapshot_t;

typedef void (*ui_action_cb)(void *user, ui_action_t action);

typedef struct ui ui_t;

int ui_create(ui_t **result, Display *display, const char *title,
              bool override_redirect, ui_action_cb callback, void *user);
void ui_update(ui_t *ui, const ui_snapshot_t *snapshot);
int ui_handle_event(ui_t *ui, XEvent *event);
void ui_destroy(ui_t *ui);
Window ui_window(const ui_t *ui);

#endif
