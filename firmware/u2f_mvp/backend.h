#ifndef BV_BACKEND_H
#define BV_BACKEND_H
#include <stdint.h>
int bv_hash(uint8_t *message,uint16_t size,uint8_t *digest);
int bv_sign(int attest,uint8_t *digest,uint8_t *sig);
int bv_increment(uint32_t *value);
uint16_t bv_command(uint8_t *p,uint16_t n);
#endif
