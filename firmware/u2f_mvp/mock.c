#ifndef BV_HOST_TEST
#error Desktop test only
#endif
#include "mock.h"
#include "platform.h"
#include "u2f.h"
#include <string.h>
static uint8_t cert[1024],handle[U2F_KEY_HANDLE_SIZE],app[32];
static int occupied,pressed;
static uint16_t cert_len;
static uint32_t counter;
typedef int (*hook_t)(int,uint8_t *,unsigned,uint8_t *);
static hook_t hook;
int setup_test(hook_t f,uint8_t *p,unsigned n) {
    if (n>sizeof cert) return 0;
    hook=f; cert_len=n; memcpy(cert,p,n); return 1;
}
void test_press(void) { pressed=1; }
int8_t u2f_get_user_feedback(void) { int ok=pressed; pressed=0; return ok?0:-1; }
uint8_t *u2f_get_attestation_cert(void) { return cert; }
uint16_t u2f_attestation_cert_size(void) { return cert_len; }
int bv_slot_available(void) { return !occupied; }
int bv_store(uint8_t *kh,uint8_t *a) {
    if (occupied) return -1;
    memcpy(handle,kh,sizeof handle); memcpy(app,a,32); occupied=1; return 0;
}
int bv_matches(uint8_t *kh,uint8_t *a) {
    return occupied && !memcmp(kh,handle,sizeof handle) && !memcmp(a,app,32);
}
ATCA_STATUS atcab_sha(uint16_t n,const uint8_t *p,uint8_t *d) { return hook(0,(uint8_t*)p,n,d); }
ATCA_STATUS atcab_sign(uint16_t k,const uint8_t *p,uint8_t *s) { return hook(1+k,(uint8_t*)p,32,s); }
ATCA_STATUS atcab_genkey(uint16_t k,uint8_t *p) { return k==BV_CRED?hook(3,0,0,p):-1; }
ATCA_STATUS atcab_random(uint8_t *p) { return hook(4,0,0,p); }
ATCA_STATUS atcab_counter_increment(uint16_t k,uint32_t *v) { if(k) return -1; *v=++counter; return 0; }
