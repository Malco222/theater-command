#!/usr/bin/env python3
"""One of the game's models as plain triangles for fxpreview (FX_MODEL):

    python3 model.py Lancaster.glb lancaster.tri [names of parts or paints to leave out, e.g. blur]

In the .glb x is forward, y up and z right; each triangle out is 15 float32: three corners (forward, right, up; metres), the
way it faces and its paint, linear.
"""
import json
import struct
import sys

import numpy as np

KINDS = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDE = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def main():
    data = open(sys.argv[1], "rb").read()
    long_ = struct.unpack("<I", data[12:16])[0]
    told, body = json.loads(data[20:20 + long_]), data[28 + long_:]
    leave = sys.argv[3:]

    def read(which):
        a = told["accessors"][which]
        view, kind, wide = told["bufferViews"][a["bufferView"]], np.dtype(KINDS[a["componentType"]]), WIDE[a["type"]]
        size = kind.itemsize * wide
        raw = np.frombuffer(body, np.uint8, offset=view.get("byteOffset", 0) + a.get("byteOffset", 0))
        rows = np.lib.stride_tricks.as_strided(raw, (a["count"], size), (view.get("byteStride", 0) or size, 1)).copy()
        out = rows.view(kind).reshape(-1, wide).astype(np.float64)
        return out / np.iinfo(kind).max if a.get("normalized") else out

    faces = []
    for node in told["nodes"]:
        if "mesh" not in node or any(name in node.get("name", "") for name in leave):
            continue
        for part in told["meshes"][node["mesh"]]["primitives"]:
            paint = told["materials"][part["material"]]
            if any(name in paint.get("name", "") for name in leave):
                continue
            has, order = part["attributes"], read(part["indices"]).astype(int).ravel()
            colour = np.array(paint.get("pbrMetallicRoughness", {}).get("baseColorFactor", [.2, .2, .2, 1])[:3])
            colour = read(has["COLOR_0"])[:, :3] * colour if "COLOR_0" in has else np.tile(colour, (len(read(has["POSITION"])), 1))
            turned = lambda v: v[order][:, [0, 2, 1]]
            faces.append(np.concatenate([turned(read(has["POSITION"])).reshape(-1, 9), turned(read(has["NORMAL"])).reshape(-1, 3, 3).mean(1),
                                         colour[order].reshape(-1, 3, 3).mean(1)], 1))
    np.concatenate(faces).astype(np.float32).tofile(sys.argv[2])
    print(f"{sys.argv[2]}: {sum(map(len, faces))} triangles")


if __name__ == "__main__":
    main()
