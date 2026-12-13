#!/usr/bin/env python3
"""Convert a flash-addressed RP2040 .bin file to a standard 256-byte UF2."""

import argparse
import struct
from pathlib import Path

FLASH_BASE = 0x10000000
FAMILY_RP2040 = 0xE48BFF56
PAYLOAD_SIZE = 256
BLOCK_SIZE = 512


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    data = args.input.read_bytes()
    if not data:
        raise ValueError("input binary is empty")
    blocks = (len(data) + PAYLOAD_SIZE - 1) // PAYLOAD_SIZE
    with args.output.open("wb") as output:
        for number in range(blocks):
            block = bytearray(BLOCK_SIZE)
            struct.pack_into(
                "<IIIIIIII", block, 0,
                0x0A324655, 0x9E5D5157, 0x00002000,
                FLASH_BASE + number * PAYLOAD_SIZE,
                PAYLOAD_SIZE, number, blocks, FAMILY_RP2040,
            )
            payload = data[number * PAYLOAD_SIZE:(number + 1) * PAYLOAD_SIZE]
            block[32:32 + len(payload)] = payload
            block[32 + len(payload):32 + PAYLOAD_SIZE] = b"\xff" * (PAYLOAD_SIZE - len(payload))
            struct.pack_into("<I", block, 508, 0x0AB16F30)
            output.write(block)


if __name__ == "__main__":
    main()
