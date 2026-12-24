/*
 * Copyright (c) 2016, Conor Patrick
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

 *
 * u2f.c
 * Adapted for BiteVault single-credential CTAP1.
 *
 * 		U2F spec: https://fidoalliance.org/specs/fido-u2f-v1.0-nfc-bt-amendment-20150514/fido-u2f-raw-message-formats.html
 *
 */

#include "u2f.h"
#include "backend.h"
#include <string.h>

enum { REGISTER=1, AUTHENTICATE=2, VERSION=3, SIGN=3, CHECK_ONLY=7 };
enum { OK=0x9000, BAD_LEN=0x6700, BAD_DATA=0x6a80, WAIT=0x6985,
       FULL=0x6a84, BAD_CLA=0x6e00, BAD_INS=0x6d00, DEVICE_ERROR=0x6f00 };

_Static_assert(67+HANDLE_BYTES+CERT_MAX+SIG_MAX+2 <= BV_MAX_REPLY, "registration size");

// Requests and replies share memory. Copy the fields before writing the reply.
static uint16_t enroll(uint32_t cid, uint8_t *buf, unsigned n, const uint8_t *body,
                       unsigned *length)
{
    if (!chip_empty()) return FULL;
    if (!bv_confirm(cid,buf,n)) return WAIT;
    uint8_t msg[130+HANDLE_BYTES];
    msg[0]=0;
    memcpy(msg+1,body+32,32); // application
    memcpy(msg+33,body,32);   // challenge
    uint8_t *handle=msg+65, *point=handle+HANDLE_BYTES;
    point[0]=4;

    unsigned cert=chip_certificate(buf+67+HANDLE_BYTES);
    if (!cert || !chip_generate(handle,point+1)) return DEVICE_ERROR;
    unsigned offset=67+HANDLE_BYTES+cert;
    unsigned sig=chip_sign(true,msg,sizeof msg,buf+offset);
    if (!sig || !chip_commit(msg+1,handle,point+1)) return DEVICE_ERROR;

    buf[0]=5;
    memcpy(buf+1,point,65);
    buf[66]=HANDLE_BYTES;
    memcpy(buf+67,handle,HANDLE_BYTES);
    *length=offset+sig;
    return OK;
}

static uint16_t authenticate(uint32_t cid, uint8_t *buf, unsigned n,
                             const uint8_t *body, unsigned *length)
{
    if (buf[2]!=SIGN && buf[2]!=CHECK_ONLY) return BAD_DATA;
    if (!chip_matches(body+32,body+65)) return BAD_DATA;
    if (buf[2]==CHECK_ONLY || !bv_confirm(cid,buf,n)) return WAIT;

    uint32_t count;
    if (!chip_counter(&count)) return DEVICE_ERROR;
    uint8_t msg[69];
    memcpy(msg,body+32,32);
    msg[32]=1; // physical presence
    msg[33]=count>>24; msg[34]=count>>16; msg[35]=count>>8; msg[36]=count;
    memcpy(msg+37,body,32);
    unsigned sig=chip_sign(false,msg,sizeof msg,buf+5);
    if (!sig) return DEVICE_ERROR;
    memcpy(buf,msg+32,5);
    *length=5+sig;
    return OK;
}

static uint16_t dispatch(uint32_t cid, uint8_t *p, unsigned n, unsigned *length)
{
    if (n<4) return BAD_LEN;
    if (p[0]) return BAD_CLA;
    if (p[3]) return BAD_DATA;
    if (p[1]==VERSION) {
        if (p[2]) return BAD_DATA;
        if (!(n==4 || n==5 || (n==7 && !p[4]) ||
              (n==9 && !p[4] && !p[5] && !p[6]))) return BAD_LEN;
        memcpy(p,"U2F_V2",6);
        *length=6;
        return OK;
    }
    if (p[1]!=REGISTER && p[1]!=AUTHENTICATE) return BAD_INS;
    if (n<5) return BAD_LEN;
    unsigned header=p[4]?5:7;
    if (n<header) return BAD_LEN;
    unsigned size=p[4]?p[4]:((unsigned)p[5]<<8)|p[6];
    if (n!=header+size && n!=header+size+(header==5?1:2)) return BAD_LEN;
    if (!chip_ready()) return DEVICE_ERROR;
    const uint8_t *body=p+header;
    if (p[1]==REGISTER) {
        if (size!=64) return BAD_LEN;
        if (p[2]!=0 && p[2]!=3) return BAD_DATA;
        return enroll(cid,p,n,body,length);
    }
    if (size<65 || size!=65u+body[64]) return BAD_LEN;
    if (body[64]!=HANDLE_BYTES) return BAD_DATA;
    return authenticate(cid,p,n,body,length);
}

unsigned bv_command(uint32_t cid, uint8_t *buf, unsigned n)
{
    unsigned length=0;
    uint16_t sw=dispatch(cid,buf,n,&length);
    if (sw!=WAIT || (buf[1]==AUTHENTICATE && buf[2]==CHECK_ONLY)) bv_cancel();
    if (sw!=OK) length=0;
    buf[length++]=sw>>8;
    buf[length++]=sw;
    return length;
}
