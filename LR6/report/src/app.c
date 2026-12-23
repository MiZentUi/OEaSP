#include "app.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <X11/Xlib.h>

#include "logging.h"
#include "message.h"
#include "message_queue.h"
#include "stats.h"
#include "timing.h"
#include "ui.h"

#define APP_VARIANT 26
#define UI_TITLE "LR6 Variant 26 - Window Message Intensity"

static volatile sig_atomic_t g_stop_requested;
static int g_x_errors;

typedef struct {
    const app_options_t *options;
    Display *display;
    int screen;
    message_queue_t queue;
    bool queue_ready;
    stats_t stats;
    bool stats_ready;
    ui_t *ui;
    uint32_t rate_hz;
    bool monitoring;
    uint64_t last_timer_ns;
    uint64_t last_ui_ns;
    uint64_t audit_count;
    int exit_code;
} app_t;

static void on_signal(int signal_number)
{
    (void)signal_number;
    g_stop_requested = 1;
}

static int on_x_error(Display *display, XErrorEvent *event)
{
    char text[256];

    text[0] = '\0';
    XGetErrorText(display, event->error_code, text, sizeof(text));
    log_error("X11_ERROR",
              "function=X11 code=%d request=%d text=%s operation=async",
              event->error_code, event->request_code, text);
    g_x_errors++;
    return 0;
}

static int hook_stats(hook_chain_t *chain, hook_entry_t *self,
                      message_t *message)
{
    app_t *app = self->user;

    stats_record_message(&app->stats, message);
    return hook_call_next(chain, self, message);
}

static int hook_audit(hook_chain_t *chain, hook_entry_t *self,
                      message_t *message)
{
    app_t *app = self->user;

    app->audit_count++;
    return hook_call_next(chain, self, message);
}

static double dispatch_avg_ms(const stats_t *stats)
{
    if (stats->dispatch_count == 0) {
        return 0.0;
    }
    return (double)stats->dispatch_sum_ns
         / (double)stats->dispatch_count / 1000000.0;
}

static double jitter_avg_ms(const stats_t *stats)
{
    if (stats->jitter_count == 0) {
        return 0.0;
    }
    return (double)stats->jitter_sum_ns
         / (double)stats->jitter_count / 1000000.0;
}

static void app_update_ui(app_t *app)
{
    ui_snapshot_t snapshot;
    size_t peak_index = 0;
    uint64_t start_ns;

    if (app->ui == NULL || !app->stats_ready) {
        return;
    }
    memset(&snapshot, 0, sizeof(snapshot));
    snapshot.monitoring = app->monitoring;
    snapshot.rate_hz = app->rate_hz;
    snapshot.bucket_ms = app->stats.bucket_ms;
    snapshot.total = app->stats.total;
    snapshot.timer_total = app->stats.timer_total;
    snapshot.x11_total = app->stats.x11_total;
    snapshot.peak_bucket = stats_peak_bucket(&app->stats, &peak_index);
    snapshot.dispatch_avg_ms = dispatch_avg_ms(&app->stats);
    snapshot.dispatch_max_ms = (double)app->stats.dispatch_max_ns / 1000000.0;
    snapshot.jitter_avg_ms = jitter_avg_ms(&app->stats);
    snapshot.jitter_max_ms = (double)app->stats.jitter_max_ns / 1000000.0;
    snapshot.buckets = app->stats.buckets;
    snapshot.bucket_count = app->stats.bucket_count;
    start_ns = timing_now_ns();
    ui_update(app->ui, &snapshot);
    if (app->monitoring) {
        stats_record_render(&app->stats, timing_now_ns() - start_ns);
    }
}

static int app_save_results(app_t *app)
{
    stats_meta_t meta;
    int result = 0;

    if (!app->stats_ready) {
        return -1;
    }
    meta.student_id = STUDENT_ID;
    meta.seed = SEED;
    meta.variant = APP_VARIANT;
    meta.rate_hz = app->rate_hz;
    meta.started_unix_ms = timing_realtime_ms() - (uint64_t)stats_elapsed_ms(
        &app->stats);
    meta.window_title = UI_TITLE;
    if (stats_write_json(&app->stats, &meta, app->options->json_path) != 0) {
        log_error("STATS_SAVE",
                  "function=stats_write_json code=%d text=%s file=%s",
                  errno, strerror(errno), app->options->json_path);
        result = -1;
    } else {
        log_event("STATS_SAVE", "file=%s status=OK",
                  app->options->json_path);
    }
    if (app->options->buckets_path[0] != '\0'
        && stats_write_buckets_csv(&app->stats,
                                   app->options->buckets_path) != 0) {
        log_error("STATS_SAVE",
                  "function=stats_write_buckets_csv code=%d text=%s file=%s",
                  errno, strerror(errno), app->options->buckets_path);
        result = -1;
    } else if (app->options->buckets_path[0] != '\0') {
        log_event("STATS_SAVE", "file=%s status=OK",
                  app->options->buckets_path);
    }
    return result;
}

static void print_summary(app_t *app)
{
    char check_buffer[256];
    bool check_ok = stats_check(&app->stats, check_buffer,
                                sizeof(check_buffer));
    double elapsed_ms = stats_elapsed_ms(&app->stats);
    double actual_hz = elapsed_ms > 0.0
        ? (double)app->stats.timer_total / (elapsed_ms / 1000.0) : 0.0;
    size_t peak_index = 0;
    uint64_t peak = stats_peak_bucket(&app->stats, &peak_index);
    int slot;

    printf("SUMMARY rate_hz=%u duration_ms=%.3f bucket_ms=%u total=%llu "
           "timer=%llu x11=%llu peak_bucket=%llu actual_timer_hz=%.3f "
           "dispatch_avg_ms=%.4f dispatch_max_ms=%.4f jitter_avg_ms=%.4f "
           "jitter_max_ms=%.4f render_avg_ms=%.4f render_max_ms=%.4f "
           "overflow=%llu audit=%llu check=%s json=%s\n",
           app->rate_hz, elapsed_ms, app->stats.bucket_ms,
           (unsigned long long)app->stats.total,
           (unsigned long long)app->stats.timer_total,
           (unsigned long long)app->stats.x11_total,
           (unsigned long long)peak, actual_hz, dispatch_avg_ms(&app->stats),
           (double)app->stats.dispatch_max_ns / 1000000.0,
           jitter_avg_ms(&app->stats),
           (double)app->stats.jitter_max_ns / 1000000.0,
           app->stats.render_count > 0
               ? (double)app->stats.render_sum_ns
                   / (double)app->stats.render_count / 1000000.0
               : 0.0,
           (double)app->stats.render_max_ns / 1000000.0,
           (unsigned long long)app->stats.bucket_overflow,
           (unsigned long long)app->audit_count,
           check_ok ? "OK" : "FAIL", app->options->json_path);
    fflush(stdout);
    for (slot = 0; slot < MESSAGE_STATS_SLOTS; slot++) {
        if (app->stats.type_totals[slot] > 0) {
            printf("TYPE %s %llu\n", message_slot_name(slot),
                   (unsigned long long)app->stats.type_totals[slot]);
        }
    }
    fflush(stdout);
}

static void app_monitor_stop(app_t *app, bool save);

static int app_monitor_start(app_t *app)
{
    char check[256];

    if (app->monitoring) {
        return 0;
    }
    stats_start(&app->stats, timing_now_ns());
    app->audit_count = 0;
    app->last_timer_ns = 0;
    app->last_ui_ns = timing_now_ns();
    if (queue_arm(&app->queue) != 0) {
        log_error("TIMER_ARM",
                  "function=timerfd_settime code=%d text=%s rate_hz=%u",
                  errno, strerror(errno), app->rate_hz);
        stats_stop(&app->stats, timing_now_ns());
        return -1;
    }
    app->monitoring = true;
    log_event("MONITOR_START", "rate_hz=%u bucket_ms=%u max_buckets=%zu",
              app->rate_hz, app->stats.bucket_ms, app->stats.bucket_count);
    stats_check(&app->stats, check, sizeof(check));
    app_update_ui(app);
    return 0;
}

static void app_monitor_stop(app_t *app, bool save)
{
    char check[256];
    bool valid;

    if (!app->monitoring) {
        return;
    }
    if (queue_disarm(&app->queue) != 0) {
        log_error("TIMER_DISARM",
                  "function=timerfd_settime code=%d text=%s",
                  errno, strerror(errno));
    }
    stats_stop(&app->stats, timing_now_ns());
    app->monitoring = false;
    valid = stats_check(&app->stats, check, sizeof(check));
    log_event("MONITOR_STOP",
              "total=%llu timer=%llu x11=%llu elapsed_ms=%.3f status=%s",
              (unsigned long long)app->stats.total,
              (unsigned long long)app->stats.timer_total,
              (unsigned long long)app->stats.x11_total,
              stats_elapsed_ms(&app->stats), valid ? "OK" : "FAIL");
    if (app->audit_count != app->stats.total) {
        log_error("AGGREGATION",
                  "function=hook_audit expected=%llu actual=%llu",
                  (unsigned long long)app->stats.total,
                  (unsigned long long)app->audit_count);
        valid = false;
    }
    if (save && app_save_results(app) != 0) {
        app->exit_code = 3;
    }
    if (save) {
        print_summary(app);
    }
    app_update_ui(app);
}

static void app_reset(app_t *app)
{
    if (app->monitoring) {
        if (queue_disarm(&app->queue) != 0) {
            log_error("TIMER_DISARM",
                      "function=timerfd_settime code=%d text=%s",
                      errno, strerror(errno));
        }
        app->monitoring = false;
    }
    stats_clear(&app->stats);
    app->audit_count = 0;
    app->last_timer_ns = 0;
    log_event("MONITOR_RESET", "status=OK");
    app_update_ui(app);
}

static void app_set_rate(app_t *app, uint32_t rate_hz)
{
    if (rate_hz == 0 || rate_hz > 1000) {
        log_error("TIMER_RATE", "function=app_set_rate code=%d text=invalid rate",
                  EINVAL);
        return;
    }
    if (queue_set_rate(&app->queue, rate_hz) != 0) {
        log_error("TIMER_RATE",
                  "function=queue_set_rate code=%d text=%s rate_hz=%u",
                  errno, strerror(errno), rate_hz);
        return;
    }
    app->rate_hz = rate_hz;
    app->last_timer_ns = 0;
    log_event("TIMER_RATE", "rate_hz=%u status=OK", rate_hz);
    app_update_ui(app);
}

static void app_action(void *user, ui_action_t action)
{
    app_t *app = user;

    switch (action) {
    case UI_ACTION_START:
        (void)app_monitor_start(app);
        break;
    case UI_ACTION_STOP:
        app_monitor_stop(app, true);
        break;
    case UI_ACTION_RESET:
        app_reset(app);
        break;
    case UI_ACTION_RATE_10:
        app_set_rate(app, 10);
        break;
    case UI_ACTION_RATE_50:
        app_set_rate(app, 50);
        break;
    case UI_ACTION_RATE_100:
        app_set_rate(app, 100);
        break;
    default:
        break;
    }
}

static int app_loop(app_t *app)
{
    bool auto_started = !app->options->auto_mode;
    uint64_t warmup_deadline = timing_now_ns()
        + (uint64_t)app->options->warmup_ms * 1000000ULL;

    while (!g_stop_requested) {
        message_t message;
        uint64_t now = timing_now_ns();
        uint64_t dispatch_start;
        uint64_t dispatch_end;
        int result;
        int quit = 0;

        if (!auto_started && now >= warmup_deadline) {
            if (app_monitor_start(app) != 0) {
                return 2;
            }
            auto_started = true;
        }
        result = queue_next(&app->queue, &message, 100);
        if (result < 0) {
            log_error("QUEUE_NEXT",
                      "function=queue_next code=%d text=%s operation=poll",
                      errno, strerror(errno));
            return 2;
        }
        dispatch_start = timing_now_ns();
        if (result > 0) {
            if (app->monitoring && message.timer) {
                if (app->last_timer_ns != 0) {
                    uint64_t interval = 1000000000ULL / app->rate_hz;
                    stats_record_timer_jitter(&app->stats,
                                              message.received_ns
                                                  - app->last_timer_ns,
                                              interval);
                }
                app->last_timer_ns = message.received_ns;
            }
            if (!message.timer && ui_handle_event(app->ui, &message.event)) {
                quit = 1;
            }
        }
        dispatch_end = timing_now_ns();
        if (result > 0 && app->monitoring) {
            stats_record_dispatch(&app->stats,
                                  dispatch_end - dispatch_start);
        }
        now = timing_now_ns();
        if (app->monitoring
            && now - app->last_ui_ns >= 100000000ULL) {
            app_update_ui(app);
            app->last_ui_ns = now;
        }
        if (app->options->auto_mode && auto_started && app->monitoring
            && stats_elapsed_ms(&app->stats)
                >= (double)app->options->duration_ms) {
            app_monitor_stop(app, true);
            return app->exit_code;
        }
        if (quit) {
            break;
        }
    }
    return app->exit_code;
}

int app_execute(const app_options_t *options)
{
    app_t app;
    struct sigaction action;
    int status = 0;
    int x_errors_before;

    memset(&app, 0, sizeof(app));
    app.options = options;
    app.rate_hz = options->rate_hz;
    g_stop_requested = 0;
    g_x_errors = 0;
    memset(&action, 0, sizeof(action));
    action.sa_handler = on_signal;
    sigemptyset(&action.sa_mask);
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);

    if (logging_init(options->log_path, options->quiet) != 0) {
        fprintf(stderr, "cannot open journal: %s\n", options->log_path);
        return 2;
    }
    log_event("APP_START", "variant=%d student_id=%d seed=%d rate_hz=%u",
              APP_VARIANT, STUDENT_ID, SEED, options->rate_hz);

    app.display = XOpenDisplay(NULL);
    if (app.display == NULL) {
        log_error("DISPLAY_OPEN",
                  "function=XOpenDisplay code=0 text=cannot open display "
                  "operation=open X11 display");
        status = 2;
        goto cleanup;
    }
    XSetErrorHandler(on_x_error);
    app.screen = DefaultScreen(app.display);
    if (queue_init(&app.queue, app.display, options->rate_hz) != 0) {
        log_error("QUEUE_INIT",
                  "function=queue_init code=%d text=%s operation=create timer",
                  errno, strerror(errno));
        status = 2;
        goto cleanup;
    }
    app.queue_ready = true;
    if (stats_init(&app.stats, options->bucket_ms,
                   options->auto_mode ? options->duration_ms : 600000U) != 0) {
        log_error("STATS_INIT",
                  "function=stats_init code=%d text=%s operation=allocate "
                  "aggregation arrays", errno, strerror(errno));
        status = 2;
        goto cleanup;
    }
    app.stats_ready = true;
    x_errors_before = g_x_errors;
    if (ui_create(&app.ui, app.display, UI_TITLE, options->auto_mode,
                  app_action, &app) != 0) {
        log_error("UI_CREATE",
                  "function=ui_create code=0 text=window creation failed "
                  "operation=create main window");
        status = 2;
        goto cleanup;
    }
    XSync(app.display, False);
    if (g_x_errors > x_errors_before) {
        log_error("UI_CREATE",
                  "function=XSync code=%d text=asynchronous X11 errors",
                  g_x_errors - x_errors_before);
        status = 2;
        goto cleanup;
    }
    if (hook_install(queue_hooks(&app.queue), hook_stats, &app) == NULL
        || hook_install(queue_hooks(&app.queue), hook_audit, &app) == NULL) {
        log_error("HOOK_INSTALL",
                  "function=hook_install code=%d text=%s operation=install "
                  "WH_GETMESSAGE analogue", ENOMEM, strerror(ENOMEM));
        status = 2;
        goto cleanup;
    }
    log_event("HOOK_INSTALL", "count=2 type=GETMESSAGE_ANALOGUE status=OK");
    app_update_ui(&app);
    status = app_loop(&app);
    if (app.monitoring) {
        app_monitor_stop(&app, true);
        if (status == 0) {
            status = app.exit_code;
        }
    }

cleanup:
    if (app.monitoring) {
        app_monitor_stop(&app, true);
        if (status == 0) {
            status = app.exit_code;
        }
    }
    if (app.ui != NULL) {
        ui_destroy(app.ui);
    }
    if (app.queue_ready) {
        queue_destroy(&app.queue);
    }
    if (app.stats_ready) {
        stats_free(&app.stats);
    }
    if (app.display != NULL) {
        XSetErrorHandler(NULL);
        XCloseDisplay(app.display);
    }
    log_event("APP_STOP", "status=%s exit_code=%d errors=%d",
              status == 0 ? "OK" : "FAIL", status, g_x_errors);
    logging_close();
    return status;
}
