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
 * 		Cross platform implementation of U2F.  See API docs in u2f.h.
 *
 * 		U2F spec: https://fidoalliance.org/specs/fido-u2f-v1.0-nfc-bt-amendment-20150514/fido-u2f-raw-message-formats.html
 *
 */

#include "u2f.h"
#include <string.h>
#include <stddef.h>
#include "backend.h"

static uint8_t digest[32], message_bytes[192];
static unsigned used;
static int hash_error;
void u2f_sha256_start(void) { used=0; hash_error=0; }
void u2f_sha256_update(uint8_t *p,uint8_t n) {
    if (used+n>sizeof message_bytes) { hash_error=1; return; }
    memcpy(message_bytes+used,p,n);
    used+=n;
}
void u2f_sha256_finish(void) {
    if (!hash_error) hash_error = bv_hash(message_bytes,used,digest)!=0;
}
int8_t u2f_ecdsa_sign(uint8_t *out,uint8_t *handle,uint8_t *app) {
    (void)app;
    if (hash_error) return -1;
    return bv_sign(handle==NULL,digest,out) ? -1 : 0;
}

// Encode the secure element's fixed-width P-256 signature as canonical DER.
static unsigned integer_der(uint8_t *out, const uint8_t *p) {
    unsigned n=32;
    while (n>1 && !*p) { p++; n--; }
    unsigned pad=p[0]>>7;
    out[0]=2; out[1]=n+pad; out[2]=0;
    memcpy(out+2+pad,p,n);
    return 2+pad+n;
}
static uint8_t der[72];
static unsigned get_signature_length(uint8_t *raw) {
    unsigned a=integer_der(der+2,raw);
    unsigned b=integer_der(der+2+a,raw+32);
    der[0]=0x30; der[1]=a+b;
    return 2+a+b;
}
static void dump_signature_der(uint8_t *raw) {
    unsigned n=get_signature_length(raw);
    u2f_response_writeback(der,n);
}
static uint16_t u2f_authenticate(struct u2f_authenticate_request * req, uint8_t control)
{

	uint8_t signature[64];
    uint8_t up = 1;
	uint32_t count;

	if (control == U2F_AUTHENTICATE_CHECK)
	{
		set_response_length(2);
		if (u2f_appid_eq(req->kh, req->app) == 0)
		{
			return U2F_SW_CONDITIONS_NOT_SATISFIED;
		}
		else
		{
			return 0x6a80;
		}
	}
	if 	(
			control != U2F_AUTHENTICATE_SIGN ||
			req->khl != U2F_KEY_HANDLE_SIZE  ||
			u2f_appid_eq(req->kh, req->app) != 0 ||		// Order of checks is important
			u2f_load_key(req->kh, req->app) != 0

		)
	{
		set_response_length(2);
		return U2F_SW_WRONG_PAYLOAD;
	}



	if (u2f_get_user_feedback())
	{
		set_response_length(2);
		return U2F_SW_CONDITIONS_NOT_SATISFIED;
	}

	if (bv_increment(&count)) return 0x6f00;
    uint8_t be[4]={count>>24,count>>16,count>>8,count};

    u2f_sha256_start();
    u2f_sha256_update(req->app,32);
    u2f_sha256_update(&up,1);
    u2f_sha256_update(be,4);
    u2f_sha256_update(req->chal,32);

    u2f_sha256_finish();

    if (u2f_ecdsa_sign(signature, req->kh, req->app) == -1)
	{
    	return 0x6f00;
	}

    set_response_length(7 + get_signature_length(signature));

    u2f_response_writeback(&up,1);
    u2f_response_writeback(be,4);
    dump_signature_der(signature);

	return U2F_SW_NO_ERROR;
}

static uint16_t u2f_register(struct u2f_register_request * req)
{
    uint8_t i[] = {0x0,U2F_EC_FMT_UNCOMPRESSED};

    uint8_t key_handle[U2F_KEY_HANDLE_SIZE];
    uint8_t pubkey[64], signature[64];


    if (!u2f_get_attestation_cert() || !u2f_attestation_cert_size() || u2f_attestation_cert_size()>1600) return 0x6f00;

    if (u2f_get_user_feedback())
    {
    	set_response_length(2);
        return U2F_SW_CONDITIONS_NOT_SATISFIED;
    }

    if ( u2f_new_keypair(key_handle, req->app, pubkey) == -1)
    {
    	set_response_length(2);
    	return U2F_SW_INSUFFICIENT_MEMORY;
    }

    u2f_sha256_start();
    u2f_sha256_update(i,1);
    u2f_sha256_update(req->app,32);

    u2f_sha256_update(req->chal,32);

    u2f_sha256_update(key_handle,U2F_KEY_HANDLE_SIZE);
    u2f_sha256_update(i+1,1);
    u2f_sha256_update(pubkey,64);
    u2f_sha256_finish();
    
    if (u2f_ecdsa_sign(signature, U2F_ATTESTATION_HANDLE, req->app) == -1)
	{
    	return 0x6a80;
	}

    set_response_length(69 + get_signature_length(signature) + U2F_KEY_HANDLE_SIZE + u2f_attestation_cert_size());
    i[0] = 0x5;
    u2f_response_writeback(i,2);
    u2f_response_writeback(pubkey,64);
    i[0] = U2F_KEY_HANDLE_SIZE;
    u2f_response_writeback(i,1);
    u2f_response_writeback(key_handle,U2F_KEY_HANDLE_SIZE);

    u2f_response_writeback(u2f_get_attestation_cert(),u2f_attestation_cert_size());

    dump_signature_der(signature);


    return U2F_SW_NO_ERROR;
}

uint16_t bv_command(uint8_t *p,uint16_t n) {
    if (n<4) return 0x6700;
    if (p[0]) return 0x6e00;
    if (p[3]) return 0x6a80;
    if (p[1]!=U2F_REGISTER && p[1]!=U2F_AUTHENTICATE) return 0x6d00;
    if (n<5) return 0x6700;
    unsigned header=p[4]?5:7;
    if (n<header) return 0x6700;
    unsigned size=p[4]?p[4]:((unsigned)p[5]<<8)|p[6];
    if (n!=header+size && n!=header+size+(header==5?1:2)) return 0x6700;
    if (p[1]==U2F_REGISTER) {
        struct u2f_register_request req;
        if (size!=sizeof req) return 0x6700;
        if (p[2]!=0 && p[2]!=3) return 0x6a80;
        memcpy(&req,p+header,size);
        return u2f_register(&req);
    }
    struct u2f_authenticate_request req;
    if (size<65 || size!=65u+p[header+64]) return 0x6700;
    if (size!=sizeof req) return 0x6a80;
    memcpy(&req,p+header,size);
    return u2f_authenticate(&req,p[2]);
}
