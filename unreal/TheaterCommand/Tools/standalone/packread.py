#!/usr/bin/env python3
"""packread.py: what Unreal's tools said while package.sh compiled or packed the game, in a page instead of a log.

    python3 -I packread.py compile <compile.log>
    python3 -I packread.py pack <pack.log>

compile: the compiler's errors by file, the names it did not know (the first compile of the game target meets code
that only ever compiled inside the editor: a name the editor's program has and a game has not shows here), and what
the build tool itself refused (a word on its line it does not take).
pack: whether the cook and the stage ended well, how many packages were cooked, how long each part took, and every
kind of error or of a named thing that was not found, once (numbers taken for the same).
It judges nothing by itself; package.sh stops on the tools' own verdict. Run with python3 -I. Standard library only.
"""
import os
import re
import sys

CLANG = re.compile(r'^(?P<file>[^:\s][^:]*):(?P<line>\d+):\d+: (?P<kind>fatal error|error): (?P<what>.*)$')
NAME = re.compile(r"(?:no member named|use of undeclared identifier|unknown type name|no type named|no template named|"
                  r"undeclared identifier|cannot find symbol|no matching (?:member )?function for call to) '([^']+)'(?: in '([^']+)')?")
TOOL = re.compile(r"(?i)\b(unknown argument|invalid argument|unhandled exception|is not a valid|could not find|couldn't find|"
                  r"not found|unable to|ERROR:|error [A-Z]+\d+|BUILD FAILED|AutomationException|ExitCode=[1-9])")
SHOWN = 30


def plain(line):
    line = re.sub(r'^\[[^\]]*\]\[ *\d+\]', '', line)
    line = re.sub(r'0x[0-9A-Fa-f]+', '#', line)
    line = re.sub(r'\d+(?:\.\d+)?', '#', line)
    return re.sub(r'\s+', ' ', line).strip()


def lines_of(path):
    with open(path, errors='replace') as f:
        return f.read().split('\n')


def compile_page(path):
    lines = lines_of(path)
    by_file, names, seen, first = {}, {}, set(), []
    for line in lines:
        m = CLANG.match(line.strip())
        if not m:
            continue
        name = os.path.basename(m.group('file'))
        by_file[name] = by_file.get(name, 0) + 1
        n = NAME.search(m.group('what'))
        if n:
            key = n.group(1) + (' (of %s)' % n.group(2) if n.group(2) else '')
            names.setdefault(key, set()).add(name)
        if plain(m.group('what')) not in seen and len(first) < SHOWN:
            seen.add(plain(m.group('what')))
            first.append('%s:%s: %s' % (name, m.group('line'), m.group('what')))
    tool = []
    for line in lines:
        if TOOL.search(line) and not CLANG.match(line.strip()) and plain(line) not in tool:
            tool.append(plain(line))
    total = sum(by_file.values())
    print('packread.py: the compile of the game target (%s)' % path)
    if not total and not tool:
        took = [line.strip() for line in lines if 'Total execution time' in line or 'Total time in' in line]
        print('  no error in it%s' % ('; ' + took[-1] if took else ''))
        return 0
    if total:
        print('  %d errors in %d files:' % (total, len(by_file)))
        for name in sorted(by_file, key=lambda k: -by_file[k]):
            print('    %-34s %d' % (name, by_file[name]))
    if names:
        print("  names the game's build does not know (in the editor's they exist: guard them with #if WITH_EDITOR, or find the game's own way):")
        for key in sorted(names):
            print('    %-50s in %s' % (key, ', '.join(sorted(names[key]))))
    if first:
        print('  each kind of error once:')
        for line in first:
            print('    ' + line[:230])
    if tool and not total:
        print('  the build tool itself said:')
        for line in tool[:SHOWN]:
            print('    ' + line[:230])
    return 1


COOKED = re.compile(r'Cooked packages (\d+) Packages Remain (\d+) Total (\d+)')
TOOK = re.compile(r'\b(Build|Cook|Stage|Package|Archive) command time: ([\d.]+) s')
TROUBLE = re.compile(r"(?i)(\bError\b|Unable to find package|could not find|couldn't find|not found|failed to|missing|"
                     r"unknown (?:argument|parameter|command)|BUILD FAILED|AutomationException)")
CALM = re.compile(r'(?i)(0 error|error summary|warning/error|Errors: 0|-ignorecookerrors|errors\.|IgnoreErrors|LogInit: Display: (?:Success|Failure) - \d+ error)')


def pack_page(path):
    lines = lines_of(path)
    text = '\n'.join(lines)
    cooked = COOKED.findall(text)
    print('packread.py: the cook and the stage (%s)' % path)
    if cooked:
        done, left, total = cooked[-1]
        print('  cooked %s of %s packages%s' % (done, total, '' if left == '0' else ', %s LEFT UNCOOKED' % left))
    else:
        print('  no line says how many packages were cooked (no cook ran, or this engine words it otherwise)')
    for what, took in TOOK.findall(text):
        print('  %s: %s s' % (what.lower(), took))
    verdict = 'BUILD SUCCESSFUL' in text
    failed = 'BUILD FAILED' in text or re.search(r'ExitCode=[1-9]', text)
    print('  its own verdict: %s' % ('BUILD SUCCESSFUL' if verdict and not failed else 'BUILD FAILED' if failed else 'none said (it did not end, or was cut off)'))
    kinds, count = [], {}
    for line in lines:
        if TROUBLE.search(line) and not CALM.search(line):
            p = plain(line)
            count[p] = count.get(p, 0) + 1
            if p not in kinds:
                kinds.append(p)
    if kinds:
        print('  each kind of trouble once (%d kinds, %d lines):' % (len(kinds), sum(count.values())))
        for p in kinds[:SHOWN]:
            print('    %4dx %s' % (count[p], p[:220]))
        if len(kinds) > SHOWN:
            print('    ... and %d kinds more' % (len(kinds) - SHOWN))
    return 0 if verdict and not failed else 1


def main(argv):
    if len(argv) != 2 or argv[0] not in ('compile', 'pack') or not os.path.isfile(argv[1]):
        sys.stderr.write(__doc__)
        return 2
    return compile_page(argv[1]) if argv[0] == 'compile' else pack_page(argv[1])


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
