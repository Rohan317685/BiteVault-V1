"""Exercise an attached BiteVault. Only enroll-test writes a new credential."""
import argparse
import hashlib
import json
import secrets
import time
from pathlib import Path

from fido2.ctap1 import ApduError, Ctap1
from fido2.hid import list_descriptors, open_device

APP = hashlib.sha256(b"https://bitevault.invalid").digest()
FILE = Path(__file__).with_name("device.json")


def with_press(command):
    print("Wait for the flashing LED, then press and release SW1.")
    deadline = time.monotonic() + 25
    while time.monotonic() < deadline:
        try:
            return command()
        except ApduError as exc:
            if exc.code != 0x6985:
                raise
            time.sleep(0.12)
    raise SystemExit("No confirmed press within 25 seconds.")


def expect_status(command, code):
    try:
        command()
    except ApduError as exc:
        if exc.code == code:
            return
        raise
    raise SystemExit("Unexpected signature during a check-only request.")


def run(dev, mode):
    key = Ctap1(dev)
    probe = secrets.token_bytes(280)
    if key.get_version() != "U2F_V2" or dev.ping(probe) != probe:
        raise SystemExit("USB transport check failed.")
    print("USB version and multi-packet echo passed.")
    if mode == "probe":
        dev.wink()
        return

    challenge = secrets.token_bytes(32)
    if mode == "enroll-test":
        if FILE.exists():
            raise SystemExit("A test registration already exists. Use sign.")
        print("This uses the only credential slot for a local test.")
        if input("Type ENROLL to continue > ") != "ENROLL":
            return
        reg = with_press(lambda: key.register(challenge, APP))
        reg.verify(APP, challenge)
        with FILE.open("x") as out:
            json.dump({"key": reg.public_key.hex(), "handle": reg.key_handle.hex(),
                       "counter": 0}, out)
        print("Registration verified. Keep device.json and run sign.")
        return

    saved = json.loads(FILE.read_text())
    handle = bytes.fromhex(saved["handle"])
    wrong_app = bytes([APP[0] ^ 1]) + APP[1:]
    expect_status(lambda: key.authenticate(challenge, wrong_app, handle, True), 0x6A80)
    expect_status(lambda: key.authenticate(challenge, APP, handle, True), 0x6985)
    result = with_press(lambda: key.authenticate(challenge, APP, handle))
    result.verify(APP, challenge, bytes.fromhex(saved["key"]))
    if result.user_presence != 1 or result.counter <= saved["counter"]:
        raise SystemExit("Presence or monotonic counter check failed.")
    saved["counter"] = result.counter
    tmp = FILE.with_suffix(".tmp")
    tmp.write_text(json.dumps(saved))
    tmp.replace(FILE)
    print("Signature, application binding and presence verified. Counter", result.counter)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=["probe", "enroll-test", "sign"], default="probe", nargs="?")
    args = parser.parse_args()
    matches = [d for d in list_descriptors()
               if (d.vid, d.pid) == (0x1209, 0x0001)
               and d.product_name in ("BiteVault", "Rohan BiteVault")]
    if len(matches) != 1:
        raise SystemExit("Connect exactly one BiteVault and check hidraw permissions.")
    device = open_device(matches[0].path)
    try:
        run(device, args.mode)
    except ApduError as error:
        raise SystemExit(f"Device returned 0x{error.code:04x}. See firmware/README.md.")
    finally:
        device.close()
