#include "message_queue.h"

#include <errno.h>
#include <poll.h>

#include "timing.h"

int queue_init(message_queue_t *queue, Display *display, uint32_t rate_hz)
{
    if (queue == NULL || display == NULL || rate_hz == 0) {
        errno = EINVAL;
        return -1;
    }
    queue->display = display;
    queue->x_fd = ConnectionNumber(display);
    queue->pending_ticks = 0;
    queue->fatal = false;
    hook_chain_init(&queue->hooks);
    if (ticker_init(&queue->ticker, rate_hz) != 0) {
        return -1;
    }
    return 0;
}

hook_chain_t *queue_hooks(message_queue_t *queue)
{
    return &queue->hooks;
}

int queue_arm(message_queue_t *queue)
{
    if (queue == NULL) {
        return -1;
    }
    queue->pending_ticks = 0;
    return ticker_arm(&queue->ticker, queue->ticker.rate_hz);
}

int queue_disarm(message_queue_t *queue)
{
    if (queue == NULL) {
        return -1;
    }
    queue->pending_ticks = 0;
    return ticker_disarm(&queue->ticker);
}

int queue_set_rate(message_queue_t *queue, uint32_t rate_hz)
{
    if (queue == NULL || rate_hz == 0) {
        errno = EINVAL;
        return -1;
    }
    if (queue->ticker.armed) {
        return ticker_arm(&queue->ticker, rate_hz);
    }
    queue->ticker.rate_hz = rate_hz;
    return 0;
}

static int deliver(message_queue_t *queue, message_t *message, bool timer)
{
    message->timer = timer;
    message->received_ns = timing_now_ns();
    if (!timer) {
        XNextEvent(queue->display, &message->event);
    }
    hook_dispatch(&queue->hooks, message);
    return 1;
}

int queue_next(message_queue_t *queue, message_t *message, int timeout_ms)
{
    struct pollfd descriptors[2];
    int nfds;
    int ready;

    if (queue == NULL || message == NULL) {
        return -1;
    }
    for (;;) {
        if (XPending(queue->display) > 0) {
            return deliver(queue, message, false);
        }
        if (queue->pending_ticks > 0) {
            queue->pending_ticks--;
            return deliver(queue, message, true);
        }
        descriptors[0].fd = queue->x_fd;
        descriptors[0].events = POLLIN;
        descriptors[0].revents = 0;
        nfds = 1;
        if (queue->ticker.armed) {
            descriptors[1].fd = queue->ticker.fd;
            descriptors[1].events = POLLIN;
            descriptors[1].revents = 0;
            nfds = 2;
        }
        ready = poll(descriptors, (nfds_t)nfds, timeout_ms);
        if (ready < 0) {
            if (errno == EINTR) {
                return 0;
            }
            queue->fatal = true;
            return -1;
        }
        if (ready == 0) {
            return 0;
        }
        if (descriptors[0].revents & (POLLERR | POLLNVAL | POLLHUP)) {
            queue->fatal = true;
            return -1;
        }
        if (nfds == 2 && (descriptors[1].revents & POLLIN)) {
            uint64_t expirations = 0;
            if (ticker_read(&queue->ticker, &expirations) != 0) {
                queue->fatal = true;
                return -1;
            }
            queue->pending_ticks += expirations;
        }
    }
}

void queue_destroy(message_queue_t *queue)
{
    if (queue == NULL) {
        return;
    }
    hook_clear(&queue->hooks);
    ticker_close(&queue->ticker);
}
