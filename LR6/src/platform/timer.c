#include "timer.h"

#include <errno.h>
#include <stddef.h>
#include <sys/timerfd.h>
#include <unistd.h>

static void fill_interval(struct itimerspec *spec, uint64_t interval_ns)
{
    spec->it_interval.tv_sec = (time_t)(interval_ns / 1000000000ULL);
    spec->it_interval.tv_nsec = (long)(interval_ns % 1000000000ULL);
    spec->it_value = spec->it_interval;
}

int ticker_init(ticker_t *ticker, uint32_t rate_hz)
{
    if (ticker == NULL || rate_hz == 0) {
        errno = EINVAL;
        return -1;
    }
    ticker->fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (ticker->fd < 0) {
        return -1;
    }
    ticker->rate_hz = rate_hz;
    ticker->armed = false;
    return 0;
}

int ticker_arm(ticker_t *ticker, uint32_t rate_hz)
{
    struct itimerspec spec;

    if (ticker == NULL || ticker->fd < 0 || rate_hz == 0) {
        errno = EINVAL;
        return -1;
    }
    ticker->rate_hz = rate_hz;
    fill_interval(&spec, 1000000000ULL / rate_hz);
    if (timerfd_settime(ticker->fd, 0, &spec, NULL) != 0) {
        ticker->armed = false;
        return -1;
    }
    ticker->armed = true;
    return 0;
}

int ticker_disarm(ticker_t *ticker)
{
    struct itimerspec spec;

    if (ticker == NULL || ticker->fd < 0) {
        errno = EINVAL;
        return -1;
    }
    spec.it_interval.tv_sec = 0;
    spec.it_interval.tv_nsec = 0;
    spec.it_value.tv_sec = 0;
    spec.it_value.tv_nsec = 0;
    if (timerfd_settime(ticker->fd, 0, &spec, NULL) != 0) {
        return -1;
    }
    ticker->armed = false;
    return 0;
}

int ticker_read(ticker_t *ticker, uint64_t *expirations)
{
    uint64_t value = 0;
    ssize_t count;

    if (ticker == NULL || expirations == NULL) {
        errno = EINVAL;
        return -1;
    }
    count = read(ticker->fd, &value, sizeof(value));
    if (count == (ssize_t)sizeof(value)) {
        *expirations = value;
        return 0;
    }
    if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
        *expirations = 0;
        return 0;
    }
    return -1;
}

void ticker_close(ticker_t *ticker)
{
    if (ticker != NULL && ticker->fd >= 0) {
        close(ticker->fd);
        ticker->fd = -1;
        ticker->armed = false;
    }
}
