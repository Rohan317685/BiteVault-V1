# BiteVault USB prototype

This separate CH32V203G6U6 build uses the existing ../src/u2f.c and ../ch32fun.
Run make build in this directory to create bitevault.bin. The parent Makefile
still builds the previous firmware. No tests are linked into the board image.

Run the desktop tests from this directory with

    cc -std=c11 -I../src transport.c ../src/u2f.c test_transport.c -o /tmp/bv_test_local_$$ && /tmp/bv_test_local_$$

The prototype supports CTAPHID INIT, PING, WINK and MSG for U2F_VERSION.
Interrupt EP1 uses 64-byte reports. Up to eight recent channel IDs are tracked.
It has no CTAP2, registration, credential storage, signing or secure element access.
Unsupported commands return errors. No claim of FIDO compliance is made.

D1 on PA1 is active low. A WINK request flashes D1 for about 1.2 seconds.
SW1 on PA0 lights D1 when pressed to test wiring only. Verify these pins, the
internal clock accuracy and USB enumeration on your board. The 7609-byte
message buffer leaves limited RAM for new features. Check stack use before
adding cryptography. The shared 1209:0001 USB ID is for private testing only.
Replace it and provide unique serial numbers before manufacturing or distribution.
