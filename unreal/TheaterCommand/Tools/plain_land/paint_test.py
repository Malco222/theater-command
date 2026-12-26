"""The plainer forms of the campaign map's land give M_Land's numbers exactly (build_content.py, PLAIN_LANDS, made by
Tools/plain_paint.py out of build_land itself, 26 December 2026; tc.Speed.PlainLand, Campaign/PlainLand.h; Brian: "i dont want to
compromise the graphics but finding ways to make it run smoother").

M_Land is the heaviest paint in the game: it works out the New World's square fields, the painted rivers, the tropics' canopy and
more at every point of the map, where a number or a picture has made them nought. This test builds the forms through graph_pin.py's
stand-in engine and works each out beside M_Land on made-up points of land:
- each output the same to one part in a million million, whatever else the map shows: every other number (paper, fog, night, snow,
  wet, the sky, the fields' strength...) as made, at nought, at one and at chance, every other picture at chance;
- the pictures that a form is laid by hold what they may: every pair of bytes that is no square, every mark that is no mark, the
  nearest ones often;
- the test can tell: each number and picture told otherwise than the form was made for changes M_Land's picture;
- the material's own settings are the same, and a form has no number and no picture that M_Land lacks, nor another as it is made;
- the tool itself: M_Land made again with numbers known at random, thirty times over, is M_Land still;
- what each form saves.
Usage (from the project, TheaterCommand): python3 -I -B Tools/plain_land/paint_test.py
"""

import importlib.util
import os
import runpy
import sys

import numpy as np

sys.dont_write_bytecode = True

HERE = os.path.dirname(os.path.abspath(__file__))
WAVES = os.path.join(os.path.dirname(HERE), "sea_waves")
SAME = 1e-12
WHOLE = "M_Land"
FREE = ("Constant", "Constant2Vector", "Constant3Vector", "ScalarParameter", "VectorParameter", "ComponentMask", "AppendVector", "TextureCoordinate", "WorldPosition",
        "ScreenPosition")


def load(name, folder):
    spec = importlib.util.spec_from_file_location(name, os.path.join(folder, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


fields = load("field_paint_test", WAVES)  # (its Paint works a graph out; the land's own nodes are added below)
PIXELS = fields.PIXELS


class Land(fields.Paint):
    """A form of the land, worked out on points where some pictures hold given numbers."""

    def lay(self, given, pictures):
        self.pictures = pictures
        return self.work_out(given)

    def work(self, n):
        kind, props, wires = n["kind"].replace("MaterialExpression", ""), n["props"], n["inputs"]
        one = self.read((wires[""]["from"], wires[""]["out"])) if "" in wires else None
        if kind == "Frac":
            return one - np.floor(one)
        if kind == "Floor":
            return np.floor(one)
        if kind == "Sine":
            return np.sin(2.0 * np.pi * one)
        if kind == "SquareRoot":
            return np.sqrt(np.maximum(one, 0.0))
        if kind == "ComponentMask" and wires[""]["out"] == "":
            return self.node(wires[""]["from"])[:, [k for k, c in enumerate("rgba") if props.get(c)]]
        if kind in ("DDX", "DDY"):  # (how much its input changes to the next point: here to another, so nought where it is the same everywhere)
            return np.roll(one, 1 if kind == "DDX" else 7, 0) - one
        if kind == "LinearInterpolate" and "Alpha" in wires:  # (all of the other side is the other side to the last bit, or a Frac behind it could turn a rounding into a whole step)
            share = self.read((wires["Alpha"]["from"], wires["Alpha"]["out"]))
            other = self.read((wires["B"]["from"], wires["B"]["out"])) if "B" in wires else np.full((1, 1), float(props.get("const_b", 1.0)))
            return np.where(share == 1.0, other, super().work(n))
        if kind == "ScreenPosition":
            return fields.chance("screen", [], 2)
        if kind == "TextureSampleParameter2D" and props["parameter_name"] in self.pictures:
            return self.pictures[props["parameter_name"]]
        return super().work(n)


def bill(data):
    """How many sums and how many pictures a graph asks for at a point; what depends on the game's numbers alone is worked out once
    for all of them, and costs a point nothing."""
    nodes = {n["id"]: n for n in data["nodes"]}
    lasting = {}

    def lasts(name):
        if name not in lasting:
            n = nodes[name]
            kind = n["kind"].replace("MaterialExpression", "")
            lasting[name] = not kind.startswith("TextureSample") and kind not in ("WorldPosition", "TextureCoordinate", "ScreenPosition", "Panner") and \
                all(lasts(w["from"]) for w in n["inputs"].values())
        return lasting[name]

    kinds = [n["kind"].replace("MaterialExpression", "") for n in nodes.values() if not lasts(n["id"])]
    reads = sum(k.startswith("TextureSample") for k in kinds)
    return sum(k not in FREE and not k.startswith("TextureSample") for k in kinds), reads


def as_made(paint):
    given = {}
    for name, node in paint.numbers().items():
        value = node["props"].get("default_value", 0.0)
        given[name] = tuple(value["args"]) if isinstance(value, dict) else value
    return given


def numbers_at(rng, made, go):
    """Every number of the paint: as made, and then nought, one, or at chance about it."""
    if go == 0:
        return dict(made)
    given = {}
    for name, value in made.items():
        value = np.atleast_1d(np.array(value, float))
        how = rng.integers(4)
        value = value if how == 0 else np.full(value.shape, float(how - 1)) if how < 3 else np.where(value == 0.0, rng.uniform(0.0, 1.0, value.shape), value * rng.uniform(0.3, 2.0, value.shape))
        given[name] = tuple(value) if value.size > 1 else float(value[0])
    return given


def bytes_of(columns):
    return np.stack(columns, 1) / 255.0


def lies(rng, form):
    """The picture of the fields' lie at the points: nearest, so whole bytes. Any pair but "no turn", the ones beside it often."""
    red, green = rng.integers(0, 256, PIXELS), rng.integers(0, 256, PIXELS)
    red[: PIXELS // 4], green[: PIXELS // 4] = 255, rng.integers(129, 256, PIXELS // 4)
    red[:32], green[:32] = 255, 129
    red[32:64], green[32:64] = 254, 128
    square = (red == 255) & (green < 129)
    if form != "M_PlainLandWide":
        red[square] = 254
    else:
        red[:PIXELS // 8], green[:PIXELS // 8] = 255, 128
    alpha = np.full(PIXELS, 255) if form == "M_PlainLandHome" else rng.integers(0, 256, PIXELS)
    return bytes_of([red, green, rng.integers(0, 256, PIXELS), alpha])


def reliefs(rng):
    """The hills' shading, its alpha the wash's boost: smoothed between points, so anything up to the greatest byte of no mark."""
    alpha = rng.uniform(0.0, 114.0, PIXELS)
    alpha[:64] = 114.0
    return np.concatenate([rng.uniform(0.0, 1.0, (PIXELS, 3)), alpha[:, None] / 255.0], 1)


def apart(one, other):
    return max(float(np.abs(one[o] - other[o]).max()) for o in one)


def main():
    pin = fields.load_pin()
    checks = pin.Checks()
    fake = pin.load_fake("land")
    sys.modules["unreal"] = fake
    os.environ["TC_REBUILD"] = "all"
    os.environ["TC_SKY_NODES"] = "1"  # (the weather as nodes, which can be worked out here; that its text gives the same is Tools/map_sky's to say)
    built = runpy.run_path(pin.BUILD, run_name="__main__")
    made = {a._asset[0]: pin.canonical(fake, a) for a in fake.ASSETS}
    whole = Land(made[WHOLE])
    ours = as_made(whole)
    asked_whole = {n["props"]["parameter_name"] for n in made[WHOLE]["nodes"] if "Texture" in n["kind"] and "parameter_name" in n["props"]}
    sums, reads = bill(made[WHOLE])
    print(f"  {WHOLE:18s} {sums:3d} sums, {reads:2d} pictures")
    checks.check(set(built["PLAIN_LANDS"]) == {"M_PlainLandHome", "M_PlainLandPlots", "M_PlainLandWide"}, "the forms are the three this test knows the ground of")
    dry = np.tile(np.array([1.0, 1.0, 0.0, 0.0]), (PIXELS, 1))
    for name, (known, _) in built["PLAIN_LANDS"].items():
        checks.check(name in made, f"{name} is made by build_content.py")
        if name not in made:
            continue
        form = Land(made[name])
        checks.check(made[name]["properties"] == made[WHOLE]["properties"] and set(form.outputs) == set(whole.outputs), f"{name}: its own settings and outputs are {WHOLE}'s")
        kept, all_of_them = form.numbers(), whole.numbers()
        checks.check(set(kept) <= set(all_of_them) and all(kept[k]["props"] == all_of_them[k]["props"] for k in kept), f"{name}: every number is one of {WHOLE}'s, as it is made there")
        checks.check(not set(known) & set(kept), f"{name}: no number it was made for can be told otherwise")
        asked = {n["props"]["parameter_name"] for n in made[name]["nodes"] if "Texture" in n["kind"] and "parameter_name" in n["props"]}
        checks.check(asked <= asked_whole, f"{name}: every picture is one of {WHOLE}'s")
        home = name == "M_PlainLandHome"
        rng = np.random.default_rng(1939)
        worst, seen = 0.0, {}
        for go in range(30):
            given = {**numbers_at(rng, ours, go), **known}
            pictures = {"Lie": lies(rng, name), "Relief": reliefs(rng), **({"Wet": dry, "WetInk": dry} if home else {})}
            was, now = whole.lay(given, pictures), form.lay(given, pictures)
            worst = max(worst, apart(was, now))
            # (what each thing left out does where it is otherwise)
            if go % 4 == 0:
                told = {number: ({**given, number: tuple([0.01] * 4) if isinstance(value, tuple) else 1.0}, pictures) for number, value in known.items()}
                marked = pictures["Relief"].copy()
                marked[:, 3] = 0.5 + 0.5 * marked[:, 3]
                told["the mark of a blue country"] = (given, {**pictures, "Relief": marked})
                if name != "M_PlainLandWide":
                    square = pictures["Lie"].copy()
                    square[:, :2] = (1.0, 128.0 / 255.0)
                    told["square fields"] = (given, {**pictures, "Lie": square})
                if home:
                    tropic = pictures["Lie"].copy()
                    tropic[:, 3] = rng.uniform(0.0, 1.0, PIXELS)
                    told["another canopy"] = (given, {**pictures, "Lie": tropic})
                    told["painted waters"] = (given, {k: v for k, v in pictures.items() if k not in ("Wet", "WetInk")})
                for what, (other, shown) in told.items():
                    seen[what] = max(seen.get(what, 0.0), apart(whole.lay(other, shown), form.lay(other, shown)))
        checks.check(worst <= SAME, f"{name}: the same picture on {PIXELS} points of land, thirty times over (at most {worst:.1e} apart)")
        for what, much in seen.items():
            checks.check(much > 1e-2, f"{name}: the test can tell where it is not so: {what} ({much:.2g})")
        if home:  # (the last row of Europe's sheet: another canopy, and no wood near it. The tree-tops in the detail's picture, which
            # break a wood's edge and throw a copse out beyond it, are 0.57 at the most: CampaignTextures::MakeGroundDetail)
            bare = 0.0
            for go in range(8):
                given = {**numbers_at(rng, ours, go), **{number: ours[number] for number in ("WoodsRag", "WoodsRagBroad", "WoodsLift", "WoodsSharp")}, **known}
                pictures = {"Lie": lies(rng, WHOLE), "Relief": reliefs(rng), "Wet": dry, "WetInk": dry,
                            "Ground": np.concatenate([rng.uniform(0.0, 1.0, (PIXELS, 3)), np.zeros((PIXELS, 1))], 1), "Detail": rng.uniform(0.0, 1.0, (PIXELS, 4)) * (1.0, 0.57, 1.0, 1.0)}
                pictures["Lie"][:, :2] = lies(rng, name)[:, :2]
                bare = max(bare, apart(whole.lay(given, pictures), form.lay(given, pictures)))
            checks.check(bare <= SAME, f"{name}: where no wood stands, whatever canopy the ground would have (at most {bare:.1e} apart)")
        form_sums, form_reads = bill(made[name])
        checks.check(form_sums < sums and form_reads < reads, f"{name} asks less of the chip")
        print(f"  {name:18s} {form_sums:3d} sums, {form_reads:2d} pictures, at most {worst:.1e} apart")
    # The tool, on this paint, with numbers known at random.
    rng = np.random.default_rng(1945)
    plain = runpy.run_path(os.path.join(os.path.dirname(HERE), "plain_paint.py"))
    names = sorted(ours)
    worst, least = 0.0, sums
    for go in range(30):
        known = {}
        for number in rng.choice(names, 24, replace=False):
            value = float(rng.integers(2)) if rng.integers(4) else 0.37
            known[str(number)] = (value,) * 4 if isinstance(ours[number], tuple) else value
        plain["make"](built["build_land"].__globals__, built["build_land"], f"M_Try{go}", known)
        tried = pin.canonical(fake, fake.ASSETS[-1])
        given = {**numbers_at(rng, ours, 1 + go), **known}
        pictures = {"Lie": lies(rng, "M_PlainLandWide")}
        worst = max(worst, apart(whole.lay(given, pictures), Land(tried).lay(given, pictures)))
        least = min(least, bill(tried)[0])
    checks.check(worst <= SAME, f"{WHOLE} made again with 24 numbers known at random, thirty times over: the same picture (at most {worst:.1e} apart)")
    checks.check(least < sums, "and some of them with less to work out")
    print(f"  made again with 24 numbers known at random, thirty times over: at most {worst:.1e} apart, {least} sums at the least")
    print(f"plain_land paint: {checks.count} checks, {len(checks.failed)} failed")
    return 1 if checks.failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
