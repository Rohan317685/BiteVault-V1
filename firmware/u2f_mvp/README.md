# BiteVault one-credential prototype

Run python3 check.py here to test on a desktop or Raspberry Pi with cc and Python cryptography.
The test runs the C transport and port of U2F Zero over 64-byte packets.
It simulates five CryptoAuthLib calls with temporary P-256 keys and a self-signed test certificate.
It also simulates presses, storage and a counter. Nothing survives the test process.

The separate usb_mvp firmware stays unchanged. For hardware, exclude mock.c and mock.h.
Build chip.c against configured CryptoAuthLib with a CH32 I2C port and real board_slots.h.
Define BV_CRED, BV_ATTEST and BV_COUNTER for a verified slot policy. Implement platform.h
with durable credential metadata, fail closed on read errors, and prevent overwriting an
occupied key. Provide the matching DER attestation certificate and fresh, request-bound
SW1 confirmation through the callbacks in ../src/u2f.h. Review failure recovery before
provisioning any chip. Test after power cycling. No production use.
