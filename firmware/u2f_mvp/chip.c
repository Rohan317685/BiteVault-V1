// One credential. The board must provide approval, certificate, slot selection
// and durable metadata. No automatic slot configuration or locking.
#include "backend.h"
#include "u2f.h"
#include <string.h>
#ifdef BV_HOST_TEST
#include "mock.h"
#else
#include "cryptoauthlib.h"
#endif
#include "platform.h"

int bv_hash(uint8_t *p,uint16_t n,uint8_t *d) { return atcab_sha(n,p,d)!=ATCA_SUCCESS; }
int bv_sign(int attest,uint8_t *d,uint8_t *s) {
    return atcab_sign(attest?BV_ATTEST:BV_CRED,d,s)!=ATCA_SUCCESS;
}
int bv_increment(uint32_t *v) { return atcab_counter_increment(BV_COUNTER,v)!=ATCA_SUCCESS; }
int8_t u2f_new_keypair(uint8_t *kh,uint8_t *app,uint8_t *pub) {
    uint8_t nonce[32];
    if (!bv_slot_available() || atcab_random(nonce)!=ATCA_SUCCESS) return -1;
    memcpy(kh,nonce,32);
    if (atcab_random(nonce)!=ATCA_SUCCESS) return -1;
    memcpy(kh+32,nonce,U2F_KEY_HANDLE_SIZE-32);
    if (atcab_genkey(BV_CRED,pub)!=ATCA_SUCCESS) return -1;
    return bv_store(kh,app)?-1:0;
}
int8_t u2f_appid_eq(uint8_t *kh,uint8_t *app) { return bv_matches(kh,app)?0:-1; }
int8_t u2f_load_key(uint8_t *kh,uint8_t *app) { return u2f_appid_eq(kh,app); }
