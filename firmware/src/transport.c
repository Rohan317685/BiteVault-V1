// CTAPHID on the two 64-byte interrupt endpoints.
#include "backend.h"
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
    bv_cancel();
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

_Static_assert(BV_MAX_REPLY<=CAPACITY,"USB reply capacity");

static void dispatch(void) {
    uint32_t id=current;
    current=0;
    switch(command) {
    case INIT: {
        bv_cancel();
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
    case MSG: reply(id,MSG,bv_command(id,data,need)); break;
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
