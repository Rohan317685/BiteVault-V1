// Dedicated ATECC608A. No configuration writes or lock operations.
#include "cryptoauthlib.h"
#include "backend.h"
#include <string.h>

enum { ATTEST=0, CREDENTIAL=2, RECORD=10, COUNTER=0 };
static ATCAIfaceCfg config={
    .iface_type=ATCA_I2C_IFACE, .devtype=ATECC608,
    .atcai2c={.address=0xc0, .bus=1, .baud=100000},
    .wake_delay=2000, .rx_retries=3
};
static const uint8_t unused[32]="BiteVault-v1:empty";
static uint8_t record[32];
static bool ready, empty;

static bool read_record(uint8_t *out)
{
    return atcab_read_zone(ATCA_ZONE_DATA,RECORD,0,0,out,32)==ATCA_SUCCESS;
}

static bool p256(const uint8_t *cfg, unsigned slot)
{
    const uint8_t *sc=cfg+20+2*slot, *kc=cfg+96+2*slot;
    // Private, external signing, P-256, retrievable public point, no ReqAuth.
    return (sc[0]&0xf1)==0x81 && (sc[1]>>4)==2 &&
           (kc[0]==0x13 || kc[0]==0x33) && !kc[1];
}

bool chip_init(void)
{
    uint8_t cfg[128], pub[64];
    ready=false;
    if (atcab_init(&config)!=ATCA_SUCCESS ||
        atcab_read_config_zone(cfg)!=ATCA_SUCCESS) return false;
    if (cfg[6]!=0x60 || cfg[16]!=0xc0 || cfg[86] || cfg[87] ||
        !p256(cfg,ATTEST) || !p256(cfg,CREDENTIAL) ||
        cfg[40]!=0x0f || cfg[41]!=0x0f ||
        (cfg[116]!=0x1c && cfg[116]!=0x3c) || cfg[117]) return false;

    if (atcab_get_pubkey(ATTEST,pub)!=ATCA_SUCCESS || !read_record(record)) return false;
    empty=!memcmp(record,unused,32);
    if (empty && (!(cfg[88]&4) || !(cfg[89]&4))) return false;
    if (!empty && atcab_get_pubkey(CREDENTIAL,pub)!=ATCA_SUCCESS) return false;
    ready=true;
    return true;
}

bool chip_ready(void) { return ready; }
bool chip_empty(void) { return ready && empty; }

static bool binding(const uint8_t *app, const uint8_t *handle, const uint8_t *pub,
                    uint8_t *out)
{
    uint8_t data[32+HANDLE_BYTES+64];
    memcpy(data,app,32);
    memcpy(data+32,handle,HANDLE_BYTES);
    memcpy(data+32+HANDLE_BYTES,pub,64);
    return atcab_sha(sizeof data,data,out)==ATCA_SUCCESS;
}

bool chip_matches(const uint8_t *app, const uint8_t *handle)
{
    uint8_t pub[64], hash[32], stored[32];
    if (!ready || empty || !read_record(stored) || memcmp(record,stored,32) ||
        atcab_get_pubkey(CREDENTIAL,pub)!=ATCA_SUCCESS ||
        !binding(app,handle,pub,hash)) return false;
    uint8_t diff=0;
    for (unsigned i=0; i<32; i++) diff|=hash[i]^record[i];
    return !diff;
}

bool chip_generate(uint8_t *handle, uint8_t *pub)
{
    uint8_t temp[32];
    if (!chip_empty() || !read_record(temp) || memcmp(temp,unused,32) ||
        atcab_random(handle)!=ATCA_SUCCESS || atcab_random(temp)!=ATCA_SUCCESS)
        return false;
    memcpy(handle+32,temp,HANDLE_BYTES-32);
    return atcab_genkey(CREDENTIAL,pub)==ATCA_SUCCESS;
}

bool chip_commit(const uint8_t *app, const uint8_t *handle, const uint8_t *pub)
{
    uint8_t hash[32];
    if (!chip_empty() || !binding(app,handle,pub,hash) || !memcmp(hash,unused,32))
        return false;
    // A failed or interrupted write must never trigger an automatic retry.
    ready=false;
    empty=false;
    if (atcab_write_zone(ATCA_ZONE_DATA,RECORD,0,0,hash,32)!=ATCA_SUCCESS ||
        !read_record(record) || memcmp(hash,record,32)) return false;
    ready=true;
    return true;
}

bool chip_counter(uint32_t *count)
{
    return ready && !empty && atcab_counter_increment(COUNTER,count)==ATCA_SUCCESS;
}

static unsigned integer_der(uint8_t *out, const uint8_t *p)
{
    unsigned n=32;
    while (n>1 && !*p) { p++; n--; }
    unsigned pad=p[0]>>7;
    out[0]=2; out[1]=n+pad; out[2]=0;
    memcpy(out+2+pad,p,n);
    return 2+pad+n;
}

unsigned chip_sign(bool attest, const uint8_t *data, unsigned len, uint8_t *out)
{
    uint8_t digest[32], raw[64];
    if (!ready || (!attest && empty) ||
        atcab_sha(len,data,digest)!=ATCA_SUCCESS ||
        atcab_sign(attest?ATTEST:CREDENTIAL,digest,raw)!=ATCA_SUCCESS) return 0;
    unsigned a=integer_der(out+2,raw);
    unsigned b=integer_der(out+2+a,raw+32);
    out[0]=0x30; out[1]=a+b;
    return 2+a+b;
}

// Self-signed development attestation. X.509 v3 TBSCertificate through the
// uncompressed point tag. The last 64 bytes come from the actual chip.

static const uint8_t prefix[]={
    0x30,0x81,0xf3,0xa0,0x03,0x02,0x01,0x02,0x02,0x01,0x01,0x30,
    0x0a,0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x02,0x30,
    0x30,0x31,0x2e,0x30,0x2c,0x06,0x03,0x55,0x04,0x03,0x0c,0x25,
    0x42,0x69,0x74,0x65,0x56,0x61,0x75,0x6c,0x74,0x20,0x55,0x32,
    0x46,0x20,0x44,0x65,0x76,0x65,0x6c,0x6f,0x70,0x6d,0x65,0x6e,
    0x74,0x20,0x41,0x74,0x74,0x65,0x73,0x74,0x61,0x74,0x69,0x6f,
    0x6e,0x30,0x1e,0x17,0x0d,0x32,0x34,0x30,0x31,0x30,0x31,0x30,
    0x30,0x30,0x30,0x30,0x30,0x5a,0x17,0x0d,0x34,0x39,0x31,0x32,
    0x33,0x31,0x32,0x33,0x35,0x39,0x35,0x39,0x5a,0x30,0x30,0x31,
    0x2e,0x30,0x2c,0x06,0x03,0x55,0x04,0x03,0x0c,0x25,0x42,0x69,
    0x74,0x65,0x56,0x61,0x75,0x6c,0x74,0x20,0x55,0x32,0x46,0x20,
    0x44,0x65,0x76,0x65,0x6c,0x6f,0x70,0x6d,0x65,0x6e,0x74,0x20,
    0x41,0x74,0x74,0x65,0x73,0x74,0x61,0x74,0x69,0x6f,0x6e,0x30,
    0x59,0x30,0x13,0x06,0x07,0x2a,0x86,0x48,0xce,0x3d,0x02,0x01,
    0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x03,0x01,0x07,0x03,0x42,
    0x00,0x04,
};
static const uint8_t algorithm[]={
    0x30,0x0a,0x06,0x08,0x2a,0x86,0x48,0xce,0x3d,0x04,0x03,0x02,
};

unsigned chip_certificate(uint8_t *out)
{
    enum { TBS=sizeof prefix+64, PAYLOAD=TBS+sizeof algorithm+3 };
    _Static_assert(PAYLOAD>=256 && 4+PAYLOAD+SIG_MAX<=CERT_MAX,"certificate size");
    uint8_t *tbs=out+4;
    if (!chip_empty() || atcab_get_pubkey(ATTEST,tbs+sizeof prefix)!=ATCA_SUCCESS)
        return 0;
    memcpy(tbs,prefix,sizeof prefix);
    memcpy(tbs+TBS,algorithm,sizeof algorithm);
    unsigned sig=chip_sign(true,tbs,TBS,tbs+PAYLOAD);
    if (!sig) return 0;
    uint8_t *bits=tbs+TBS+sizeof algorithm;
    bits[0]=3; bits[1]=sig+1; bits[2]=0;
    unsigned size=PAYLOAD+sig;
    out[0]=0x30; out[1]=0x82; out[2]=size>>8; out[3]=size;
    return 4+size;
}
