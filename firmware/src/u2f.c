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

static uint16_t u2f_version(void);

void u2f_request(struct u2f_request_apdu * req)
{
    uint16_t rcode;
    uint32_t len = ((req->LC3) | ((uint32_t)req->LC2 << 8) | ((uint32_t)req->LC1 << 16));

    u2f_response_start();

    if (req->cla != 0)
    {
    	set_response_length(2);
    	rcode = U2F_SW_CLASS_NOT_SUPPORTED;
    	goto end;
    }

    switch(req->ins)
    {

case U2F_VERSION:
        	if (len)
        	{
            	set_response_length(2);
            	rcode = U2F_SW_WRONG_LENGTH;
        	}
        	else
        	{
        		rcode = u2f_version();
        	}
        	break;

      default:
        	set_response_length(2);
        	rcode = U2F_SW_INS_NOT_SUPPORTED;
        	break;
    }

    end:
    u2f_response_writeback(
    (uint8_t[]){rcode >> 8, rcode & 0xff}, 2
);
    u2f_response_flush();
}
static uint16_t u2f_version(void)
{
	uint8_t version[] = "U2F_V2";
	set_response_length(2 + sizeof(version)-1);
	u2f_response_writeback(version, sizeof(version)-1);
	return U2F_SW_NO_ERROR;
}
