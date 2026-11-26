#ifndef LR6_MESSAGE_QUEUE_H
#define LR6_MESSAGE_QUEUE_H

#include <stdbool.h>
#include <stdint.h>

#include <X11/Xlib.h>

#include "hook.h"
#include "message.h"
#include "timer.h"

typedef struct {
    Display *display;
    int x_fd;
    ticker_t ticker;
    hook_chain_t hooks;
    uint64_t pending_ticks;
    bool fatal;
} message_queue_t;

int queue_init(message_queue_t *queue, Display *display, uint32_t rate_hz);
int queue_next(message_queue_t *queue, message_t *message, int timeout_ms);
int queue_arm(message_queue_t *queue);
int queue_disarm(message_queue_t *queue);
int queue_set_rate(message_queue_t *queue, uint32_t rate_hz);
hook_chain_t *queue_hooks(message_queue_t *queue);
void queue_destroy(message_queue_t *queue);

#endif
