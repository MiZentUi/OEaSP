#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <X11/Xutil.h>
#include <X11/keysym.h>

#define UI_WIDTH 920
#define UI_HEIGHT 620
#define UI_BUTTON_COUNT 6
#define UI_BUTTON_WIDTH 130
#define UI_BUTTON_HEIGHT 52
#define UI_BUTTON_Y 500

struct ui {
    Display *display;
    int screen;
    Window window;
    GC gc;
    XFontStruct *font;
    Window buttons[UI_BUTTON_COUNT];
    ui_action_t actions[UI_BUTTON_COUNT];
    const char *labels[UI_BUTTON_COUNT];
    ui_action_cb callback;
    void *user;
    Atom wm_delete;
    unsigned long color_background;
    unsigned long color_foreground;
    unsigned long color_button;
    unsigned long color_button_active;
    unsigned long color_accent;
    unsigned long color_muted;
    ui_snapshot_t snapshot;
};

static unsigned long alloc_color(Display *display, int screen,
                                 const char *name, unsigned long fallback)
{
    Colormap colormap = DefaultColormap(display, screen);
    XColor color;
    XColor exact;

    if (XAllocNamedColor(display, colormap, name, &color, &exact)) {
        return color.pixel;
    }
    return fallback;
}

static void set_color(ui_t *ui, unsigned long color)
{
    XSetForeground(ui->display, ui->gc, color);
}

static void draw_text(ui_t *ui, Window window, int x, int y, const char *text)
{
    XDrawString(ui->display, window, ui->gc, x, y, text, (int)strlen(text));
}

static void draw_button(ui_t *ui, int index)
{
    Window button = ui->buttons[index];
    int text_width = XTextWidth(ui->font, ui->labels[index],
                                (int)strlen(ui->labels[index]));
    int x = (UI_BUTTON_WIDTH - text_width) / 2;

    set_color(ui, index == 0 || index == 1
                      ? ui->color_button_active : ui->color_button);
    XFillRectangle(ui->display, button, ui->gc, 0, 0,
                   UI_BUTTON_WIDTH, UI_BUTTON_HEIGHT);
    set_color(ui, ui->color_accent);
    XDrawRectangle(ui->display, button, ui->gc, 0, 0,
                   UI_BUTTON_WIDTH - 1, UI_BUTTON_HEIGHT - 1);
    set_color(ui, ui->color_foreground);
    draw_text(ui, button, x, UI_BUTTON_HEIGHT / 2 + 6, ui->labels[index]);
}

static void draw_bars(ui_t *ui)
{
    int left = 30;
    int top = 300;
    int width = UI_WIDTH - 60;
    int height = 170;
    size_t count = ui->snapshot.bucket_count;
    size_t groups;
    size_t i;
    uint64_t peak = 0;
    char label[128];

    set_color(ui, ui->color_muted);
    snprintf(label, sizeof(label), "Message distribution by %u ms buckets",
             ui->snapshot.bucket_ms);
    draw_text(ui, ui->window, left, top - 10, label);
    set_color(ui, ui->color_accent);
    XDrawRectangle(ui->display, ui->window, ui->gc, left, top, width, height);
    if (count == 0 || ui->snapshot.buckets == NULL) {
        return;
    }
    groups = count;
    if (groups > (size_t)(width - 6)) {
        groups = (size_t)(width - 6);
    }
    for (i = 0; i < groups; i++) {
        size_t first = i * count / groups;
        size_t last = (i + 1) * count / groups;
        uint64_t value = 0;
        size_t index;

        for (index = first; index < last; index++) {
            value += ui->snapshot.buckets[index];
        }
        if (value > peak) {
            peak = value;
        }
    }
    if (peak == 0) {
        peak = 1;
    }
    set_color(ui, ui->color_foreground);
    for (i = 0; i < groups; i++) {
        size_t first = i * count / groups;
        size_t last = (i + 1) * count / groups;
        uint64_t value = 0;
        size_t index;
        int bar_height;
        int bar_width = (width - 6) / (int)groups;

        for (index = first; index < last; index++) {
            value += ui->snapshot.buckets[index];
        }
        bar_height = (int)((uint64_t)(height - 6) * value / peak);
        if (bar_width < 1) {
            bar_width = 1;
        }
        if (bar_height > 0) {
            XFillRectangle(ui->display, ui->window, ui->gc,
                           left + 3 + (int)i * bar_width,
                           top + height - 3 - bar_height,
                           (unsigned)bar_width, (unsigned)bar_height);
        }
    }
}

static void ui_draw(ui_t *ui)
{
    char line[160];
    int y = 42;
    int i;
    const char *state = ui->snapshot.monitoring ? "MONITORING" : "IDLE";

    set_color(ui, ui->color_background);
    XFillRectangle(ui->display, ui->window, ui->gc, 0, 0,
                   UI_WIDTH, UI_HEIGHT);
    set_color(ui, ui->color_foreground);
    snprintf(line, sizeof(line),
             "LR6 variant 26: window message intensity (WH_GETMESSAGE analogue)");
    draw_text(ui, ui->window, 30, 28, line);

    snprintf(line, sizeof(line), "State: %s    Timer: %u Hz    Bucket: %u ms",
             state, ui->snapshot.rate_hz, ui->snapshot.bucket_ms);
    set_color(ui, ui->snapshot.monitoring ? ui->color_accent
                                         : ui->color_foreground);
    draw_text(ui, ui->window, 30, y, line);
    set_color(ui, ui->color_foreground);
    y += 27;
    snprintf(line, sizeof(line), "Messages total: %llu",
             (unsigned long long)ui->snapshot.total);
    draw_text(ui, ui->window, 30, y, line);
    y += 24;
    snprintf(line, sizeof(line), "Timer messages: %llu    X11 messages: %llu",
             (unsigned long long)ui->snapshot.timer_total,
             (unsigned long long)ui->snapshot.x11_total);
    draw_text(ui, ui->window, 30, y, line);
    y += 24;
    snprintf(line, sizeof(line), "Peak bucket: %llu messages",
             (unsigned long long)ui->snapshot.peak_bucket);
    draw_text(ui, ui->window, 30, y, line);
    y += 24;
    snprintf(line, sizeof(line),
             "Dispatch avg / max: %.3f / %.3f ms", ui->snapshot.dispatch_avg_ms,
             ui->snapshot.dispatch_max_ms);
    draw_text(ui, ui->window, 30, y, line);
    y += 24;
    snprintf(line, sizeof(line),
             "Timer jitter avg / max: %.3f / %.3f ms",
             ui->snapshot.jitter_avg_ms, ui->snapshot.jitter_max_ms);
    draw_text(ui, ui->window, 30, y, line);

    draw_bars(ui);
    for (i = 0; i < UI_BUTTON_COUNT; i++) {
        draw_button(ui, i);
    }
    set_color(ui, ui->color_muted);
    draw_text(ui, ui->window, 30, 590,
              "Start / Stop / Reset, rate buttons. Press q or Esc to quit.");
}

int ui_create(ui_t **result, Display *display, const char *title,
              bool override_redirect, ui_action_cb callback, void *user)
{
    ui_t *ui;
    XSetWindowAttributes attributes;
    int i;
    static const ui_action_t actions[UI_BUTTON_COUNT] = {
        UI_ACTION_START, UI_ACTION_STOP, UI_ACTION_RESET,
        UI_ACTION_RATE_10, UI_ACTION_RATE_50, UI_ACTION_RATE_100
    };
    static const char *labels[UI_BUTTON_COUNT] = {
        "Start", "Stop", "Reset", "10 Hz", "50 Hz", "100 Hz"
    };

    if (result == NULL || display == NULL) {
        return -1;
    }
    ui = calloc(1, sizeof(*ui));
    if (ui == NULL) {
        return -1;
    }
    ui->display = display;
    ui->screen = DefaultScreen(display);
    ui->callback = callback;
    ui->user = user;
    ui->color_background = alloc_color(display, ui->screen, "white",
                                       WhitePixel(display, ui->screen));
    ui->color_foreground = alloc_color(display, ui->screen, "black",
                                       BlackPixel(display, ui->screen));
    ui->color_button = alloc_color(display, ui->screen, "#DCE6F2", 0x00DCE6F2);
    ui->color_button_active = alloc_color(display, ui->screen, "#C8DCF5",
                                          0x00C8DCF5);
    ui->color_accent = alloc_color(display, ui->screen, "#1A4F8B", 0x001A4F8B);
    ui->color_muted = alloc_color(display, ui->screen, "#4A5568", 0x004A5568);

    attributes.background_pixel = ui->color_background;
    attributes.event_mask = ExposureMask | KeyPressMask;
    attributes.override_redirect = override_redirect ? True : False;
    ui->window = XCreateWindow(display, RootWindow(display, ui->screen),
                               40, 40, UI_WIDTH, UI_HEIGHT, 2,
                               CopyFromParent, InputOutput, CopyFromParent,
                               CWBackPixel | CWEventMask | CWOverrideRedirect,
                               &attributes);
    if (ui->window == 0) {
        free(ui);
        return -1;
    }
    ui->wm_delete = XInternAtom(display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(display, ui->window, &ui->wm_delete, 1);
    XStoreName(display, ui->window, title != NULL ? title : "LR6");

    ui->font = XLoadQueryFont(display, "9x15");
    if (ui->font == NULL) {
        ui->font = XLoadQueryFont(display, "fixed");
    }
    if (ui->font == NULL) {
        XDestroyWindow(display, ui->window);
        free(ui);
        return -1;
    }
    ui->gc = XCreateGC(display, ui->window, 0, NULL);
    if (ui->gc == 0) {
        XFreeFont(display, ui->font);
        XDestroyWindow(display, ui->window);
        free(ui);
        return -1;
    }
    XSetFont(display, ui->gc, ui->font->fid);

    for (i = 0; i < UI_BUTTON_COUNT; i++) {
        attributes.background_pixel = ui->color_button;
        attributes.event_mask = ExposureMask | ButtonPressMask
                              | ButtonReleaseMask | EnterWindowMask
                              | LeaveWindowMask;
        ui->buttons[i] = XCreateWindow(display, ui->window,
                                       30 + i * 145, UI_BUTTON_Y,
                                       UI_BUTTON_WIDTH, UI_BUTTON_HEIGHT, 1,
                                       CopyFromParent, InputOutput,
                                       CopyFromParent,
                                       CWBackPixel | CWEventMask, &attributes);
        if (ui->buttons[i] == 0) {
            ui_destroy(ui);
            return -1;
        }
        ui->actions[i] = actions[i];
        ui->labels[i] = labels[i];
        XSelectInput(display, ui->buttons[i], attributes.event_mask);
        XMapWindow(display, ui->buttons[i]);
    }
    ui->snapshot.rate_hz = 10;
    ui->snapshot.bucket_ms = 100;
    XMapRaised(display, ui->window);
    XSync(display, False);
    *result = ui;
    return 0;
}

void ui_update(ui_t *ui, const ui_snapshot_t *snapshot)
{
    if (ui == NULL || snapshot == NULL) {
        return;
    }
    ui->snapshot = *snapshot;
    ui_draw(ui);
    XFlush(ui->display);
}

static int button_index(const ui_t *ui, Window window)
{
    int i;

    for (i = 0; i < UI_BUTTON_COUNT; i++) {
        if (ui->buttons[i] == window) {
            return i;
        }
    }
    return -1;
}

int ui_handle_event(ui_t *ui, XEvent *event)
{
    int index;

    if (ui == NULL || event == NULL) {
        return 0;
    }
    switch (event->type) {
    case Expose:
        if (event->xexpose.count == 0) {
            ui_draw(ui);
        }
        break;
    case ButtonPress:
        index = button_index(ui, event->xbutton.window);
        if (index >= 0 && ui->callback != NULL) {
            ui->callback(ui->user, ui->actions[index]);
        }
        break;
    case KeyPress: {
        KeySym key = XLookupKeysym(&event->xkey, 0);
        if (key == XK_q || key == XK_Escape) {
            return 1;
        }
        break;
    }
    case ClientMessage:
        if ((Atom)event->xclient.data.l[0] == ui->wm_delete) {
            return 1;
        }
        break;
    case DestroyNotify:
        if (event->xdestroywindow.window == ui->window) {
            return 1;
        }
        break;
    default:
        break;
    }
    return 0;
}

void ui_destroy(ui_t *ui)
{
    int i;

    if (ui == NULL) {
        return;
    }
    for (i = 0; i < UI_BUTTON_COUNT; i++) {
        if (ui->buttons[i] != 0) {
            XDestroyWindow(ui->display, ui->buttons[i]);
        }
    }
    if (ui->gc != 0) {
        XFreeGC(ui->display, ui->gc);
    }
    if (ui->font != NULL) {
        XFreeFont(ui->display, ui->font);
    }
    if (ui->window != 0) {
        XDestroyWindow(ui->display, ui->window);
    }
    free(ui);
}

Window ui_window(const ui_t *ui)
{
    return ui != NULL ? ui->window : 0;
}
