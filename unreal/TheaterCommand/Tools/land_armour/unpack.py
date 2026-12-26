#!/usr/bin/env python3
"""The far sheets (Content/Models/Battle/Skin/<Name>.far, far.py; the row "farworn") unpacked for the cloud's test and
painter, which have no zlib: <Name>.far.raw. The game unpacks them itself (Battle/LandArmourInk, FarSkinOf).
Usage: unpack.py FOLDER [Name ...]"""
import os
import struct
import sys
import zlib

SKIN = os.environ.get("TC_OUT", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content", "Models", "Battle", "Skin"))


def main():
    to, names = sys.argv[1], sys.argv[2:] or sorted(f[:-4] for f in os.listdir(SKIN) if f.endswith(".far"))
    os.makedirs(to, exist_ok=True)
    for name in names:
        path = os.path.join(SKIN, name + ".far")
        if not os.path.exists(path):
            continue  # (the test says so)
        with open(path, "rb") as f:
            data = f.read()
        body = zlib.decompress(data[12:])
        if data[:8] != b"TCFAR1\0\0" or struct.unpack("<I", data[8:12])[0] != len(body):
            raise SystemExit(f"{path} is not a far sheet")
        with open(os.path.join(to, name + ".far.raw"), "wb") as f:
            f.write(body)


if __name__ == "__main__":
    main()
