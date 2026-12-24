# BiteVault V1 firmware

One U2F (CTAP1) credential on a CH32V203G6U6 with an ATECC608A. The USB transport supports INIT, PING, WINK and MSG. MSG supports VERSION, REGISTER, check-only and button-confirmed AUTHENTICATE. There is no CTAP2 or passkey support.

**Development hardware only.** A successful build does not validate electrical timing, USB enumeration or real signatures. Keep a separate way to access any test account. The attestation certificate is self-signed with the device's own slot 0 key. It establishes no manufacturer trust. The USB IDs 1209:0001 and serial 0001 are for bench testing.

## Build

From the repository root with the RISC-V bare-metal GCC toolchain, binutils, Make and newlib headers installed, run

```sh
git submodule update --init -- firmware/ch32fun firmware/cryptoauthlib
make -C firmware clean
make -C firmware build
```

The output is `firmware/bitevault.bin`. Building leaves the board alone. To program a connected development board with a compatible ch32fun programmer, check the 3.3 V, ground, SWDIO and SWCLK connections first. Run `make -C firmware flash` only when ready to replace the MCU firmware. Programming the MCU leaves U4's provisioning and credential intact.

## Board checks

| Function | Connection |
| --- | --- |
| USB full speed | PA11 D− and PA12 D+ |
| SW1 | PA0 with pull-up, switch to ground |
| D1 | PA1, active low |
| U4 | PB6 SCL, PB7 SDA, external 4.7 kΩ pull-ups, 7-bit address 0x60 |

The build uses the internal 8 MHz oscillator and a 96 MHz PLL. Check USB clock accuracy on the board. Before manufacture, check Y1 against the exact part drawing. The production netlist connects pads 1 and 4 to the oscillator and grounds 2 and 3. The [listed C70571](https://www.lcsc.com/product-detail/C70571.html) appears to use the [YXC diagonal 1 and 3 pattern](https://www.yxc.hk/uploadfiles/2025/07/YXC-YSX321SL.pdf). Resolve the mismatch before fitting it.

## Preparing the secure element

A blank ATECC608A needs separate provisioning. Ask the supplier or use a Microchip provisioning fixture to prepare a dedicated development chip with the following profile. Read back and review the complete configuration against the exact chip revision before locking. Zone locks are permanent. The firmware contains no provisioning or lock command.

| Resource | Required profile |
| --- | --- |
| U4 | ATECC608A with I²C enabled, address byte 0xC0, locked configuration and data zones |
| Slot 0 | Existing on-chip P-256 attestation key. Allow public key retrieval and external signing. Reserve exclusively for attestation. |
| Slot 2 | Dedicated expendable credential slot with GenKey, public key retrieval and external signing enabled. Leave individually unlocked for enrollment. |
| Both private slots | The profile accepts SlotConfig 0x2087 and KeyConfig 0x0013 or 0x0033. No authorization key or limited use. |
| Slot 10 | Public writable data. SlotConfig 0x0F0F, KeyConfig 0x001C or 0x003C. Leave individually unlocked. |
| Counter 0 | Dedicated hardware counter with increments available |

These values describe individual fields, not a full configuration image. Keep the default SHA, random, nonce and signing functions available. After provisioning, slot 0 must hold a valid private key. On a fresh dedicated chip only, initialize slot 10 block 0 with the 18 ASCII bytes `BiteVault-v1:empty` followed by 14 zero bytes. That marker authorizes replacing slot 2 on the next confirmed enrollment. **Never restore the marker on an enrolled device.**

Registration stores a read-back-verified SHA-256 digest of the application parameter, random 44-byte handle and public key in place of the marker. Signing checks the binding and increments counter 0. The only credential can be stranded if power or USB fails after the write and before the host saves its response. There is no automatic reset or recovery. Physical access to I²C or the debug port is outside this prototype's security model.

## Check an assembled board

Install Debian's `python3-fido2` and allow your user access to the device's hidraw node. Run from the repository root.

```sh
python3 firmware/tests/device.py probe
```

The probe checks VERSION, a fragmented PING and WINK. It leaves the credential alone and can succeed with an unprovisioned U4. A short flash every two seconds indicates a chip or provisioning fault. A regular rapid blink during enrollment or signing requests a press. Release SW1 first, then press for about half a second. Each approval applies to one identical request on the same channel within ten seconds.

**Only on a dedicated test unit**, the following uses the only credential for a local test. Keep the resulting `firmware/tests/device.json` file. It contains the handle, public key and last seen counter.

```sh
python3 firmware/tests/device.py enroll-test
python3 firmware/tests/device.py sign
```

Unplug, reconnect and run the sign command again. Check that the counter increases across power cycles. The tool verifies both signatures and checks that a different application is rejected. Status 0x6985 means waiting for a press or a recognized check-only request, 0x6A80 means invalid data or unrecognized credential, 0x6A84 means occupied and 0x6F00 signals a chip failure. Inspect provisioning and wiring before retrying.

The U2F handler is adapted from Conor Patrick's U2F Zero. Its notice is preserved in the source. The Makefile uses the pinned ch32fun and Microchip CryptoAuthLib submodules.
