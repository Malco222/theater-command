"""A paint made a second time, without the parts that come to nothing where it is laid (waste, 26 December 2026; Brian: "i dont want
to compromise the graphics but finding ways to make it run smoother").

The chip works out every sum of a paint at every point it covers, also those that a number the game sets, or a picture it
hands in, has made nought: nothing in a paint is stepped over. Where that is known before the paint is made, the sums can be
left out of it. This makes such a leaner paint out of the builder of the whole one, whose lines stay as they are: build_content.py's
builder is run once more with its nodes only written down (Pad), what is known is carried through them (reach), and what is left is
laid as a material of its own (lay). So a change to the whole paint is in the leaner one as soon as both are made again.

What may be known (known_numbers, known_pictures):
- a number (a scalar or a vector parameter) that the game leaves at one value on the ground the leaner paint is for;
- what a picture handed in holds there: for each of its four parts the least and the greatest. Several such boxes may be given, for
  a picture of which each point lies in one box or another.
The caller answers for both: the game lays the leaner paint only where they hold (Campaign/PlainLand.h checks it).

What is left out, and nothing else:
- a sum, of any kind this file knows, whose answer is one number whatever the point (nought times a picture);
- a sum that hands one of its sides on as it is (times one, plus nought, all of the one or of the other);
- a sum written down twice.
A node of a kind this file does not know is laid as it was, with all that goes into it. No number is changed, none rounded, no
picture read at another place. Tools/plain_land/paint_test.py works both paints out beside each other.
"""

import math
import sys

ANY = (-math.inf, math.inf)
WIDE = {"WorldPosition": 3, "VertexNormalWS": 3, "PixelNormalWS": 3, "CameraVectorWS": 3, "TextureCoordinate": 2, "Panner": 2, "VertexColor": 4,
        "PixelDepth": 1, "Time": 1}


class Node:
    """One node of the whole paint, written down and not made."""

    def __init__(self, kind, x, y):
        self.kind, self.x, self.y = kind, x, y
        self.short = kind.__name__.replace("MaterialExpression", "")
        self.settings, self.wires = {}, {}  # (a wire: the node it comes from, and which of its outputs)

    def set_editor_property(self, name, value):
        self.settings[name] = value

    def get_editor_property(self, name):
        return self.settings[name]

    def get_name(self):
        return self.short


class Sheet:
    """The material the builder believes it is making."""

    def __init__(self):
        self.settings, self.outputs = {}, {}

    def set_editor_property(self, name, value):
        self.settings[name] = value


class Pad:
    """Stands in for unreal.MaterialEditingLibrary while the builder runs: writes down what it is told, and makes nothing. (Anything
    else a builder may ask of the library is not here, and stops the run: better no leaner paint than a wrong one.)"""

    def __init__(self):
        self.sheet = None

    def new_material(self, _name):
        if self.sheet is not None:
            raise RuntimeError("a builder that makes two materials cannot be made again leaner")
        self.sheet = Sheet()
        return self.sheet

    def create_material_expression(self, material, kind, x, y):
        self._mine(material)
        return Node(kind, x, y)

    def connect_material_expressions(self, source, output, target, target_input):
        target.wires[target_input] = (source, output)
        return True

    def connect_material_property(self, source, output, prop):
        self.sheet.outputs[prop] = (source, output)
        return True

    def finish(self, material):
        self._mine(material)

    def _mine(self, material):
        if material is not self.sheet:
            raise RuntimeError("a node for another material than the builder's own")


def write_down(tools, build):
    """Runs a builder of build_content.py (tools: that script's own names) with a Pad in the library's place."""
    pad = Pad()
    kept = {name: tools[name] for name in ("mel", "new_material", "finish")}
    tools.update(mel=pad, new_material=pad.new_material, finish=pad.finish)
    try:
        build()
    finally:
        tools.update(kept)
    if pad.sheet is None or not pad.sheet.outputs:
        raise RuntimeError("the builder made no material")
    return pad.sheet


# ---- What each node can come to ----------------------------------------------------------------------------------------------

def _times(a, b):
    ends = [0.0 if x == 0.0 or y == 0.0 else x * y for x in a for y in b]
    return min(ends), max(ends)


def _plus(a, b):
    return a[0] + b[0], a[1] + b[1]


def _held(v):
    return min(max(v, 0.0), 1.0)


def _pairs(a, b):
    """The parts of two sides side by side; a side of one part counts for each part of the other. None if they do not fit."""
    most = max(len(a), len(b))
    if len(a) not in (1, most) or len(b) not in (1, most):
        return None
    return list(zip(a * most if len(a) == 1 else a, b * most if len(b) == 1 else b))


class Reach:
    """The least and the greatest that each part of a node can come to, with what is known; None where this file cannot say."""

    def __init__(self, numbers, pictures):
        self.numbers, self.pictures, self.said = numbers, pictures, {}

    def wire(self, wire):
        source, out = wire
        parts = self.node(source)
        if parts is None:
            return None
        if out in ("R", "G", "B", "A"):
            at = "RGBA".index(out)
            return [parts[at]] if len(parts) > at else None
        if out == "RGB" or (out == "" and len(parts) == 4):  # (a picture's own output is its colour; its fourth part is asked for by name)
            return parts[:3] if len(parts) >= 3 else None
        return parts if out == "" else None

    def node(self, n):
        if id(n) not in self.said:
            self.said[id(n)] = self._work(n)
        return self.said[id(n)]

    def side(self, n, pin, unwired):
        if pin in n.wires:
            return self.wire(n.wires[pin])
        value = float(n.settings.get("const_" + pin.lower(), unwired))
        return [(value, value)]

    def _work(self, n):
        kind, own = n.short, n.settings
        if kind == "Constant":
            return [(float(own.get("r", 0.0)),) * 2]
        if kind == "Constant2Vector":
            return [(float(own.get("r", 0.0)),) * 2, (float(own.get("g", 0.0)),) * 2]
        if kind == "Constant3Vector":
            return [ANY] * 3
        if kind in ("ScalarParameter", "VectorParameter"):
            known = self.numbers.get(own["parameter_name"])
            if known is None:
                return [ANY] * (1 if kind == "ScalarParameter" else 4)
            return [(float(v),) * 2 for v in (known if isinstance(known, (tuple, list)) else (known,))]
        if kind == "TextureSampleParameter2D":
            return list(self.pictures.get(own["parameter_name"], [ANY] * 4))
        if kind in ("Multiply", "Add", "Min", "Max", "DotProduct", "LinearInterpolate", "Divide", "AppendVector"):
            unwired = (1.0, 2.0) if kind == "Divide" else (0.0, 1.0)
            a, b = self.side(n, "A", unwired[0]), self.side(n, "B", unwired[1])
            if a is None or b is None:
                return None
            if kind == "AppendVector":
                return a + b
            both = _pairs(a, b)
            if both is None:
                return None
            if kind == "Multiply":
                return [_times(x, y) for x, y in both]
            if kind == "Add":
                return [_plus(x, y) for x, y in both]
            if kind == "Min":
                return [(min(x[0], y[0]), min(x[1], y[1])) for x, y in both]
            if kind == "Max":
                return [(max(x[0], y[0]), max(x[1], y[1])) for x, y in both]
            if kind == "DotProduct":
                each = [_times(x, y) for x, y in both]
                return [(sum(e[0] for e in each), sum(e[1] for e in each))]
            if kind == "Divide":
                return [(0.0, 0.0) if x == (0.0, 0.0) and (y[0] > 0.0 or y[1] < 0.0) else ANY for x, y in both]
            share = self.side(n, "Alpha", 0.5)
            mixed = None if share is None else _pairs(both, share)
            if mixed is None:
                return None
            answers = []
            for (x, y), t in mixed:
                if t == (0.0, 0.0):
                    answers.append(x)
                elif t == (1.0, 1.0):
                    answers.append(y)
                else:
                    answers.append((min(x[0], y[0]), max(x[1], y[1])) if t[0] >= 0.0 and t[1] <= 1.0 else ANY)
            return answers
        if "" in n.wires:
            one = self.wire(n.wires[""])
            if one is None:
                return None
            if kind == "Saturate":
                return [(_held(a), _held(b)) for a, b in one]
            if kind == "OneMinus":
                return [(1.0 - b, 1.0 - a) for a, b in one]
            if kind == "Abs":
                return [(0.0 if a <= 0.0 <= b else min(abs(a), abs(b)), max(abs(a), abs(b))) for a, b in one]
            if kind == "ComponentMask":
                whole = self.node(n.wires[""][0]) if n.wires[""][1] == "" else one  # (a mask may ask for a colour's fourth part)
                try:
                    return [whole[at] for at, c in enumerate("rgba") if own.get(c)]
                except IndexError:
                    return None
            if kind in ("Frac", "Floor", "Sine", "SquareRoot"):
                least = {"Frac": (0.0, 1.0), "Sine": (-1.0, 1.0), "SquareRoot": (0.0, math.inf)}.get(kind, ANY)
                return [(0.0, 0.0) if part == (0.0, 0.0) else least for part in one]
            if kind in ("DDX", "DDY"):
                return [(0.0, 0.0) if a == b else ANY for a, b in one]
            if kind == "Normalize":
                return [(-1.0, 1.0)] * len(one)
        if kind in WIDE:
            return [ANY] * WIDE[kind]
        return None


def united(boxes, wire):
    """What a wire can come to over all the boxes (one or another of which holds at each point)."""
    each = [box.wire(wire) for box in boxes]
    if any(e is None for e in each) or len({len(e) for e in each}) != 1:
        return None
    return [(min(part[0] for part in parts), max(part[1] for part in parts)) for parts in zip(*each)]


# ---- What is left --------------------------------------------------------------------------------------------------------------

def _one_number(parts):
    return parts is not None and all(a == b and math.isfinite(a) for a, b in parts)


def _all(parts, value):
    return parts is not None and all(part == (value, value) for part in parts)


class Lay:
    """Lays what is left in the real library, each node once."""

    def __init__(self, tools, material, boxes):
        self.tools, self.material, self.boxes = tools, material, boxes
        self.laid, self.alike, self.count = {}, {}, 0

    def reach(self, wire):
        return united(self.boxes, wire)

    def follow(self, wire):
        """The wire that carries the same numbers with the fewest sums between, and its number where it is one alone."""
        while True:
            parts = self.reach(wire)
            if _one_number(parts):
                return None, [a for a, _ in parts]
            n, out = wire
            on = self._handed_on(n) if out == "" else None
            if on is None:
                return wire, None
            wire = on

    def _handed_on(self, n):
        """The side that a sum hands on as it is, if it does."""
        if n.short not in ("Multiply", "Add", "LinearInterpolate"):
            return None
        def side(pin, unwired):
            if pin in n.wires:
                return self.reach(n.wires[pin])
            value = float(n.settings.get("const_" + pin.lower(), unwired))
            return [(value, value)]
        a, b = side("A", 0.0), side("B", 1.0)
        if a is None or b is None:
            return None
        whole = max(len(a), len(b))
        if n.short == "LinearInterpolate":
            share = side("Alpha", 0.5)
            if share is None or len(share) not in (1, whole):
                return None
            kept = "A" if _all(share, 0.0) else "B" if _all(share, 1.0) else None
        else:
            idle = 1.0 if n.short == "Multiply" else 0.0
            kept = "A" if _all(b, idle) else "B" if _all(a, idle) else None
        # (only a side as wide as the answer: one number handed on for three would be another kind of value)
        if kept is None or kept not in n.wires or len(a if kept == "A" else b) != whole:
            return None
        source, out = n.wires[kept]
        if out == "" and self.boxes[0].node(source) is not None and len(self.boxes[0].node(source)) == 4:
            return source, "RGB"
        return n.wires[kept]

    def number(self, values):
        """A node that holds a number, or two or three side by side."""
        unreal, node = self.tools["unreal"], self.tools["node"]
        key = ("number", tuple(values))
        if key not in self.alike:
            if len(values) == 1:
                made = node(self.material, unreal.MaterialExpressionConstant, 0, 0, r=values[0])
            elif len(values) == 2:
                made = node(self.material, unreal.MaterialExpressionConstant2Vector, 0, 0, r=values[0], g=values[1])
            elif len(values) == 3:
                made = node(self.material, unreal.MaterialExpressionConstant3Vector, 0, 0, constant=unreal.LinearColor(values[0], values[1], values[2], 1.0))
            else:
                raise RuntimeError(f"a number of {len(values)} parts")
            self.alike[key] = made
        return self.alike[key]

    def wire(self, wire):
        """Lays all a wire needs; the node made, and which of its outputs."""
        kept, values = self.follow(wire)
        if kept is None:
            return self.number(values), ""
        return self.node(kept[0]), kept[1]

    def node(self, n):
        if id(n) in self.laid:
            return self.laid[id(n)]
        settings = dict(n.settings)
        wires = {}
        for pin, wire in n.wires.items():
            wires[pin] = self.wire(wire)
        key = (n.short, tuple(sorted((k, repr(v)) for k, v in settings.items())), tuple(sorted((pin, id(made), out) for pin, (made, out) in wires.items())))
        if key not in self.alike:
            made = self.tools["node"](self.material, n.kind, n.x, n.y, **settings)
            for pin, (source, out) in wires.items():
                self.tools["connect"](source, out, made, pin)
            self.alike[key] = made
            self.count += 1
        self.laid[id(n)] = self.alike[key]
        return self.laid[id(n)]


def make(tools, build, name, known_numbers, known_pictures=({},)):
    """Makes the material `name`: what `build` makes, without what comes to nothing with the numbers and the pictures known.
    known_numbers {parameter: value or four values}; known_pictures one or more {picture: [(least, greatest) for red, green, blue
    and alpha]}: at each point one of them holds. (tools: build_content.py's globals().)"""
    whole = write_down(tools, build)
    boxes = [Reach(known_numbers, pictures) for pictures in known_pictures]
    material = tools["new_material"](name)
    for key, value in whole.settings.items():
        material.set_editor_property(key, value)
    lay = Lay(tools, material, boxes)
    deep = sys.getrecursionlimit()
    sys.setrecursionlimit(max(deep, 20000))  # (a paint's longest chain is over a hundred nodes, and each is several calls deep here)
    try:
        for prop, wire in whole.outputs.items():
            source, out = lay.wire(wire)
            tools["to_property"](source, out, prop)
    finally:
        sys.setrecursionlimit(deep)
    tools["finish"](material)
    return lay.count
