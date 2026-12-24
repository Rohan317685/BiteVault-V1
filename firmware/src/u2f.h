#pragma once
#include <stdint.h>

// The USB transport owns the buffer. Replace the request with its response.
#define BV_MAX_REPLY 640
unsigned bv_command(uint32_t cid, uint8_t *buf, unsigned len);
