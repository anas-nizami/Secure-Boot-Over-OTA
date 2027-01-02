#!/usr/bin/env python3
"""
upload_image.py - send a signed firmware image to the STM32 bootloader over UART.

Frame format (little-endian; mirrors bootloader/inc/update_transport.h):

    START   'S'  total_len[4]
    DATA    'D'  index[2]  len[1]  payload
    DONE    'E'

    ACK     'A'
    NAK     'N'  reason[1]

Strictly request-response: one frame in flight, always wait for its ACK.
There is no flow control on the link, and the device stops reading the UART
while it programs flash, so streaming ahead drops bytes as overruns.

Usage:
    python3 tools/upload_image.py --port /dev/ttyUSB0 --image app_green_signed.bin
"""

import argparse
import struct
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("pyserial is not installed:  pip install pyserial")


# Mirrors transport_status in bootloader/inc/update_transport.h.
# If that enum changes, this changes with it.
TRANSPORT_STATUS = {
    0:  "OK",
    1:  "NO_UPDATE",
    2:  "TIMEOUT",
    3:  "UART_ERROR",
    4:  "BAD_FRAME",
    5:  "UNEXPECTED_FRAME",
    6:  "BAD_PAYLOAD_LEN",
    7:  "INDEX_GAP",
    8:  "IMAGE_TOO_LARGE",
    9:  "SENDER_OVERRUN",
    10: "SENDER_INCOMPLETE",
    11: "VERIFY_FAILED",
    12: "FLASH_ERROR",
    13: "ENGINE_ERROR",
}

HINTS = {
    "VERIFY_FAILED":
        "the image arrived intact and was rejected - wrong signing key,\n"
        "       wrong slot link address, or version below the rollback floor",
    "SENDER_OVERRUN":
        "sent more bytes than the declared total - uploader bug, not the device",
    "SENDER_INCOMPLETE":
        "sent fewer bytes than the declared total - uploader bug, not the device",
    "IMAGE_TOO_LARGE":
        "declared length is outside the slot bounds",
    "INDEX_GAP":
        "a frame was lost; the device detects this but does not recover from it",
    "UNEXPECTED_FRAME":
        "a valid frame arrived in the wrong state - usually a stale byte in the\n"
        "       device's receive path from a previous attempt; reset and retry",
}

# engine_begin() erases a 128 KB sector before the START is acknowledged.
START_ACK_TIMEOUT = 8.0
DATA_ACK_TIMEOUT = 1.0
# engine_finish() hashes the whole image, runs an ECDSA verify, then switches
# the boot pointer - all before the final ACK.
FINISH_ACK_TIMEOUT = 15.0


def put_start(total_len):
    return b"S" + struct.pack("<I", total_len)


def put_data(index, payload):
    return b"D" + struct.pack("<H", index) + bytes([len(payload)]) + payload


def put_done():
    return b"E"


def read_reply(port, timeout):
    """Return ('A', None), ('N', reason), ('?', byte) or (None, None) on timeout."""
    port.timeout = timeout
    b = port.read(1)
    if not b:
        return None, None
    if b == b"A":
        return "A", None
    if b == b"N":
        r = port.read(1)
        return "N", (r[0] if r else None)
    return "?", b[0]


def report_nak(reason):
    name = TRANSPORT_STATUS.get(reason, "UNKNOWN")
    print("\nNAK: %s (reason byte %s)" % (name, reason))
    if name in HINTS:
        print("     %s" % HINTS[name])


def report_junk(byte_val):
    print("\nUnexpected byte 0x%02X - expected 'A' (0x41) or 'N' (0x4E)." % byte_val)
    print("     Check the baud rate and that nothing else is writing to this port.")


def main():
    ap = argparse.ArgumentParser(
        description="Send a signed firmware image to the STM32 bootloader over UART."
    )
    ap.add_argument("--port", required=True, help="serial device, e.g. /dev/ttyUSB0 or COM3")
    ap.add_argument("--image", required=True, help="signed image file (header + body)")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--payload", type=int, default=60,
                    help="payload bytes per DATA frame (must match TRANSPORT_MAX_PAYLOAD)")
    ap.add_argument("--verbose", action="store_true",
                    help="dump the first few frames as hex")
    ap.add_argument("--yes", action="store_true",
                    help="skip the reset prompt and send START immediately")
    args = ap.parse_args()

    if not 1 <= args.payload <= 60:
        sys.exit("--payload must be between 1 and 60")

    with open(args.image, "rb") as f:
        image = f.read()

    total = len(image)
    if total == 0:
        sys.exit("image file is empty")

    frames = (total + args.payload - 1) // args.payload
    print("%s: %d bytes, %d frames of %d" % (args.image, total, frames, args.payload))

    port = serial.Serial(args.port, args.baud, timeout=1)
    port.reset_input_buffer()
    port.reset_output_buffer()

    # --- handshake -------------------------------------------------------
    #
    # The device listens for TRANSPORT_HANDSHAKE_MS (1.5 s) after reset and no
    # longer. Exactly ONE START is sent: a retry loop would queue a second
    # START behind the first, which the device reads while already in
    # RECEIVING and rejects as UNEXPECTED_FRAME.
    #
    if not args.yes:
        try:
            input("Press the reset button on the board, then press Enter here... ")
        except (EOFError, KeyboardInterrupt):
            return 1

    port.reset_input_buffer()
    port.write(put_start(total))
    port.flush()

    if args.verbose:
        print("  tx %s" % put_start(total).hex())

    kind, reason = read_reply(port, START_ACK_TIMEOUT)
    if kind == "N":
        report_nak(reason)
        return 1
    if kind == "?":
        report_junk(reason)
        return 1
    if kind is None:
        print("\nNo response to START within %.0f s." % START_ACK_TIMEOUT)
        print("     The device only listens for about 1.5 s after reset - press reset,")
        print("     then Enter, without a long pause between them.")
        return 1

    print("START acknowledged (slot erased)")
    t_start = time.time()

    # --- body ------------------------------------------------------------
    for index in range(frames):
        chunk = image[index * args.payload:(index + 1) * args.payload]
        frame = put_data(index, chunk)

        if args.verbose and index < 3:
            print("  tx %s" % frame.hex())

        port.write(frame)
        port.flush()

        kind, reason = read_reply(port, DATA_ACK_TIMEOUT)
        if kind == "N":
            print("\n(failed on frame %d of %d)" % (index, frames))
            report_nak(reason)
            return 1
        if kind == "?":
            report_junk(reason)
            return 1
        if kind is None:
            print("\nNo ACK for frame %d of %d within %.1f s."
                  % (index, frames, DATA_ACK_TIMEOUT))
            return 1

        if index % 10 == 0 or index == frames - 1:
            print("\r  frame %d/%d" % (index + 1, frames), end="", flush=True)

    print()

    # --- commit ----------------------------------------------------------
    print("sending DONE - device is hashing and verifying")
    port.write(put_done())
    port.flush()

    kind, reason = read_reply(port, FINISH_ACK_TIMEOUT)
    if kind == "A":
        print("committed in %.1f s - boot pointer switched" % (time.time() - t_start))
        return 0
    if kind == "N":
        report_nak(reason)
        return 1
    if kind == "?":
        report_junk(reason)
        return 1

    print("\nNo response to DONE within %.0f s." % FINISH_ACK_TIMEOUT)
    return 1


if __name__ == "__main__":
    sys.exit(main())