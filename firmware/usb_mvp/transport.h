#ifndef BV_TRANSPORT_H
#define BV_TRANSPORT_H
#include <stdint.h>
// Feed only complete 64-byte interrupt OUT reports, from the foreground loop.
void bv_reset(void);
void bv_receive(const uint8_t *report, uint32_t ms);
void bv_poll(uint32_t ms);
int bv_read(uint8_t *report);
int bv_pending(void);
int bv_take_wink(void);
#endif
