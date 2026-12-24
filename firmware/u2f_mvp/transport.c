// BiteVault USB transport demo. CTAP 2.2 section 11.2.
// Single-credential demo. Local message limit 2048 bytes.
#include "transport.h"
#include "u2f.h"
#include <string.h>

enum { PING=0x81, MSG=0x83, INIT=0x86, WINK=0x88, ERROR=0xbf };
enum { BAD_CMD=1, BAD_LEN=3, BAD_SEQ=4, TIMEOUT=5, BUSY=6, BAD_CID=11 };
#define BROADCAST UINT32_MAX
#define CAPACITY 2048
static uint8_t data[CAPACITY];
static uint32_t current, last_ms, next_id, channels[8];
static unsigned channel_slot;
static uint16_t need, have;
static uint8_t command, seq, wink;
static struct {
    uint32_t cid;
    uint16_t size, sent;
    uint8_t cmd, seq, error;
} tx;

static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0]<<24) | ((uint32_t)p[1]<<16) |
           ((uint32_t)p[2]<<8) | p[3];
}
static void put32(uint8_t *p, uint32_t x) {
    p[0]=x>>24; p[1]=x>>16; p[2]=x>>8; p[3]=x;
}
void bv_reset(void) {
    current=0; tx.cmd=0; wink=0; channel_slot=0; next_id=1;
    memset(channels,0,sizeof channels);
}
static int known(uint32_t id) {
    for (unsigned i=0;i<8;i++) if (channels[i]==id) return 1;
    return 0;
}
static void reply(uint32_t id, uint8_t cmd, unsigned n) {
    tx.cid=id; tx.cmd=cmd; tx.size=n; tx.sent=0; tx.seq=0;
}
static void error(uint32_t id, uint8_t reason) {
    tx.error=reason;
    reply(id,ERROR,1);
}
int bv_pending(void) { return tx.cmd!=0; }
int bv_take_wink(void) { int flag=wink; wink=0; return flag; }

// The receiver and transmitter share one payload to fit in 10 KiB of RAM.
// While a reply is pending, the board holds further input on endpoint 1.
int bv_read(uint8_t *p) {
    if (!tx.cmd) return 0;
    memset(p,0,64);
    put32(p,tx.cid);
    unsigned offset=5;
    if (!tx.sent) {
        p[4]=tx.cmd; p[5]=tx.size>>8; p[6]=tx.size;
        offset=7;
    } else p[4]=tx.seq++;
    unsigned n=tx.size-tx.sent;
    if (n>64-offset) n=64-offset;
    if (tx.cmd==ERROR) p[7]=tx.error;
    else memcpy(p+offset,data+tx.sent,n);
    tx.sent+=n;
    if (tx.sent==tx.size) tx.cmd=0;
    return 1;
}

// Response callbacks used by the original firmware/src/u2f.c.
static unsigned announced, written;
static int failed, flushed;
void u2f_response_start(void) { announced=written=failed=flushed=0; }
void set_response_length(uint16_t n) {
    if (n>CAPACITY || n<2) failed=1;
    else announced=n;
}
void u2f_response_writeback(uint8_t *p, uint16_t n) {
    if (failed || flushed || written+n>announced) { failed=1; return; }
    memcpy(data+written,p,n);
    written+=n;
}
void u2f_response_flush(void) { flushed=1; }

static void version_message(uint32_t id) {
    // Support VERSION with no data, including extended Le and python-fido2 padding.
    uint16_t sw=0;
    if (need<4) sw=0x6700;
    else if (data[0]) sw=0x6e00;
    else if (data[1]!=U2F_VERSION) sw=0x6d00;
    else if (data[2] || data[3]) sw=0x6a80;
    else if (!(need==4 || need==5 || (need==7 && !data[4]) ||
             (need==9 && !data[4] && !data[5] && !data[6]))) sw=0x6700;
    if (sw) {
        data[0]=sw>>8; data[1]=sw;
        reply(id,MSG,2);
        return;
    }
    struct u2f_request_apdu req={0};
    req.ins=U2F_VERSION;
    u2f_request(&req);
    if (failed || !flushed || written!=announced || written<2) error(id,0x7f);
    else reply(id,MSG,written);
}
#include "backend.h"
static void message(uint32_t id) {
    if (need>=2 && data[1]==U2F_VERSION) {
        version_message(id);
        return;
    }
    u2f_response_start();
    uint16_t sw=bv_command(data,need);
    uint8_t status[2]={sw>>8,sw&255};
    if (sw!=0x9000) {
        u2f_response_start();
        set_response_length(2);
    }
    u2f_response_writeback(status,2);
    u2f_response_flush();
    if (failed || !flushed || written!=announced) error(id,0x7f);
    else reply(id,MSG,written);
}

static void dispatch(void) {
    uint32_t id=current;
    current=0;
    switch(command) {
    case INIT: {
        uint32_t assigned=id;
        if (id==BROADCAST) {
            do { assigned=next_id++; } while (!assigned || assigned==BROADCAST || known(assigned));
            channels[channel_slot++ % 8]=assigned;
        }
        // First 8 bytes already contain the host nonce.
        put32(data+8,assigned);
        data[12]=2; data[13]=0; data[14]=1; data[15]=0;
        data[16]=1; // WINK, no CBOR
        reply(id,INIT,17);
        break;
    }
    case PING: reply(id,PING,need); break;
    case WINK: wink=1; reply(id,WINK,0); break;
    case MSG: message(id); break;
    default: error(id,BAD_CMD);
    }
}
void bv_poll(uint32_t ms) {
    if (!tx.cmd && current && (uint32_t)(ms-last_ms)>=500) {
        error(current,TIMEOUT);
        current=0;
    }
}
void bv_receive(const uint8_t *p, uint32_t ms) {
    if (tx.cmd) return;
    uint32_t id=be32(p);
    uint8_t tag=p[4];
    if (!id || (id==BROADCAST ? tag!=INIT : !known(id))) {
        error(id,BAD_CID); return;
    }
    unsigned offset=5;
    if (tag&0x80) {
        if (current && (current!=id || tag!=INIT)) { error(id,BUSY); return; }
        current=0;
        need=((uint16_t)p[5]<<8)|p[6];
        if (need>CAPACITY || (tag==INIT && need!=8) || (tag==WINK && need)) {
            error(id,BAD_LEN); return;
        }
        if (tag!=INIT && tag!=WINK && tag!=PING && tag!=MSG) {
            error(id,BAD_CMD); return;
        }
        current=id; command=tag; have=0; seq=0; offset=7;
    } else {
        if (id!=current) return;
        if (tag!=seq++) { current=0; error(id,BAD_SEQ); return; }
    }
    unsigned n=need-have;
    if (n>64-offset) n=64-offset;
    memcpy(data+have,p+offset,n);
    have+=n; last_ms=ms;
    if (have==need) dispatch();
}
