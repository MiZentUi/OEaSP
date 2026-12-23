#ifndef LR6_TIMING_H
#define LR6_TIMING_H

#include <stddef.h>
#include <stdint.h>

uint64_t timing_now_ns(void);
uint64_t timing_realtime_ms(void);
double timing_diff_ms(uint64_t start_ns, uint64_t end_ns);
void timing_format_now(char *buffer, size_t size);

#endif
