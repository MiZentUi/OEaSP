#ifndef LR6_MESSAGE_H
#define LR6_MESSAGE_H

#include <stdbool.h>
#include <stdint.h>

#include <X11/Xlib.h>

#define MESSAGE_STATS_SLOTS 64
#define MESSAGE_OTHER_SLOT 63

typedef struct {
    bool timer;
    uint64_t received_ns;
    XEvent event;
} message_t;

int message_stats_slot(const message_t *message);
const char *message_slot_name(int slot);
const char *x11_event_name(int type);

#endif
