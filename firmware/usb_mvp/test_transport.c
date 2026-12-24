// Run on the Pi with the regular C compiler, without a board.
#include "transport.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned char p[64],r[64];
static void begin(unsigned id,unsigned cmd,unsigned n) {
    memset(p,0,sizeof p);
    p[0]=id>>24; p[1]=id>>16; p[2]=id>>8; p[3]=id;
    p[4]=cmd; p[5]=n>>8; p[6]=n;
}
static void answer(unsigned cmd,unsigned size) {
    assert(bv_read(r));
    assert(!memcmp(p,r,4) && r[4]==cmd && r[5]==size/256 && r[6]==size%256);
}
static unsigned alloc(void) {
    begin(0xffffffff,0x86,8);
    memcpy(p+7,"BiteTest",8);
    bv_receive(p,0);
    answer(0x86,17);
    assert(!memcmp(r+7,p+7,8) && r[19]==2 && r[23]==1);
    unsigned id=((unsigned)r[15]<<24)|(r[16]<<16)|(r[17]<<8)|r[18];
    assert(id && id!=0xffffffff);
    return id;
}
static void ping(unsigned id,unsigned n) {
    begin(id,0x81,n);
    for (unsigned i=0;i<57;i++) p[7+i]=(unsigned char)(i+5);
    bv_receive(p,0);
    for (unsigned pos=57,seq=0;pos<n;pos+=59,seq++) {
        assert(!bv_pending());
        p[4]=seq;
        for (unsigned i=0;i<59;i++) p[i+5]=(unsigned char)(pos+i+5);
        bv_receive(p,seq);
    }
    answer(0x81,n);
    unsigned pos=0,seq=0;
    do {
        if (pos) { assert(bv_read(r)); assert(!memcmp(p,r,4) && r[4]==seq++); }
        for (unsigned i=pos?5:7;i<64;i++) {
            if (pos<n) { assert(r[i]==(unsigned char)(pos+5)); pos++; }
            else assert(!r[i]);
        }
    } while (pos<n);
    assert(!bv_pending());
}
int main(void) {
    bv_reset();
    unsigned id=alloc(), other=alloc();
    assert(id!=other);
    puts("PASS  INIT nonce and channel allocation");
    unsigned sizes[]={0,1,57,58,116,117,1024,7609};
    for (unsigned i=0;i<sizeof sizes/sizeof sizes[0];i++) ping(id,sizes[i]);
    puts("PASS  PING including empty, fragmented and maximum size");
    begin(id,0x88,0); bv_receive(p,0); answer(0x88,0);
    assert(bv_take_wink() && !bv_take_wink());
    puts("PASS  WINK event");
    begin(id,0x83,9); p[8]=3; bv_receive(p,0); answer(0x83,8);
    assert(!memcmp(r+7,"U2F_V2\x90\x00",8));
    begin(id,0x83,4); p[8]=1; bv_receive(p,0); answer(0x83,2);
    assert(r[7]==0x6d && !r[8]);
    puts("PASS  U2F_VERSION and rejection of unsupported registration");
    begin(id,0x81,58); bv_receive(p,0);
    begin(other,0x88,0); bv_receive(p,1); answer(0xbf,1); assert(r[7]==6);
    begin(id,1,0); bv_receive(p,2); answer(0xbf,1); assert(r[7]==4);
    begin(id,0x81,58); bv_receive(p,0xffffff00U);
    bv_poll(243); assert(!bv_pending()); bv_poll(244); answer(0xbf,1); assert(r[7]==5);
    begin(0,0x81,1); bv_receive(p,0); answer(0xbf,1); assert(r[7]==11);
    begin(id,0x81,7610); bv_receive(p,0); answer(0xbf,1); assert(r[7]==3);
    begin(id,0x90,0); bv_receive(p,0); answer(0xbf,1); assert(r[7]==1);
    puts("PASS  busy channel, sequence, timeout, invalid channel, length and command");
}
