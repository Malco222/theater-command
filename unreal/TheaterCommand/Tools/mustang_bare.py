"""The silver Mustang's file (the Battle rules card's "Silver Mustang", row flyMustangMetal; Brian, 27 November 2026:
"thats white. it should be shiny silver", "metalic"), Content/Models/MustangBare.json, made from the bare-metal file the
art director passed on 27 November (battle-models air-bar-1126 issue-13 Mustang-b.json, as pass 2 brought it in byte for
byte: `git show p2/ce:unreal/TheaterCommand/Content/Models/MustangBare.json`).

    python3 mustang_bare.py <issue-13 file> Content/Models/MustangBare.json
    /home/user/blender-env/venv/bin/python plane_shade.py Content/Models/MustangBare.json     (then: her corner shade)

Her issue-13 file carries her finish a point, `gloss` (roughness x 100) and `metal` (x 100) beside her paints, and a
`shade` of its own: the finish tool's contact shading (an ambient occlusion, 0.12 + 0.88 ao) times each fuselage panel's
tone (0.95 to 1.00), which pass 2 multiplied into her colour. Today every aircraft file's `shade` is the corner shadow
Tools/plane_shade.py bakes, which the miniatures lay on the paint with the row flyPlaneShade on. Two occlusions on one
skin would darken her corners twice, so this tool:

1. takes her old `shade` out of her near and far shapes (Tools/plane_shade.py then bakes the one shade every aircraft
   file carries, as the last key of each shape);
2. gives each rivet, seam and line point that lies on her black paint (the points the file gives metal 0 among those
   three families: the nose, spinner, anti-glare panel and recognition bands) the paint of the nearest point painted in
   that black, so they keep the black's colour as the old shade kept them (0.00 to 0.02 there, by design: no pale studs
   on her black paint, the art director's 18:49Z ruling) without a shade to do it;
3. changes no other byte: her points, facings, triangles, parts, sockets, marks, colours, gloss and metal are issue-13's.

What is lost: the panel tone (0.95 to 1.00 by fuselage panel), which lived only in the old shade. Her panels still differ
by their own roughness (0.25 to 0.32 by panel, in `gloss`), which is how bare metal panels differ in life.
"""
import json
import re
import sys

LINES = ("rivet", "rivet_under", "seam", "seam_under", "line")
BLACK = ("band", "band_under", "nose", "boss", "glare")


def lists_of(text, lod):
    at = text.find('"%s":{' % lod)
    if at < 0:
        raise ValueError("no %s shape" % lod)
    return at, text.find("}", at)  # (a shape holds only lists of numbers: its first closing brace is its own)


def mend(text):
    D = json.loads(text)
    names = D["paint_names"]
    line_paints = {names.index(n) for n in LINES}
    black_paints = {names.index(n) for n in BLACK}
    told = []
    for lod in ("near", "far"):
        L = D[lod]
        P = L["points"]
        paints = list(L["paints"])
        metal = L["metal"]
        black = [k for k, p in enumerate(paints) if p in black_paints]
        moved = 0
        for k, p in enumerate(paints):
            if p in line_paints and metal[k] == 0 and black:
                x, y, z = P[3 * k:3 * k + 3]
                best = min(black, key=lambda j: (P[3 * j] - x) ** 2 + (P[3 * j + 1] - y) ** 2 + (P[3 * j + 2] - z) ** 2)
                paints[k] = paints[best]
                moved += 1
        at, end = lists_of(text, lod)
        body = text[at:end]
        body = re.sub(r',"shade":\[[^\]]*\]', "", body, count=1)
        body, n = re.subn(r'"paints":\[[^\]]*\]', '"paints":[' + ",".join(str(p) for p in paints) + "]", body, count=1)
        if n != 1:
            raise ValueError("no %s paints" % lod)
        text = text[:at] + body + text[end:]
        told.append(f"{lod}: {moved} rivet, seam and line points on her black paint take its paint; her old shade taken out")
    json.loads(text)  # (still a whole file)
    return text, told


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    with open(argv[0]) as f:
        text = f.read()
    D = json.loads(text)
    for lod in ("near", "far"):
        for key in ("gloss", "metal", "shade"):
            if len(D[lod].get(key) or []) != len(D[lod]["paints"]):
                print(f"mustang_bare: {argv[0]} has no {lod} {key} one a point: not her issue-13 file")
                return 2
    out, told = mend(text)
    with open(argv[1], "w") as f:
        f.write(out)
    for line in told:
        print("mustang_bare: " + line)
    print(f"mustang_bare: wrote {argv[1]}; now bake her corner shade: plane_shade.py {argv[1]}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
