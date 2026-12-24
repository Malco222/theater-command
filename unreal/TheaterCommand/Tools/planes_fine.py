"""The finer bombers and attack aircraft (the Battle rules card's "Finer bombers and attack aircraft", row flyPlanesFine;
Brian, 15 December 2026: "use blender of whatever you need to help improving the graphics to make it look even more
realistic"). The aircraft modeller's newer He 111, Ju 87 Stuka, Il-2 Sturmovik and twin-engined plain bomber
(battle-models/air/{He111,Stuka,Sturmovik,Bomber}.json, 21 November 2026), and since 22 December the same folder's
Lancaster and its three newer carrier aircraft (Dauntless, Kate, Val), brought into the game as models of their own names
beside today's, as the finer B-17 was (Content/Models/B17Fine.json, row b17Fine):

    python3 Tools/planes_fine.py <the modeller's air folder> Content/Models     write He111Fine.json, StukaFine.json,
                                                                                 SturmovikFine.json, BomberFine.json,
                                                                                 LancasterFine.json, DauntlessFine.json,
                                                                                 KateFine.json and ValFine.json
    /home/user/blender-env/venv/bin/python Tools/plane_shade.py Content/Models/{He111,Stuka,Sturmovik,Bomber,Lancaster,Dauntless,Kate,Val}Fine.json
    (--only=Lancaster: that one alone; the others' files as they are)
    python3 Tools/planes_fine.py --check Content/Models                         check the eight files and the men of the 23
                                                                                 others, change nothing
    python3 Tools/planes_fine.py --men Content/Models                            mend the men of the 23 other files with such
                                                                                 men where they lie (PLAIN below; --only=Zero:
                                                                                 that one), then plane_shade.py over each

Each file is checked against everything the game reads from an aircraft's file (Campaign/CampaignMiniatures.cpp's
BuildRaw, Battle/AirBattle.cpp's readers of the airscrews, the bay, the tally and the blur, Battle/AirUnitColours.cpp,
Battle/AirScrew.cpp, Battle/AirLight.h) and mended here, never by hand. What each needed (the rest of every file is the
modeller's, byte for byte, until plane_shade.py adds its "shade" lists):

- He111, Bomber: nothing. Copied as handed over.
- Stuka: (1) her coat. The modeller's file paints her black all over (upper and under 1D1E20, her rivets and seams in
  blacks to match), a night finish; the Ju 87B of 1939-41, the Stuka the game flies, wore RLM 70 and 71 over RLM 65
  light blue by day, as the He 111 did in the same years. She takes the modeller's own He 111 file's Luftwaffe
  colours paint for paint (upper, upper2, under, nose, boss, frame, line, stain, rivet, rivet_under, seam, seam_under),
  read from that file. (2) her wing crosses: laid half off the wing's trailing edge, over the gap to her Junkers
  "double wing" flaperon (0.46 m of each 1.0 m cross aft of the main wing at 4.7 m out: Brian, 25 November 2026, "the
  german logo is centered on the wings", and every wing marking since lies wholly on the wing). Each is laid again at
  the same span station and size on the middle of the main wing's own chord (its parts wing.port and wing.starboard),
  on the skin there, 12 mm off it, facing as it faces, by Tools/lay_wing_marks.py's own skin finder.
- Lancaster (22 December 2026; the night bomber, the last the game drew from an old plain file): (1) her far shape, 14,116
  triangles, more than a far shape may have. Over 2,000 of them went on things smaller than a pixel where a far shape is
  meant to be seen: the fairing round her mid-upper turret (1,200 on a ring 1.3 m wide: every second station and every
  second point of each station kept, 308), her 48 exhaust stubs (37 each: the end against the cowling and the soot
  strip beside it left out, 20 kept) and her ten cabin windows (52 each: a pane of 2 in a frame of 8, on corners of
  its own). Her near shape keeps all of them as made. (2) Her instrument panel stood at the foot of her windscreen with
  its two top corners out through the raked glass, two black points beside the nose; it goes 0.22 m aft with its dials,
  inside the glass and still ahead of the control wheel. Her black underside (1B1C1E) is right and is kept: Bomber Command's night
  bombers were Dark Green and Dark Earth above, Special Night black under and up the sides, fins and all.
- Dauntless, Kate (22 December 2026, evening; with the Val, the last three the game flew from the modeller's files of
  19 November): their wing markings, laid by the modeller on the middle of the whole chord, so their after edges ran
  over the hinge onto the aileron (0.02 m of the Dauntless's stars, 0.23 m of the Kate's red discs, which are 1.4 m
  across on a main wing 1.51 m deep). Each is laid again as the Stuka's crosses are: the same span station and size, on
  the middle of the main wing's own chord, on its skin. Their colours and far shapes are the modeller's.
- Every one of the eight: her men, right side out. The modeller's man (his head, his helmet, his eyes and his boots) is
  laid inside out in every one of his files of 21 November and later (Battle/AirGlass.h tells such a man). The Dauntless's
  gunner sits in the open behind a hood slid forward and the Sturmovik's in an open cockpit behind the armoured hood, seen
  with every row off, and each was the far inside of a hollow head (the Sturmovik's stood so in the game from 16
  December): those two files' men were turned first. The others sit behind painted glass and were turned as they were read
  by the row that opens it (flyGlass). That left a fault whoever turned them: Tools/plane_shade.py baked each man's
  corner shade from facings that looked into his own head, so his helmet stood near the darkest the bake goes (0.40) and
  his face at 0.50, on every man, however open his seat. So every file's men are turned here (men_right_side_out, by that
  same law), before the shade is baked, and the law finds nothing left to turn as they are read.
- Every one of the eight: the backs of her men's heads. The modeller's man is a face, a neck and a helmet that is a shell
  open below and cut away behind from the ears down, with nothing inside it: from behind, a hollow helmet stands over a
  thin neck with the sky between them (Brian, 22 December 2026, of the finer Dauntless's gunner, who sits in the open:
  "the gunners helmet isnt attached to this head"). The back of each head is laid in, in the helmet's own leather
  (backs_of_heads below); nothing of the modeller's is changed. Where he modelled fewer men than her crew (MODELLED
  below: the He 111's three of five, the plain bomber's four of five, the Lancaster's six of seven), each man he made.
- Val: nothing but her men. Otherwise as handed over (her discs lie on her main wing by 0.04 m).
- Sturmovik: her far shape. It carries the near shape's eight RS-82 rockets whole, 996 triangles each, 7,968 of her far
  shape's 16,050: an 82 mm rocket is a tenth of a pixel at 300 m. Each is drawn there as a six-sided rod with a pointed
  nose, 22 triangles, of the rocket's own length, girth, paint and part. Her near shape keeps them as made.

Checks (each file, and --check fails on any): an aircraft with a near and a far shape whose lists are whole (points,
facings, paints, blend, soot, wear, part, shade the lengths BuildRaw and the earned colours ask; every triangle's
corners in the points; every point's paint and part named); her paints' names and colours one for one, with the ones
the game reads by name (upper, upper2, under, nose, boss, blade, blur, glass, rivet...); an engine socket for each
engine and a spin part prop.N for each, inside her span; a bay of two doors with their pivots, axes and limits where
she has bomb doors; her span her shape's; her underside a day finish, not black (the Lancaster's a night
finish, black); every wing marking wholly on her wing; her far shape at most FAR_MOST
triangles; a helmet for each man the modeller made, the back of a head in each, and no man inside out.

The 23 other files with such men (PLAIN below: every fighter, and the bombers and torpedo aircraft the game still flies
from the modeller's files as handed over) are in Content/Models already and are read by name all over the game, so they
are mended where they lie and not brought in anew: --men strips each one's baked shade, turns her men, lays the backs of
their heads and says so at the end of her "about"; Tools/plane_shade.py then bakes her again. A file already mended is
left as it is, and one half mended is refused. --check wants the same of their men as of the eight's. The finer B-17 is
Tools/plane_crew.py's, which calls backs_of_heads for her nine men after it lays her navigator. Not touched: the plain
Dauntless, Kate and Val of 19 November (another make of man, whole and right side out, and the files the row's "off"
is pinned to), and the six files with nobody in them (B17, Bomber, He111, Lancaster, Stuka, Sturmovik).
"""
import hashlib
import json
import math
import os
import re
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import lay_wing_marks  # noqa: E402  (its skin finder: tris_at_y, chord_at, skin)

NAMES = ("He111", "Stuka", "Sturmovik", "Bomber", "Lancaster", "Dauntless", "Kate", "Val")
SECOND = ("Lancaster", "Dauntless", "Kate", "Val")    # (those brought in on 22 December 2026; the first four on the 15th)
NIGHT = ("Lancaster",)    # (the night bombers among them: a black underside asked of these, and of these only)
# (the modeller's files as handed over, 21 November 2026: sha256 and size, checked before anything is read)
HANDED = {
    "He111": ("850aac68f3ecd1c4a6810c3cf482f5bb55bddcab79f0330ef5476c16de4f1dcd", 5341945),
    "Stuka": ("da99d863c0efd35e3eb864e97a0c2ac6ab1191b44134f16bf77be23b358cce3c", 3932215),
    "Sturmovik": ("ce856ec466a005916db28d56dfd0569ff4bc931ca2374ca573b083c617471a27", 3860010),
    "Bomber": ("1cab70fe019789c7f8e1cf38d62faee032b998191a0f0424697f1fae6dad159f", 4233785),
    "Lancaster": ("93622e2ea8fee160b6098e082dc995fdc9246434a1c1743e044b7a0b425830ff", 5487229),
    "Dauntless": ("6971f30f397c1ae919ba2d744b83690f3d9ff9ad89126c2e2544280f5fb2edcf", 3282870),
    "Kate": ("4f309475538efbd7fdafefc8c5a914df654f08bff16494d1fd55b31afa4ae2e6", 4157513),
    "Val": ("cbaf44f3097cef76872e45aed7fe45a74ceff9aa1814807bf60c919ca3593ae8", 3941889),
}
FAR_MOST = 12000          # (a far shape's triangles at most: the finer B-17's is 20,514, today's He 111's 3,834)
COAT_FROM_HE111 = ("upper", "upper2", "under", "nose", "boss", "frame", "line", "stain", "rivet", "rivet_under", "seam", "seam_under")
# (the He 111 file's Luftwaffe colours as handed over: RLM 70 Schwarzgruen, RLM 71 Dunkelgruen, RLM 65 Hellblau)
HE111_COAT = {"upper": "343A2E", "upper2": "404A36", "under": "8FB0BF", "nose": "343A2E", "boss": "2A2F26", "frame": "797D75",
              "line": "2D3329", "stain": "2C2C24", "rivet": "2D3228", "rivet_under": "7F9DAA", "seam": "21251D", "seam_under": "647B86"}
HAIR = 0.012              # (a marking lies this far off the skin, as lay_wing_marks.py and the modeller lay them)
ROD_SIDES, NOSE_OF_LENGTH = 6, 0.14
READ_BY_NAME = ("upper", "upper2", "under", "nose", "boss", "glass", "blade", "blur", "line", "leg", "rivet", "rivet_under", "seam", "seam_under")


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def span_of(text, key):
    """Where a top-level key's value starts and ends in the file's text: "key":[...] or "key":{...} (lists of numbers
    and the objects of points hold no brackets of their own kind but their own)."""
    at = text.index('"%s":' % key) + len(key) + 3
    open_, close = text[at], {"[": "]", "{": "}"}[text[at]]
    depth, k = 0, at
    while True:
        c = text[k]
        if c == open_:
            depth += 1
        elif c == close:
            depth -= 1
            if depth == 0:
                return at, k + 1
        k += 1


def put(text, key, value):
    a, b = span_of(text, key)
    return text[:a] + json.dumps(value, separators=(",", ":")) + text[b:]


def put_string(text, key, value):
    """The file's text with a top-level string key's value replaced (the first "key": in the file is the top level's)."""
    at = text.index('"%s":' % key) + len(key) + 3
    _, end = json.JSONDecoder().raw_decode(text, at)
    return text[:at] + json.dumps(value, ensure_ascii=False) + text[end:]


# ---- Mends

def mend_coat(D, he111):
    names = D["paint_names"]
    hn = he111["paint_names"]
    colours = list(D["colours"])
    said = []
    for name in COAT_FROM_HE111:
        want = he111["colours"][hn.index(name)]
        assert want == HE111_COAT[name], "the He 111 file's %s is %s, not %s as read on 15 December" % (name, want, HE111_COAT[name])
        k = names.index(name)
        if colours[k] != want:
            said.append("%s %s->%s" % (name, colours[k], want))
            colours[k] = want
    return colours, said


def lay_on_main_wing(D):
    """Each wing marking laid again on the middle of the main wing's own chord (its parts wing.port and wing.starboard,
    not a flaperon hung behind it), at its span station and size: on the skin, HAIR off it, facing as it faces."""
    parts = [p["name"] for p in D["parts"]]
    wing = [parts.index("wing.port"), parts.index("wing.starboard")]
    N = D["near"]
    P = np.array(N["points"], float).reshape(-1, 3)
    T = np.array(N["triangles"], int).reshape(-1, 3)
    part = np.array(N["part"], int)
    Tw = T[np.isin(part[T[:, 0]], wing) & np.isin(part[T[:, 1]], wing) & np.isin(part[T[:, 2]], wing)]
    marks = json.loads(json.dumps(D["marks"]))
    said = []
    for m in marks:
        if m.get("place") != "wing":
            continue
        up = m["facing"][2] > 0
        y = m["at"][1]
        c = lay_wing_marks.chord_at(P, Tw, y, up)
        x = 0.5 * (c[0] + c[1])
        z, n = lay_wing_marks.skin(P, lay_wing_marks.tris_at_y(P, Tw, y), x, y, up)
        was = m["at"][0]
        m["at"] = [round(float(v), 3) for v in (x + HAIR * n[0], y + HAIR * n[1], z + HAIR * n[2])]
        m["facing"] = [round(float(v), 3) for v in n]
        said.append("%s %s y %+.2f: x %+.2f -> %+.2f (main wing %+.2f to %+.2f)" % (m["tag"], "upper" if up else "lower", y, was, x, c[0], c[1]))
    return marks, said


def rods_for_far_load(D):
    """The far shape's racked rockets (its part "bombs"), each as a six-sided rod with a pointed nose of its own length,
    girth, paint and part; the near shape keeps them as made. Every other point and triangle of the far shape is kept, in
    its order."""
    parts = [p["name"] for p in D["parts"]]
    bombs = parts.index("bombs")
    F = D["far"]
    P = np.array(F["points"], float).reshape(-1, 3)
    T = np.array(F["triangles"], int).reshape(-1, 3)
    part = np.array(F["part"], int)
    load = (part[T[:, 0]] == bombs) & (part[T[:, 1]] == bombs) & (part[T[:, 2]] == bombs)
    # (each rocket: the load's triangles joined by a shared corner or a shared place)
    root = list(range(len(P)))

    def top(a):
        while root[a] != a:
            root[a] = root[root[a]]
            a = root[a]
        return a
    for a, b, c in T[load]:
        for u, v in ((a, b), (b, c)):
            ru, rv = top(u), top(v)
            if ru != rv:
                root[ru] = rv
    seen = {}
    for i in np.unique(T[load].ravel()):
        k = tuple(np.round(P[i], 4))
        if k in seen:
            ru, rv = top(i), top(seen[k])
            if ru != rv:
                root[ru] = rv
        else:
            seen[k] = i
    groups = {}
    for i in np.unique(T[load].ravel()):
        groups.setdefault(top(i), []).append(int(i))
    lists = ("paints", "blend", "soot", "wear", "part")
    used_else = np.zeros(len(P), bool)
    used_else[T[~load].ravel()] = True
    keep = used_else | ~np.isin(np.arange(len(P)), T[load].ravel())
    new_index = -np.ones(len(P), int)
    new_index[keep] = np.arange(keep.sum())
    out = {k: [] for k in ("points", "facings") + lists}
    Fa = np.array(F["facings"], float).reshape(-1, 3)
    for i in np.nonzero(keep)[0]:
        out["points"] += F["points"][3 * i:3 * i + 3]
        out["facings"] += F["facings"][3 * i:3 * i + 3]
        for k in lists:
            out[k].append(F[k][i])
    tris = [int(new_index[v]) for v in T[~load].ravel()]
    made = []
    for ids in sorted(groups.values(), key=lambda g: (P[g][:, 1].mean(), P[g][:, 0].mean())):
        Q = P[ids]
        x0, x1 = float(Q[:, 0].min()), float(Q[:, 0].max())
        cy, cz = float(0.5 * (Q[:, 1].min() + Q[:, 1].max())), float(0.5 * (Q[:, 2].min() + Q[:, 2].max()))
        r = float(0.25 * ((Q[:, 1].max() - Q[:, 1].min()) + (Q[:, 2].max() - Q[:, 2].min())))
        xn = x1 - NOSE_OF_LENGTH * (x1 - x0)
        each = {k: int(np.bincount(np.array([F[k][i] for i in ids])).argmax()) for k in lists}
        ring = [(cy + r * math.cos(2 * math.pi * s / ROD_SIDES), cz + r * math.sin(2 * math.pi * s / ROD_SIDES)) for s in range(ROD_SIDES)]

        def face(corners, normal):
            n = np.array(normal, float)
            n /= np.linalg.norm(n)
            first = len(out["paints"])
            for c in corners:
                out["points"] += [round(c[0], 4), round(c[1], 4), round(c[2], 4)]
                out["facings"] += [round(float(v), 4) for v in n]
                for k in lists:
                    out[k].append(each[k])
            return first
        for s in range(ROD_SIDES):
            (ya, za), (yb, zb) = ring[s], ring[(s + 1) % ROD_SIDES]
            mid = 2 * math.pi * (s + 0.5) / ROD_SIDES
            f = face([(x0, ya, za), (xn, ya, za), (xn, yb, zb), (x0, yb, zb)], (0.0, math.cos(mid), math.sin(mid)))
            # (wound so that the face looks out, as the model's own: corners a, b, c with (b - a) x (c - a) along the facing)
            tris += [f, f + 2, f + 1, f, f + 3, f + 2]
            nose = (x1, cy, cz)
            slope = r / max(x1 - xn, 1e-6)
            g = face([(xn, ya, za), nose, (xn, yb, zb)], (slope, math.cos(mid), math.sin(mid)))
            tris += [g, g + 2, g + 1]
        cap = face([(x0, y, z) for y, z in ring], (-1.0, 0.0, 0.0))
        for s in range(1, ROD_SIDES - 1):
            tris += [cap, cap + s, cap + s + 1]
        made.append((len(ids), x1 - x0, 2 * r))
    out["triangles"] = tris
    # (each new face wound as it faces: flip any that came out turned in)
    Pn = np.array(out["points"], float).reshape(-1, 3)
    Nn = np.array(out["facings"], float).reshape(-1, 3)
    Tn = np.array(out["triangles"], int).reshape(-1, 3)
    first_new = len(T[~load])
    for t in range(first_new, len(Tn)):
        a, b, c = Tn[t]
        if np.dot(np.cross(Pn[b] - Pn[a], Pn[c] - Pn[a]), Nn[a]) < 0:
            Tn[t] = (a, c, b)
    out["triangles"] = [int(v) for v in Tn.ravel()]
    far = dict(F)
    for k in ("points", "facings", "paints", "triangles") + lists[1:]:
        far[k] = out[k]
    far.pop("shade", None)
    said = "far shape: %d rockets of %s triangles each drawn as rods of %d (%s m long, %s m across); %d -> %d triangles" % (
        len(made), "/".join(sorted({str(int(np.sum(load) / len(made)))})), 3 * ROD_SIDES + ROD_SIDES - 2,
        "/".join(sorted({"%.2f" % m[1] for m in made})), "/".join(sorted({"%.3f" % m[2] for m in made})), len(T), len(Tn))
    return far, said


PANEL_AFT = 0.22          # (how far the Lancaster's instrument panel goes aft, metres)


def panel_in_cockpit(D):
    """The Lancaster's instrument panel, with its dials, moved aft inside her windscreen: as handed over it stood at the
    screen's foot, its two top corners 0.1 m out through the raked glass, black. The far shape's one dark plate there
    has its front edge moved the same."""
    names = D["paint_names"]
    out, moved = {}, {}
    for lod, paints, lo, hi in (("near", ("gunmetal", "lens"), (7.83, -0.63, 0.76), (7.89, 0.63, 1.12)),
                                ("far", ("inside",), (7.77, -0.56, 1.12), (7.79, 0.56, 1.16))):
        M = dict(D[lod])
        P = np.array(M["points"], float).reshape(-1, 3)
        inside = np.all((P >= lo) & (P <= hi), axis=1) & np.isin(np.array(M["paints"], int), [names.index(n) for n in paints])
        points = list(M["points"])
        for i in np.nonzero(inside)[0]:
            points[3 * i] = round(points[3 * i] - PANEL_AFT, 4)
        M["points"] = points
        # (whole pieces only: nothing stretched but the far shape's plate)
        T = np.array(M["triangles"], int).reshape(-1, 3)
        k = inside[T].sum(axis=1)
        moved[lod] = (int((k == 3).sum()), int(((k > 0) & (k < 3)).sum()))
        out[lod] = M
    assert moved["near"][0] >= 12 and moved["near"][1] == 0 and moved["far"] == (0, 2), "the panel's triangles %s" % moved
    return out, "her instrument panel and its dials (%d triangles) %.2f m aft, inside her windscreen" % (moved["near"][0], PANEL_AFT)


def thin_lancaster_far(D):
    """The Lancaster's far shape less what no eye sees where a far shape is meant to be seen: her mid-upper turret's
    fairing with every second station and every second point of each, her exhaust stubs without their inner ends and the
    soot strips beside them, each cabin window a plain pane in a plain frame. Nothing is moved; the points left without a triangle
    go, and every other point and triangle is kept in its order."""
    names = D["paint_names"]
    parts = [p["name"] for p in D["parts"]]
    F = D["far"]
    P = np.array(F["points"], float).reshape(-1, 3)
    N = np.array(F["facings"], float).reshape(-1, 3)
    T = np.array(F["triangles"], int).reshape(-1, 3)
    paint, part = np.array(F["paints"], int)[T[:, 0]], np.array(F["part"], int)[T[:, 0]]
    Q, facing = P[T], N[T].mean(axis=1)
    drop = np.zeros(len(T), bool)
    plane, wings = parts.index("plane"), [parts.index("wing.port"), parts.index("wing.starboard")]
    upper, under, soot, exhaust, engine = (names.index(n) for n in ("upper", "under", "soot", "exhaust", "engine"))

    # (the exhaust stubs: 48, six a side of each engine. Each is a tube of five sides, 10 triangles, a cap of 5 at each
    # end, a dark mouth of 5 on the outer cap, and a strip of soot of 12; the inner cap faces its own nacelle)
    axis = np.array([(5.84 if abs(y) > 5.5 else 6.46, math.copysign(7.76 if abs(y) > 5.5 else 3.52, y)) for y in Q[:, :, 1].mean(axis=1)])
    outward = np.sign(Q[:, :, 1].mean(axis=1) - axis[:, 1])
    on_wing = np.isin(part, wings)
    inner = on_wing & (paint == exhaust) & (facing[:, 1] * outward < -0.5) & (facing[:, 0] > 0.5) & (np.abs(facing[:, 2]) < 0.1)
    strips = on_wing & (paint == soot)
    assert strips.sum() == 48 * 12 and inner.sum() == 48 * 5, "the stubs' strips %d and inner ends %d" % (strips.sum(), inner.sum())
    drop |= strips | inner

    # (the cabin windows: ten, a frame of 28 triangles and a pane of 24 in the fuselage's sides over the bay)
    box = (Q[:, :, 0] > -3.6).all(axis=1) & (Q[:, :, 0] < 0.1).all(axis=1) & (np.abs(Q[:, :, 1]) > 0.79).all(axis=1) \
        & (Q[:, :, 2] > 0.61).all(axis=1) & (Q[:, :, 2] < 0.79).all(axis=1) & (part == plane) & np.isin(paint, (upper, engine))
    assert box.sum() == 10 * 52, "the windows' triangles %d" % box.sum()
    drop |= box
    skin = []

    def face(t, way):
        turned = np.dot(np.cross(P[t[1]] - P[t[0]], P[t[2]] - P[t[0]]), way) < 0
        skin.append((t[0], t[2], t[1]) if turned else t)

    def corners(ids, to):
        """The four of these points nearest four places (x, z), in the places' order."""
        return [min(ids, key=lambda i: (math.hypot(P[i, 0] - x, P[i, 2] - z), i)) for x, z in to]
    windows = {}
    for t in np.nonzero(box)[0]:
        m = Q[t].mean(axis=0)
        windows.setdefault((m[1] > 0, int(np.argmin(np.abs(np.array([-0.09, -0.89, -1.69, -2.59, -3.39]) - m[0])))), []).append(t)
    assert len(windows) == 10 and all(len(w) == 52 for w in windows.values()), "ten windows alike"
    before = len(skin)
    for w in windows.values():
        w = np.array(w)
        pane, frame = np.unique(T[w[paint[w] == engine]]), np.unique(T[w[paint[w] == upper]])

        def square(ids):
            x0, x1, z0, z1 = P[ids, 0].min(), P[ids, 0].max(), P[ids, 2].min(), P[ids, 2].max()
            return [(x0, z0), (x1, z0), (x1, z1), (x0, z1)]
        glass = corners(pane, square(pane))
        (x0, z0), _, (x1, z1), _ = square(frame)
        # (its rim's outer points and its inner ones, told by how far out they stand)
        out_ = np.maximum(np.abs(2 * P[frame, 0] - x0 - x1) / (x1 - x0), np.abs(2 * P[frame, 2] - z0 - z1) / (z1 - z0)) > 0.93
        outer, inner_ = corners(frame[out_], square(frame)), corners(frame[~out_], square(pane))
        assert len(set(outer + inner_)) == 8, "a window's frame with eight corners"
        way = N[list(glass)].sum(axis=0)
        face((glass[0], glass[1], glass[2]), way)
        face((glass[0], glass[2], glass[3]), way)
        for k in range(4):
            j = (k + 1) % 4
            face((outer[k], outer[j], inner_[j]), way)
            face((outer[k], inner_[j], inner_[k]), way)
    per_window = (len(skin) - before) // 10

    # (the fairing: stations of 24 points along her back, each point one of the far shape's, skinned station to station)
    near = (part == plane) & np.isin(paint, (upper, under)) & (Q[:, :, 0] > -4.61).all(axis=1) & (Q[:, :, 0] < -2.16).all(axis=1) \
        & (np.abs(Q[:, :, 1]) < 0.64).all(axis=1) & (Q[:, :, 2] > 1.06).all(axis=1)
    # (its stations stand 0.10 to 0.11 m apart, the fuselage's own 0.3 m and more: a triangle no longer than that is its)
    fairing = near & (np.ptp(Q[:, :, 0], axis=1) < 0.115)
    stations = {}
    for i in np.unique(T[fairing]):
        ring = stations.setdefault(round(float(P[i, 0]), 3), {})
        ring.setdefault(tuple(np.round(P[i], 4)), int(i))
    xs = sorted(stations)
    assert len(xs) == 25 and fairing.sum() == 1200, "the fairing's stations %d, triangles %d" % (len(xs), fairing.sum())
    rings = []
    for x in xs[::2]:
        s = list(stations[x].values())
        cy, cz = 0.0, 0.5 * (min(P[i, 2] for i in s) + max(P[i, 2] for i in s))
        s = [i for i in s if math.hypot(P[i, 1] - cy, P[i, 2] - cz) > 0.01]     # (less the middle of an end's cap)
        assert len(s) == 24, "a station of the fairing with %d points" % len(s)
        rings.append(sorted(s, key=lambda i: math.atan2(P[i, 2] - cz, P[i, 1] - cy))[::2])
    first = len(skin)
    for a, b in zip(rings, rings[1:]):
        for k in range(12):
            j = (k + 1) % 12
            for t in ((a[k], b[k], b[j]), (a[k], b[j], a[j])):
                face(t, N[list(t)].sum(axis=0))
    for ring, way in ((rings[0], (-1.0, 0.0, 0.0)), (rings[-1], (1.0, 0.0, 0.0))):
        for k in range(1, 11):
            face((ring[0], ring[k], ring[k + 1]), np.array(way))
    drop |= fairing

    kept = np.concatenate([T[~drop], np.array(skin, int)])
    used = np.zeros(len(P), bool)
    used[kept.ravel()] = True
    index = -np.ones(len(P), int)
    index[used] = np.arange(used.sum())
    far = dict(F)
    keep = np.nonzero(used)[0]
    for k in ("points", "facings"):
        far[k] = [v for i in keep for v in F[k][3 * i:3 * i + 3]]
    for k in ("paints", "blend", "soot", "wear", "part"):
        far[k] = [F[k][i] for i in keep]
    far["triangles"] = [int(v) for v in index[kept].ravel()]
    far.pop("shade", None)
    said = "far shape: her mid-upper turret's fairing %d -> %d triangles, 48 exhaust stubs of 37 -> 20, 10 cabin windows of 52 -> %d; %d -> %d triangles" % (
        fairing.sum(), len(skin) - first, per_window, len(T), len(kept))
    return far, said


MEN = ("skin", "suit", "vest", "leather", "goggles", "boot", "head")


def inside_out(D):
    """The triangles of the near shape's men's pieces that are laid inside out: Battle/AirGlass.cpp's own law (Turned). A
    piece is what joins at the same places (0.1 mm) in one paint; one of 20 triangles or more, whole (four in five of its
    edges shared by two), whose facings point into it is inside out."""
    names = D["paint_names"]
    N = D["near"]
    P = np.array(N["points"], float).reshape(-1, 3)
    F = np.array(N["facings"], float).reshape(-1, 3)
    T = np.array(N["triangles"], int).reshape(-1, 3)
    paint = np.array(N["paints"], int)
    men = [names.index(n) for n in MEN if n in names]
    rows = [t for t in range(len(T)) if paint[T[t, 0]] in men and paint[T[t, 0]] == paint[T[t, 1]] == paint[T[t, 2]]]
    place, root = {}, []

    def at(i):
        k = tuple(int(v) for v in np.rint(P[i] * 1e4)) + (int(paint[i]),)
        if k not in place:
            place[k] = len(root)
            root.append(len(root))
        return place[k]

    def top(a):
        while root[a] != a:
            root[a] = root[root[a]]
            a = root[a]
        return a
    three = {t: [at(i) for i in T[t]] for t in rows}
    for a, b, c in three.values():
        root[top(b)] = top(a)
        root[top(c)] = top(a)
    pieces = {}
    for t in rows:
        pieces.setdefault(top(three[t][0]), []).append(t)
    turned = []
    for piece in pieces.values():
        if len(piece) < 20:
            continue
        edges = {}
        for t in piece:
            for k in range(3):
                e = tuple(sorted((three[t][k], three[t][(k + 1) % 3])))
                if e[0] != e[1]:
                    edges[e] = edges.get(e, 0) + 1
        if 5 * sum(1 for n in edges.values() if n == 2) < 4 * len(edges):
            continue
        Q = P[T[piece]]
        way = np.cross(Q[:, 1] - Q[:, 0], Q[:, 2] - Q[:, 0])
        way *= np.where(np.sum(way * F[T[piece]].sum(axis=1), axis=1) < 0.0, -1.0, 1.0)[:, None]
        middles = Q.mean(axis=1)
        if np.sum((middles - middles.mean(axis=0)) * way) < 0.0:
            turned += piece
    return turned


def men_right_side_out(D):
    """The near shape's men's pieces laid inside out (inside_out) turned right side out, in the file: each such piece has its
    facings turned about and its triangles wound the other way. First for the two aircraft whose gunner sits in the open,
    where no row need be on for him to be seen; then for every file with such men, since a man's corner shade is baked
    from his facings: baked inside out, a helmet is as dark as the bake goes (0.40) and a face 0.50, whoever turns him
    later."""
    N = dict(D["near"])
    T = np.array(N["triangles"], int).reshape(-1, 3)
    turned = inside_out(D)
    points = np.unique(T[turned])
    assert len(turned) > 0 and not np.isin(np.delete(T, turned, axis=0), points).any(), "whole pieces of the men only"
    facings, tris = list(N["facings"]), list(N["triangles"])
    for i in points:
        for k in range(3):
            facings[3 * i + k] = -facings[3 * i + k] if facings[3 * i + k] else 0.0
    for t in turned:
        tris[3 * t + 1], tris[3 * t + 2] = tris[3 * t + 2], tris[3 * t + 1]
    N["facings"], N["triangles"] = facings, tris
    men = len(helmets_of(D))
    whose = "man's head, helmet" if men == 1 else "%s men's heads, helmets" % NUMBER.get(men, str(men))
    return N, "her %s and eyes turned right side out (%d triangles)" % (whose, len(turned))


NUMBER = {2: "two", 3: "three", 4: "four", 5: "five", 6: "six", 7: "seven", 8: "eight", 9: "nine"}
# The men modelled in each file with the modeller's man (a face, a neck and a helmet), where they are not her whole crew: a
# gun position drawn unmanned, or (the Betty) a man more than her card counts. The finer eight are named without "Fine".
MODELLED = {"He111": 3, "Bomber": 4, "Lancaster": 6, "B17Fine": 9, "Betty": 8, "LeO451": 3, "Nell": 6, "Pe2": 2, "SM79": 3}
# The other files with such men, mended where they lie (--men): the fighters and the bombers the game flies from the
# modeller's files as handed over. Not the Dauntless, the Kate and the Val of 19 November, whose men are another make
# (whole heads, right side out), and not the finer B-17, whose file Tools/plane_crew.py keeps.
PLAIN = ("Betty", "Bf109", "C202", "CarrierFighter", "D520", "Devastator", "Fighter", "Fw190", "Hellcat", "Hurricane", "LeO451", "Me262",
         "Mustang", "MustangBare", "I16", "Hawk75", "C200", "Blenheim", "P24", "Gladiator", "D21", "MS406", "Nell", "Pe2", "SM79", "Spitfire", "Warhawk", "Wellington", "Wildcat", "Yak", "Zero")
HEAD_INSIDE = 0.003       # (the back of a head lies this far inside the least reach of its helmet's shell behind the ears)
HEAD_BEHIND = 0.012       # (and begins this far behind the middle of the head: behind the after edge of the face)
HEAD_RINGS, HEAD_AROUND = 6, 16


def pieces_in(P, T, paint, which):
    """The pieces in one paint: lists of triangles that join at the same places (0.1 mm), as men_right_side_out joins them."""
    rows = [t for t in range(len(T)) if paint[T[t, 0]] == which and paint[T[t, 1]] == which and paint[T[t, 2]] == which]
    place, root = {}, []

    def at(i):
        k = tuple(int(v) for v in np.rint(P[i] * 1e4))
        if k not in place:
            place[k] = len(root)
            root.append(len(root))
        return place[k]

    def top(a):
        while root[a] != a:
            root[a] = root[root[a]]
            a = root[a]
        return a
    three = {t: [at(i) for i in T[t]] for t in rows}
    for a, b, c in three.values():
        root[top(b)] = top(a)
        root[top(c)] = top(a)
    pieces = {}
    for t in rows:
        pieces.setdefault(top(three[t][0]), []).append(t)
    return [pieces[k] for k in sorted(pieces, key=lambda k: min(pieces[k]))], three


def helmets_of(D):
    """Each man's helmet in the near shape: (its triangles, the middle and radius of the ball that fits its points best, the
    way he faces, level). A helmet is a piece in leather of 300 triangles or more, between 0.15 and 0.30 m each way, with
    a face: the largest piece in skin whose middle lies within 0.12 m of the helmet's."""
    names = D["paint_names"]
    N = D["near"]
    P = np.array(N["points"], float).reshape(-1, 3)
    T = np.array(N["triangles"], int).reshape(-1, 3)
    paint = np.array(N["paints"], int)
    if "leather" not in names or "skin" not in names:
        return []
    faces = [np.unique(T[piece]) for piece in pieces_in(P, T, paint, names.index("skin"))[0]]
    out = []
    for piece in pieces_in(P, T, paint, names.index("leather"))[0]:
        points = np.unique(T[piece])
        size = P[points].max(axis=0) - P[points].min(axis=0)
        if len(piece) < 300 or size.min() < 0.15 or size.max() > 0.30:
            continue
        fit = np.linalg.lstsq(np.c_[2.0 * P[points], np.ones(len(points))], np.sum(P[points] ** 2, axis=1), rcond=None)[0]
        middle = fit[:3]
        radius = math.sqrt(fit[3] + float(middle @ middle))
        near = [f for f in faces if np.linalg.norm(P[f].mean(axis=0) - middle) < 0.12]
        if not near:
            continue
        ahead = P[max(near, key=len)].mean(axis=0) - middle
        ahead[2] = 0.0
        out.append((piece, middle, radius, ahead / np.linalg.norm(ahead)))
    return out


def backs_of_heads(D, men_modelled=None):
    """Each man's head in the near shape closed behind. His helmet is a shell open below and cut away behind from the ears
    down, and there is nothing in it but the back of his face and the top of his neck: seen from behind, a hollow helmet
    over a thin neck. The back of his head is laid in, in the helmet's leather: the part of a ball about the helmet's
    middle that lies HEAD_BEHIND and more behind it (behind his face's after edge), HEAD_INSIDE inside the least reach of
    the shell there, so it lies under the shell wherever there is shell and is seen only below its edge, down to where
    his neck goes into it; and a flat wall across its front, behind his face, so that nothing is seen through from ahead
    either. Its points come after the modeller's, its triangles after his, in the helmet's part; none of his is changed."""
    names = D["paint_names"]
    N = dict(D["near"])
    assert "shade" not in N, "the shade is baked after this, over these points too"
    P = np.array(N["points"], float).reshape(-1, 3)
    T = np.array(N["triangles"], int).reshape(-1, 3)
    part = np.array(N["part"], int)
    leather = names.index("leather")
    # (every list the shape keeps one a point: blend, soot and wear, and the bare Mustang's gloss and metal)
    a_point = [k for k in N if k not in ("points", "facings", "paints", "triangles", "part")]
    assert all(len(N[k]) == len(N["paints"]) for k in a_point), "every other list one a point"
    lists = {k: list(N[k]) for k in ["points", "facings", "paints", "triangles", "part"] + a_point}
    men = helmets_of(D)
    want = D["crew"] if men_modelled is None else men_modelled
    assert len(men) == want, "a helmet for each of her men (%d found, %d modelled)" % (len(men), want)
    added = 0
    for piece, middle, _, ahead in men:
        shell = np.unique(T[piece])
        back, up = -ahead, np.array([0.0, 0.0, 1.0])
        side = np.cross(back, up)
        behind = shell[(P[shell] - middle) @ ahead < -HEAD_BEHIND]
        radius = float(np.linalg.norm(P[behind] - middle, axis=1).min()) - HEAD_INSIDE
        assert 0.07 < radius < 0.12, "a head's size"
        most = math.acos(HEAD_BEHIND / radius)
        of_part = int(np.bincount(part[shell]).argmax())
        first = len(lists["points"]) // 3
        new_points, new_facings = [], []

        def lay(point, facing):
            new_points.append([round(float(v), 3) for v in point])
            new_facings.append([round(float(v), 2) for v in facing])
            return first + len(new_points) - 1
        pole = lay(middle + radius * back, back)
        rings = []
        for k in range(1, HEAD_RINGS + 1):
            a = most * k / HEAD_RINGS
            ring = []
            for j in range(HEAD_AROUND):
                b = 2.0 * math.pi * j / HEAD_AROUND
                way = math.cos(a) * back + math.sin(a) * (math.cos(b) * side + math.sin(b) * up)
                ring.append(lay(middle + radius * way, way))
            rings.append(ring)
        wall_middle = lay(middle + radius * math.cos(most) * back, ahead)
        wall = [lay(new_points[i - first], ahead) for i in rings[-1]]
        tris = []
        for j in range(HEAD_AROUND):
            n = (j + 1) % HEAD_AROUND
            tris.append((pole, rings[0][j], rings[0][n]))
            for k in range(HEAD_RINGS - 1):
                tris.append((rings[k][j], rings[k + 1][j], rings[k + 1][n]))
                tris.append((rings[k][j], rings[k + 1][n], rings[k][n]))
            tris.append((wall_middle, wall[n], wall[j]))
        Q, F = np.array(new_points), np.array(new_facings)
        for a, b, c in tris:
            # (wound as it faces, as the modeller's own triangles are)
            A, B, C = Q[a - first], Q[b - first], Q[c - first]
            if np.cross(B - A, C - A) @ (F[a - first] + F[b - first] + F[c - first]) < 0.0:
                b, c = c, b
            lists["triangles"] += [a, b, c]
        for point, facing in zip(new_points, new_facings):
            lists["points"] += point
            lists["facings"] += facing
            lists["paints"].append(leather)
            lists["part"].append(of_part)
            for k in a_point:
                lists[k].append(N[k][int(shell[0])])
        added += len(tris)
    N.update(lists)
    if len(men) == 1:
        return N, "the back of her man's head laid in under his helmet, in the helmet's leather (%d triangles)" % added
    return N, "the backs of her %s men's heads laid in under their helmets, in the helmets' leather (%d triangles)" % (
        NUMBER.get(len(men), str(len(men))), added)


def heads_closed(D):
    """How many of the near shape's helmets have the back of a head in them (a whole piece in leather, every edge of it
    shared by two triangles, all of it within the helmet's ball), and how many helmets there are."""
    names = D["paint_names"]
    N = D["near"]
    P = np.array(N["points"], float).reshape(-1, 3)
    T = np.array(N["triangles"], int).reshape(-1, 3)
    men = helmets_of(D)
    if not men:
        return 0, 0
    pieces, three = pieces_in(P, T, np.array(N["paints"], int), names.index("leather"))
    whole = []
    for piece in pieces:
        if len(piece) < 100:
            continue
        edges = {}
        for t in piece:
            for k in range(3):
                e = tuple(sorted((three[t][k], three[t][(k + 1) % 3])))
                edges[e] = edges.get(e, 0) + 1
        if all(n == 2 for n in edges.values()):
            whole.append(np.unique(T[piece]))
    closed = sum(1 for _, middle, radius, _ in men
                 if any(np.linalg.norm(P[w] - middle, axis=1).max() < radius for w in whole))
    return closed, len(men)


# ---- Checks

def men_whole(D, name):
    """What is not right about a file's men: a helmet for each man modelled, the back of a head in each, none inside out."""
    bad = []
    closed, helmets = heads_closed(D)
    want = MODELLED.get(name, D.get("crew"))
    if helmets != want or closed != helmets:
        bad.append("the back of a head in each of her men's helmets (%d of %d, %s modelled)" % (closed, helmets, want))
    wrong = len(inside_out(D))
    if wrong:
        bad.append("her men right side out (%d triangles of theirs inside out)" % wrong)
    return bad


def check(D, name, log):
    bad = []

    def need(ok, what):
        if not ok:
            bad.append(what)
    need(D.get("kind") == "aircraft", "kind aircraft")
    names, colours = D.get("paint_names") or [], D.get("colours") or []
    need(len(names) == len(colours) and len(names) > 20, "paint_names one for each colour")
    need(all(isinstance(c, str) and len(c) == 6 and all(h in "0123456789ABCDEFabcdef" for h in c) for c in colours), "colours six hex digits")
    for want in READ_BY_NAME:
        need(want in names, "paint %s named" % want)
    if "under" in names:
        # (a black underside is a night finish to the earned colours, AirUnitColours' bBlackUnder: of these only the Lancaster
        # flew by night)
        u = colours[names.index("under")]
        rgb = [int(u[i:i + 2], 16) for i in (0, 2, 4)]
        black = max(rgb) <= 0x30 and max(rgb) - min(rgb) <= 0x10
        if name[:-len("Fine")] in NIGHT:
            need(black, "her underside a night finish, black (%s)" % u)
        else:
            need(not black, "her underside a day finish, not black (%s)" % u)
    parts = [p.get("name") for p in D.get("parts") or []]
    shapes = {}
    for lod in ("near", "far"):
        M = D.get(lod)
        if not isinstance(M, dict):
            bad.append("no %s shape" % lod)
            continue
        n = len(M.get("paints") or [])
        need(n > 0 and len(M.get("points") or []) == 3 * n and len(M.get("facings") or []) == 3 * n, "%s points, facings, paints whole" % lod)
        for k in ("blend", "soot", "wear", "part"):
            need(len(M.get(k) or []) == n, "%s %s one a point" % (lod, k))
        if "shade" in M:
            need(len(M["shade"]) == n and all(0.0 <= s <= 1.0 for s in M["shade"]), "%s shade one a point, 0 to 1" % lod)
        T = M.get("triangles") or []
        need(len(T) % 3 == 0 and (not T or (min(T) >= 0 and max(T) < n)), "%s triangles' corners in the points" % lod)
        need(all(0 <= p < len(names) for p in M.get("paints") or []), "%s every paint named" % lod)
        need(all(0 <= p < len(parts) for p in M.get("part") or []), "%s every part named" % lod)
        shapes[lod] = (np.array(M["points"], float).reshape(-1, 3), len(T) // 3)
    if "far" in shapes:
        need(shapes["far"][1] <= FAR_MOST, "far shape at most %d triangles (%d)" % (FAR_MOST, shapes["far"][1]))
    if "near" in shapes:
        P = shapes["near"][0]
        span = float(P[:, 1].max() - P[:, 1].min())
        need(abs(span - D.get("span", 0)) <= 0.01 * span, "span %.2f her near shape's %.2f" % (D.get("span", 0), span))
        engines = int(D.get("engines", 0))
        socks = {s["name"]: s for s in D.get("sockets") or []}
        for e in range(1, engines + 1):
            s = socks.get("engine.%d" % e)
            need(s is not None and abs(s["at"][1]) < 0.5 * span, "engine.%d socket inside her span" % e)
            need("prop.%d" % e in parts and "prop.%d.blur" % e in parts, "prop.%d and its blur part" % e)
        need("engine.%d" % (engines + 1) not in socks, "no more engine sockets than engines")
        doors = [p for p in D["parts"] if p["name"] in ("bay.port", "bay.starboard")]
        if doors:
            need(len(doors) == 2 and all(p.get("kind") == "turn" and len(p.get("pivot", [])) == 3 and len(p.get("axis", [])) == 3
                                         and len(p.get("limits", [])) == 2 for p in doors), "two bay doors, each with pivot, axis and limits")
            need("bombs" in parts, "a bombs part in the bay")
        # every wing marking wholly on the main wing (its parts' own skin), across its disc
        if "wing.port" in parts:
            N = D["near"]
            T = np.array(N["triangles"], int).reshape(-1, 3)
            part = np.array(N["part"], int)
            wing = [parts.index("wing.port"), parts.index("wing.starboard")]
            Tw = T[np.isin(part[T[:, 0]], wing)]
            A, B, C = P[Tw[:, 0]], P[Tw[:, 1]], P[Tw[:, 2]]
            lo = np.minimum(np.minimum(A[:, 1], B[:, 1]), C[:, 1])
            hi = np.maximum(np.maximum(A[:, 1], B[:, 1]), C[:, 1])
            for m in D.get("marks") or []:
                if m.get("place") != "wing":
                    continue
                x, y, r = m["at"][0], m["at"][1], m["radius"]
                worst = 1e9
                for f in (-0.9, -0.5, 0.0, 0.5, 0.9):
                    yy = y + f * r
                    k = (lo <= yy) & (hi >= yy)
                    xs = np.concatenate([A[k, 0], B[k, 0], C[k, 0]])
                    half = r * math.sqrt(1 - f * f)
                    worst = min(worst, (xs.max() - (x + half)) if len(xs) else -1, ((x - half) - xs.min()) if len(xs) else -1)
                need(worst >= 0.0, "wing marking at y %+.2f wholly on the wing (%.2f m off)" % (y, -worst))
    bad += men_whole(D, name[:-len("Fine")])
    for what in bad:
        log("  FAIL %s: %s" % (name, what))
    return not bad


def summary(D):
    out = []
    for lod in ("near", "far"):
        out.append("%s %d triangles" % (lod, len(D[lod]["triangles"]) // 3))
    return ", ".join(out)


def bring(src_folder, models, names=NAMES, log=print):
    he111 = json.load(open(os.path.join(src_folder, "He111.json"))) if "Stuka" in names else None
    ok = True
    for name in names:
        src = os.path.join(src_folder, name + ".json")
        digest, size = sha(src), os.path.getsize(src)
        want = HANDED[name]
        if (want[0] and digest != want[0]) or size != want[1]:
            log("  FAIL %s.json is not the file handed over (sha256 %s, %d bytes)" % (name, digest, size))
            ok = False
            continue
        text = open(src).read()
        D = json.loads(text)
        said = []
        if name == "Stuka":
            colours, s = mend_coat(D, he111)
            text = put(text, "colours", colours)
            said.append("her coat the He 111's Luftwaffe colours (" + ", ".join(s) + ")")
            marks, s = lay_on_main_wing(D)
            text = put(text, "marks", marks)
            said.append("her wing crosses on her main wing: " + "; ".join(s))
        if name in ("Dauntless", "Kate"):
            marks, s = lay_on_main_wing(D)
            text = put(text, "marks", marks)
            said.append("her wing markings on her main wing, clear of the aileron's hinge: " + "; ".join(s))
        if name == "Lancaster":
            both, s = panel_in_cockpit(D)
            said.append(s)
            text = put(text, "near", both["near"])
            far, s = thin_lancaster_far(dict(D, far=both["far"]))
            text = put(text, "far", far)
            said.append(s)
        # (every one's men: right side out, then the backs of their heads, on the near shape as it now is)
        later = "" if name in SECOND else " (22 December 2026)"
        near, s = men_right_side_out(json.loads(text))
        text = put(text, "near", near)
        said.append(s + later)
        near, s = backs_of_heads(json.loads(text), MODELLED.get(name))
        text = put(text, "near", near)
        said.append(s + later)
        if name == "Sturmovik":
            far, s = rods_for_far_load(D)
            text = put(text, "far", far)
            said.append(s)
        if said:
            about = D["about"] + " Brought into the game by Tools/planes_fine.py (%s): " % ("22 December 2026" if name in SECOND else "15 December 2026") + "; ".join(said) + "."
            text = put_string(text, "about", about)
        Out = json.loads(text)
        # (nothing else changed: every other key the modeller's)
        changed = sorted(k for k in set(D) | set(Out) if D.get(k) != Out.get(k))
        log("  %s.json (sha256 %s...%s) -> %sFine.json: %s; changed: %s" % (name, digest[:8], digest[-6:], name, summary(Out), ", ".join(changed) or "nothing"))
        for s in said:
            log("    " + s)
        ok = check(Out, name + "Fine", log) and ok
        dest = os.path.join(models, name + "Fine.json")
        with open(dest + ".tmp", "w") as f:
            f.write(text)
        os.replace(dest + ".tmp", dest)
    return ok


def strip_shade(text):
    """The file's text without its baked shade (Tools/plane_shade.py bakes it again, over the mended shape)."""
    for lod in ("near", "far"):
        at = text.find('"%s":{' % lod)
        if at >= 0:
            end = text.find("}", at)      # (a shape holds only lists of numbers: its first closing brace is its own)
            text = text[:at] + re.sub(r',"shade":\[[^\]]*\]', "", text[at:end]) + text[end:]
    return text


def mend_men(models, names=PLAIN, log=print):
    """The other files' men mended where the files lie: right side out, the backs of their heads laid in, the baked shade
    taken off (it is baked again after). A file whose men are already whole is left as it is, to the byte."""
    ok = True
    for name in names:
        path = os.path.join(models, name + ".json")
        text = open(path).read()
        D = json.loads(text)
        want = MODELLED.get(name, D["crew"])
        closed, helmets = heads_closed(D)
        wrong = len(inside_out(D))
        if helmets == want and closed == helmets and not wrong:
            log("  %s.json: as it is (%s, whole and right side out)" % (name, "1 man" if want == 1 else "%d men" % want))
            continue
        if helmets != want or closed or not wrong:
            log("  FAIL %s.json: neither as handed over nor mended (%d helmets for %d men, %d heads closed, %d triangles inside out)" % (name, helmets, want, closed, wrong))
            ok = False
            continue
        text = strip_shade(text)
        near, turned = men_right_side_out(json.loads(text))
        text = put(text, "near", near)
        near, backs = backs_of_heads(json.loads(text), want)
        text = put(text, "near", near)
        text = put_string(text, "about", D["about"] + " Her men mended by Tools/planes_fine.py (22 December 2026): %s; %s." % (turned, backs))
        Out = json.loads(text)
        changed = sorted(k for k in set(D) | set(Out) if D.get(k) != Out.get(k))
        bad = men_whole(Out, name)
        log("  %s.json: %s; %s; changed: %s%s" % (name, turned, backs, ", ".join(changed), "".join("; FAIL " + b for b in bad)))
        if bad or changed not in (["about", "far", "near"], ["about", "near"]):      # (a file fresh from the workshop has no shade to strip from its far shape)
            ok = False
            continue
        with open(path + ".tmp", "w") as f:
            f.write(text)
        os.replace(path + ".tmp", path)
    return ok


def main(argv):
    if len(argv) == 2 and argv[0] == "--check":
        ok = True
        for name in NAMES:
            path = os.path.join(argv[1], name + "Fine.json")
            D = json.load(open(path))
            good = check(D, name + "Fine", print)
            print("  %s %sFine.json: %s; shade %s" % ("ok  " if good else "FAIL", name, summary(D),
                                                      "baked" if all("shade" in D[l] for l in ("near", "far")) else "NOT baked (run Tools/plane_shade.py)"))
            ok = ok and good and all("shade" in D[l] for l in ("near", "far"))
        for name in PLAIN:
            D = json.load(open(os.path.join(argv[1], name + ".json")))
            bad = men_whole(D, name)
            for lod in ("near", "far"):
                n = len(D[lod]["paints"])
                if any(len(v) != (3 * n if k in ("points", "facings") else n) for k, v in D[lod].items() if k != "triangles"):
                    bad.append("%s lists one a point" % lod)
                if "shade" not in D[lod]:
                    bad.append("%s shade NOT baked (run Tools/plane_shade.py)" % lod)
            for what in bad:
                print("  FAIL %s: %s" % (name, what))
            print("  %s %s.json: her men (%d) whole and right side out; %s" % ("FAIL" if bad else "ok  ", name, MODELLED.get(name, D["crew"]), summary(D)))
            ok = ok and not bad
        return 0 if ok else 1
    only = [a[len("--only="):] for a in argv if a.startswith("--only=")]
    argv = [a for a in argv if not a.startswith("--only=")]
    if len(argv) == 2 and argv[0] == "--men" and all(n in PLAIN for n in only):
        return 0 if mend_men(argv[1], only or PLAIN) else 1
    if len(argv) == 2 and all(n in NAMES for n in only):
        return 0 if bring(argv[0], argv[1], only or NAMES) else 1
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
