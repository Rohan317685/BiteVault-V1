#pragma once
#include <stdint.h>
#include <stdbool.h>

#define HANDLE_BYTES 44
#define CERT_MAX 384
#define SIG_MAX 72

bool chip_init(void);
bool chip_ready(void);
bool chip_empty(void);
bool chip_matches(const uint8_t *app, const uint8_t *handle);
bool chip_generate(uint8_t *handle, uint8_t *pub);
bool chip_commit(const uint8_t *app, const uint8_t *handle, const uint8_t *pub);
bool chip_counter(uint32_t *count);
unsigned chip_sign(bool attest, const uint8_t *data, unsigned len, uint8_t *signature);
unsigned chip_certificate(uint8_t *out);

bool bv_confirm(uint32_t cid, const uint8_t *request, unsigned len);
void bv_cancel(void);
