#!/usr/bin/env python3
"""Writes the answers of everything the screen asks and the drawing tool leaves out (the 3D table, the battles, the sounds).

stand_ins.py SOURCE-FOLDER OUT.cpp < what the linker misses, one name a line as `nm -C` writes it

Each missing function is looked up in the game's own headers, so it keeps its true signature, and answers with nothing: no
piece, no picture, false, 0. The few in TRUE are taken word for word from the game's own source, because the screen needs
them right and they need no more than the map's data."""
import re
import sys
from pathlib import Path

SRC = Path(sys.argv[1])
TRUE = {
    "Campaign/CampaignMapActor.cpp": ["ACampaignMapActor::MapToWorld", "ACampaignMapActor::WorldToMap", "ACampaignMapActor::WrapX", "ACampaignMapActor::GetWorldHalfExtent", "ACampaignMapActor::GetFlagTexture"],
}


def bare(text):
    """The text without its comments, and without what stands in quotes."""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def block(text, at):
    """From the first { after at to its own }."""
    start = text.index("{", at)
    deep = 0
    for i in range(start, len(text)):
        deep += {"{": 1, "}": -1}.get(text[i], 0)
        if deep == 0:
            return start, i
    return start, len(text)


def parts(text, by=","):
    """Split where nothing is open."""
    out, deep, now = [], 0, ""
    for c in text:
        deep += {"(": 1, "[": 1, "{": 1, "<": 1, ")": -1, "]": -1, "}": -1, ">": -1}.get(c, 0)
        if c == by and deep == 0:
            out.append(now)
            now = ""
        else:
            now += c
    return out + [now] if now.strip() else out


def statements(body):
    """The declarations of a class or a namespace: a body that stands there counts as the end of its statement."""
    out, now, i = [], "", 0
    while i < len(body):
        c = body[i]
        if c == "{":
            _, end = block(body, i)
            if ")" in now and not re.search(r"\b(class|struct|enum|namespace|union)\b", now):
                now = ""  # (written out in the header: nothing to answer for)
            i = end + 1
            continue
        if c == ";":
            out.append(now.strip())
            now = ""
        elif c == ":" and re.search(r"(public|private|protected)\s*$", now):
            now = ""
        else:
            now += c
        i += 1
    return out


headers = {p: bare(p.read_text(encoding="utf-8", errors="ignore")) for p in sorted(SRC.rglob("*.h"))}


def home(name):
    """The header and the inside of a class, a struct or a namespace (all its parts)."""
    found = []
    for path, text in headers.items():
        for m in re.finditer(r"\b(class|struct|namespace)\s+(?:THEATERCOMMAND_API\s+)?" + re.escape(name) + r"\b[^;{()]*\{", text):
            a, b = block(text, m.start())
            found.append((path, m.group(1), text[a + 1 : b]))
    return found


used, out, taken = [], [], set()


def plain(line):
    """A declaration without Unreal's marks before it."""
    return re.sub(r"^\s*(UFUNCTION|UPROPERTY|GENERATED_BODY|GENERATED_UCLASS_BODY)\s*\([^)]*\)\s*", "", line).strip()


def declared(line, func):
    """What a declaration of func takes, gives and says after it; nothing where the line declares something else."""
    d = re.search(r"(?<![\w~])" + re.escape(func) + r"\s*\(", line)
    if not d or line.startswith(("typedef", "using", "friend")):
        return None
    deep, i = 0, d.end() - 1
    for i in range(d.end() - 1, len(line)):
        deep += {"(": 1, ")": -1}.get(line[i], 0)
        if deep == 0:
            break
    takes = [re.sub(r"\s*=.*$", "", p.strip(), flags=re.S) for p in parts(line[d.end() : i])]
    return takes, line[: d.start()], line[i + 1 :]


def answer(whole, takes, gives, const):
    """One empty answer, once."""
    key = (whole, tuple(takes), const)
    if key in taken:
        return
    taken.add(key)
    gives = re.sub(r"\b(virtual|static|explicit|inline|constexpr|FORCEINLINE|THEATERCOMMAND_API)\b", "", gives)
    gives = re.sub(r"\[\[\w+\]\]", "", gives).strip()
    head, tail = f"{whole}({', '.join(takes)})", " const" if const else ""
    if not gives:  # (it makes or ends one)
        out.append(f"{head} {{}}")
    elif gives == "void":
        out.append(f"void {head}{tail} {{}}")
    elif gives.endswith("&"):
        out.append(f"auto {head}{tail} -> {gives}\n{{\n\tstatic std::remove_cvref_t<{gives}> None;\n\treturn None;\n}}")
    else:
        out.append(f"auto {head}{tail} -> {gives} {{ return {'nullptr' if gives.endswith('*') else gives + '()'}; }}")


def use(path):
    if path not in used:
        used.append(path)


def whole_class(name):
    """Every virtual function of a class that its header only declares: without them its table is nowhere."""
    for path, what, body in home(name.split("::")[-1]):
        for line in map(plain, statements(body)):
            if not re.search(r"^virtual\b|\boverride\b", line) or re.search(r"=\s*(0|default)\s*$", line):
                continue
            func = re.search(r"(~?\w+)\s*\(", line).group(1)
            takes, gives, after = declared(line, func)
            answer(f"{name}::{func}", takes, gives, bool(re.search(r"\bconst\b", after)))
        use(path)
        break


def true_body(whole, real):
    if whole in taken:
        return
    taken.add(whole)
    text = (SRC / real).read_text(encoding="utf-8")
    at = re.search(r"^[^\n;]*\b" + re.escape(whole) + r"\([^;{]*\n\{", text, re.M)
    out.append(text[at.start() : text.index("\n}\n", at.start()) + 2])


def one(name):
    """The answer to one missing name; false where no header declares it."""
    m = re.match(r"((?:\w+::)*)(~?\w+)(?:\[abi:cxx11\])?(\(.*\))?( const)?$", name)
    if not m:
        return False
    scope, func, args, const = m.group(1)[:-2], m.group(2), m.group(3), bool(m.group(4))
    whole = f"{scope}::{func}"
    real = next((f for f, names in TRUE.items() if whole in names), None)
    if real:
        true_body(whole, real)
        return True
    for path, what, body in home(scope.split("::")[-1]):
        done = False
        for line in map(plain, statements(body)):
            if args is None:
                d = re.match(r"(?:static|extern)\s+(.*?)\b" + re.escape(func) + r"\s*(?:=.*)?$", line, re.S)
                if d:
                    out.append(f"{d.group(1).strip()} {whole};")
                    done = True
                    break
                continue
            d = declared(line, func)
            asked = [p for p in parts(args[1:-1]) if p.strip()]
            if d and len(d[0]) == len(asked) and bool(re.search(r"\bconst\b", d[2])) == const:
                answer(whole, d[0], d[1], const)
                done = True
        if done:
            use(path)
            return True
    return False


for want in sorted({line.strip() for line in sys.stdin if "::" in line or " for " in line}):
    table = re.match(r"(?:vtable|typeinfo) for ([\w:]+)$", want)
    if table:
        whole_class(table.group(1))
    elif not one(want):
        sys.stderr.write(f"not found: {want}\n")

text = "// Written by stand_ins.py: never by hand.\n" + "".join(f'#include "{p.relative_to(SRC).as_posix()}"\n' for p in used)
text += '#include "Campaign/CampaignFlags.h"\n#include "Things.h"\n#include "TheaterCommand.h"\n' + "\n".join(out) + "\n"
Path(sys.argv[2]).write_text(text, encoding="utf-8")
print(f"{len(out)} answers from {len(used)} headers")
