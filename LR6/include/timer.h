#ifndef LR6_TIMER_H
#define LR6_TIMER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int fd;
    uint32_t rate_hz;
    bool armed;
} ticker_t;

int ticker_init(ticker_t *ticker, uint32_t rate_hz);
int ticker_arm(ticker_t *ticker, uint32_t rate_hz);
int ticker_disarm(ticker_t *ticker);
int ticker_read(ticker_t *ticker, uint64_t *expirations);
void ticker_close(ticker_t *ticker);

#endif
