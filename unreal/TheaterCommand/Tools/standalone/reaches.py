#!/usr/bin/env python3
"""reaches.py: every place the game's own code reaches for a file or an asset, and what a stand-alone game needs of it.

Why (25 December 2026). Every Mac build so far runs the game inside Unreal's editor program (UnrealEditor ... -game):
the Play icon does, and so does every test. A stand-alone game (Unreal calls it packaged and cooked) is the same code
built as a program of its own, with its assets prepared once instead of at every launch. What that would save on the
MacBook Air is for the Mac to say (README.md beside this); what it NEEDS can be read here, without a Mac: a stand-alone
game has only what was put into it, so everything the code reaches for by a path must be known and carried along.

    python3 -I reaches.py                     the whole list, for reading
    python3 -I reaches.py --check             the same, and exit 1 on a reach this kit does not know how to carry
    python3 -I reaches.py --engine-assets     the engine's own assets the code names, one a line (for the cook)
    python3 -I reaches.py --disk <engine>     (on the Mac) which named assets are not on this disk yet
    python3 -I reaches.py --cooked <folder>   (on the Mac, after a cook) which named assets the cook left out
    python3 -I reaches.py --source <Source> --repo <repository>     other trees than the one this file lies in

What it reads out of Source/ (C++ only, comments and all: a path in a comment is counted too, which errs to the safe
side):
  assets by name     TEXT("/Game/...") and TEXT("/Engine/...") handed to LoadObject and its like. A cook follows what
                     the start map refers to, and this game's map refers to almost nothing: its assets are asked for
                     by name from C++. So the cook must be told to take all of /Game (-CookAll) and the handful of
                     the engine's own that are named (package.sh does both and then looks whether they came out).
  loose files        everything under FPaths::ProjectContentDir() that is no Unreal asset (models, pictures, data,
                     the rules' bundle): a cook does not take those, carry.py copies them into the finished app.
  the repository     FCampaignMapData::ResolveDataFile reads <repository>/src/generated and data/campaign unless a
                     copy lies in Content/Data/Campaign, "which a packaged game" needs (its own words): carried there.
  the other roots    FPaths::ProjectDir, ProjectIntermediateDir, EngineContentDir: each use is known by its file
                     below, with what becomes of it. A use this list does not know is a NEW REACH.
  kept things        FPaths::ProjectSavedDir (saved wars, options, field notes): listed, so that a trial can be given
                     a COPY of them and never the player's own (run.sh).
  the Mac's own      system files and programs named outright (/usr/bin/say and so on): they are there either way.
  modules by name    FModuleManager's LoadModule("X"): the editor's program has every module as a library on the disk,
                     a game's program only those something depends on.
  the editor's ways  WITH_EDITOR, IsRunningGame, UE_BUILD_SHIPPING, "UnrealEditor": where the code already knows
                     which kind of program it is. Code under #if !WITH_EDITOR has never been compiled on the Mac: it
                     is the first place to look when the stand-alone build does not compile.
Run with python3 -I. Standard library only.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(HERE))                      # unreal/TheaterCommand
SOURCE = os.path.join(PROJECT, 'Source')
REPO = os.path.dirname(os.path.dirname(PROJECT))                      # the repository's root

# FPaths functions that only work on a path somebody else chose.
NEUTRAL = {'FileExists', 'DirectoryExists', 'Combine', 'GetCleanFilename', 'GetBaseFilename', 'GetExtension', 'GetPath',
           'GetPathLeaf', 'IsRelative', 'ConvertRelativePathToFull', 'SetExtension', 'ChangeExtension', 'Split',
           'NormalizeFilename', 'NormalizeDirectoryName', 'MakePathRelativeTo', 'CollapseRelativeDirectories',
           'MakeValidFileName', 'MakeStandardFilename', 'RemoveDuplicateSlashes', 'IsSamePath', 'ValidatePath'}
# The roots this kit knows what to do with.
ROOTS = {
    'ProjectContentDir': 'carried: Unreal assets by the cook, everything else by carry.py',
    'ProjectSavedDir': "written by the game: the trial's own folder (run.sh), never the player's",
    'ProjectDir': 'each use known by its file, below',
    'ProjectIntermediateDir': 'each use known by its file, below',
    'EngineContentDir': 'each use known by its file, below',
}
# Every known use of a root other than Content and Saved: file (under Source/TheaterCommand), root, how many, what of it.
OUTSIDE = [
    ('Campaign/CampaignMapData.cpp', 'ProjectDir', 1,
     "the repository's map and campaign data where Content/Data/Campaign holds no copy: carry.py lays the copies"),
    ('Campaign/CampaignHUD.cpp', 'ProjectDir', 1, 'Sounds/Real/credits.json (the credits page): carried'),
    ('Battle/SeaBattleLive.cpp', 'ProjectDir', 2,
     "a sea fight's file named on the launch line, relative to the project: test flights only, not carried"),
    ('Battle/SeaBattle.cpp', 'ProjectDir', 1,
     "a sea fight's file named on the launch line, relative to the project: test flights only, not carried"),
    ('Rules/RulesHost.cpp', 'ProjectIntermediateDir', 1,
     "Rules/doorway.js, WRITTEN at every start for the rules' helper: a stand-alone game must be able to write there, "
     'or the rules run inside the game (standread.py says which)'),
    ('Battle/LandBattleScreen.cpp', 'EngineContentDir', 2, "the engine's Slate fonts: Unreal stages them with any game that uses Slate"),
    ('Battle/AirBattleScreen.cpp', 'EngineContentDir', 2, "the engine's Slate fonts: Unreal stages them with any game that uses Slate"),
    ('Campaign/BargainLayer.cpp', 'EngineContentDir', 1, "the engine's Slate fonts: Unreal stages them with any game that uses Slate"),
    ('Campaign/WarTable.cpp', 'EngineContentDir', 1, "the engine's Slate fonts: Unreal stages them with any game that uses Slate"),
    ('Campaign/CampaignHUD.cpp', 'EngineContentDir', 2, "the engine's Slate fonts: Unreal stages them with any game that uses Slate"),
]
# The engine's own files those uses name (run.sh looks for them in the finished app).
ENGINE_FILES = ['Slate/Fonts/Roboto-Regular.ttf', 'Slate/Fonts/DroidSansFallback.ttf']
# Files of the project, outside Content, that the game reads and a stand-alone game must have at the same place.
PROJECT_FILES = ['Sounds/Real/credits.json']
# The Mac's own files and programs the code names outright.
SYSTEM = {
    '/System/Library/Frameworks/JavaScriptCore.framework/Versions/Current/Helpers/jsc': "the rules' helper",
    '/System/Library/Frameworks/JavaScriptCore.framework/Helpers/jsc': "the rules' helper, its older place",
    '/System/Library/Fonts/Supplemental/PTSerif.ttc': 'a system font',
    '/usr/bin/say': "the narrator's voice",
    '/usr/bin/pmset': 'whether the Mac is in low power mode',
    '/bin/ps': 'whether another copy of the game runs',
}

# Modules the code loads by their name. A game's program holds only the modules something depends on.
MODULES = {'ImageWrapper': "the engine itself depends on it (reading and writing pictures), so a game's program has it"}

FPATHS = re.compile(r'FPaths::([A-Za-z]+)\s*\(')
TEXTLIT = re.compile(r'TEXT\("((?:[^"\\]|\\.)*)"\)')
ASSET = re.compile(r'TEXT\("(/(Game|Engine|Script)/[^" ]*)"\)')                  # (a sentence that begins with a path is no path)
BYNAME = re.compile(r'(?:LoadModule\w*|GetModule\w*|IsModuleLoaded)(?:<[^>]*>)?\(\s*(?:TEXT\()?"(\w+)"')
ABSOLUTE = re.compile(r'TEXT\("(/(?:System|usr|bin|sbin|Library|Users|tmp|var|private|Applications|opt|Volumes)/[^"]*)"\)')
EDITOR = re.compile(r'\b(WITH_EDITOR|WITH_EDITORONLY_DATA|GIsEditor|IsRunningGame|IsRunningCommandlet|UE_BUILD_SHIPPING|UE_EDITOR)\b|(UnrealEditor)')
NOT_EDITOR = re.compile(r'^\s*#\s*if\s+!\s*WITH_EDITOR\b|^\s*#\s*ifndef\s+WITH_EDITOR\b', re.M)
ASSET_KINDS = ('.uasset', '.umap', '.uexp', '.ubulk', '.uptnl')


def sources(source):
    out = []
    for folder, _dirs, files in os.walk(source):
        for name in sorted(files):
            if name.endswith(('.cpp', '.h', '.inl', '.mm')):
                out.append(os.path.join(folder, name))
    return sorted(out)


def short(path, source):
    rel = os.path.relpath(path, source).replace(os.sep, '/')
    return rel.split('/', 1)[1] if '/' in rel else rel            # without the module's own folder


def call_text(text, at):
    """The text of a call's brackets, from the opening bracket at text[at-1] to its match."""
    depth, i = 1, at
    while i < len(text) and depth:
        c = text[i]
        if c == '"':                                              # step over a string
            i += 1
            while i < len(text) and text[i] != '"':
                i += 2 if text[i] == '\\' else 1
        elif c == '(':
            depth += 1
        elif c == ')':
            depth -= 1
        i += 1
    return text[at:i - 1]


def statement(text, at):
    """From a place in the text to the end of its statement (the next ';' outside a string), at most 600 letters."""
    i = at
    while i < len(text) and i - at < 600:
        c = text[i]
        if c == '"':
            i += 1
            while i < len(text) and text[i] != '"':
                i += 2 if text[i] == '\\' else 1
        elif c == ';':
            break
        i += 1
    return text[at:i]


def read(source=SOURCE):
    """Everything the sources reach for."""
    found = {
        'files': 0, 'roots': {}, 'unknown_roots': [], 'outside': {}, 'content': {}, 'saved': {}, 'data': [],
        'game': {}, 'engine': {}, 'script': {}, 'system': {}, 'editor': {}, 'never_compiled': [], 'modules': {},
    }
    for path in sources(source):
        with open(path, errors='replace') as f:
            text = f.read()
        found['files'] += 1
        name = short(path, source)
        for m in FPATHS.finditer(text):
            fn = m.group(1)
            if fn in NEUTRAL:
                continue
            line = text.count('\n', 0, m.start()) + 1
            found['roots'][fn] = found['roots'].get(fn, 0) + 1
            if fn not in ROOTS:
                found['unknown_roots'].append((name, line, fn))
            elif fn in ('ProjectDir', 'ProjectIntermediateDir', 'EngineContentDir'):
                found['outside'].setdefault((name, fn), []).append(line)
            else:
                lits = TEXTLIT.findall(statement(text, m.end()))
                first = lits[0].split('/')[0] if lits else '(a name worked out as it runs)'
                book = found['content'] if fn == 'ProjectContentDir' else found['saved']
                if fn == 'ProjectSavedDir':
                    first = '/'.join(lits[:2]) if lits else first
                book[first] = book.get(first, 0) + 1
        at = 0
        while True:
            at = text.find('ResolveDataFile(', at)
            if at < 0:
                break
            at += len('ResolveDataFile(')
            lits = TEXTLIT.findall(call_text(text, at))
            if len(lits) >= 2:                                     # (the declaration and the definition have none)
                for each in lits[:-1]:
                    if (lits[-1], each) not in found['data']:
                        found['data'].append((lits[-1], each))
        for m in ASSET.finditer(text):
            book = found[m.group(2).lower()]
            book.setdefault(m.group(1), []).append(name)
        for m in ABSOLUTE.finditer(text):
            found['system'].setdefault(m.group(1), []).append(name)
        for m in BYNAME.finditer(text):
            found['modules'].setdefault(m.group(1), []).append(name)
        for m in EDITOR.finditer(text):
            word = m.group(1) or m.group(2)
            found['editor'].setdefault(word, {})
            found['editor'][word][name] = found['editor'][word].get(name, 0) + 1
        for m in NOT_EDITOR.finditer(text):
            found['never_compiled'].append((name, text.count('\n', 0, m.start()) + 1))
    found['data'].sort()
    return found


def packages(book, whole=True):
    """The packages of a book of object paths: /Engine/BasicShapes/Cube.Cube is the package /Engine/BasicShapes/Cube."""
    out = []
    for path in sorted(book):
        if '%' in path or path.endswith('/') or path.endswith('_'):
            continue                                               # a name finished as the game runs
        package = path.split('.')[0]
        if package not in out:
            out.append(package)
    return out


def folders(book):
    """The folders a book of /Game paths names, with how many names each."""
    out = {}
    for path in book:
        cut = path.split('%')[0]
        folder = cut.rsplit('/', 1)[0] if '/' in cut[1:] else cut
        out[folder] = out.get(folder, 0) + 1
    return out


def problems(found, repo=REPO, project=None):
    """What stops a pack: a reach this kit has no answer for."""
    project = project or os.path.join(repo, 'unreal', 'TheaterCommand')
    out = []
    for name, line, fn in found['unknown_roots']:
        out.append('NEW ROOT  FPaths::%s in %s:%d: say in reaches.py what a stand-alone game does about it' % (fn, name, line))
    known = {(f, r): n for f, r, n, _why in OUTSIDE}
    for (name, fn), lines in sorted(found['outside'].items()):
        if len(lines) > known.get((name, fn), 0):
            out.append('NEW REACH  FPaths::%s in %s (lines %s; %d known): a stand-alone game has no project folder '
                       'around it. Carry the file (carry.py, PROJECT_FILES) or say in OUTSIDE why it is not needed'
                       % (fn, name, ', '.join(str(n) for n in lines), known.get((name, fn), 0)))
    for path in sorted(found['system']):
        if path not in SYSTEM:
            out.append("NEW SYSTEM FILE  %s (%s): say in SYSTEM what it is" % (path, ', '.join(sorted(set(found['system'][path])))))
    for module in sorted(found['modules']):
        if module not in MODULES:
            out.append("NEW MODULE BY NAME  %s (%s): a game's program holds a module only if something depends on it. "
                       "Name it in TheaterCommand.Build.cs, and say in MODULES why a game has it" % (module, ', '.join(sorted(set(found['modules'][module])))))
    seen = {}
    for folder, each in found['data']:
        if each in seen and seen[each] != folder:
            out.append('TWO FILES OF ONE NAME  %s in %s and in %s: both would land in Content/Data/Campaign' % (each, seen[each], folder))
        seen[each] = folder
        if not os.path.isfile(os.path.join(repo, folder, each)):
            out.append('NOT IN THE REPOSITORY  %s/%s, which ResolveDataFile asks for' % (folder, each))
    for each in PROJECT_FILES:
        if not os.path.isfile(os.path.join(project, each)):
            out.append('NOT IN THE PROJECT  %s, which the game reads beside Content' % each)
    return out


def on_disk(found, project, engine):
    """(on the Mac) Named assets that are not on this disk: the Play icon's first run makes most of the game's."""
    missing = []
    for package in packages(found['game']):
        rel = package[len('/Game/'):]
        if not any(os.path.isfile(os.path.join(project, 'Content', rel + kind)) for kind in ('.uasset', '.umap')):
            missing.append(package)
    for package in packages(found['engine']):
        rel = package[len('/Engine/'):]
        if engine and not os.path.isfile(os.path.join(engine, 'Engine', 'Content', rel + '.uasset')):
            missing.append(package)
    return missing


def cooked(found, folder):
    """(after a cook) Named assets the cook left out of <folder> (Saved/Cooked/Mac): Engine/Content/... and <Project>/Content/..."""
    missing = []
    tops = [d for d in sorted(os.listdir(folder)) if os.path.isdir(os.path.join(folder, d, 'Content'))] if os.path.isdir(folder) else []
    for package in packages(found['engine']):
        rel = package[len('/Engine/'):]
        if not os.path.isfile(os.path.join(folder, 'Engine', 'Content', rel + '.uasset')):
            missing.append(package)
    for package in packages(found['game']):
        rel = package[len('/Game/'):]
        if not any(os.path.isfile(os.path.join(folder, top, 'Content', rel + kind))
                   for top in tops if top != 'Engine' for kind in ('.uasset', '.umap')):
            missing.append(package)
    return missing


def loose(project):
    """How much of Content is no Unreal asset: files and bytes by its top folders."""
    out = {}
    content = os.path.join(project, 'Content')
    for folder, _dirs, files in os.walk(content):
        top = os.path.relpath(folder, content).split(os.sep)[0]
        for name in files:
            if name.endswith(ASSET_KINDS) or name == '.DS_Store':
                continue
            n, size = out.get(top, (0, 0))
            out[top] = (n + 1, size + os.path.getsize(os.path.join(folder, name)))
    return out


def report(found, repo, project):
    say = print
    say('reaches.py: %d source files read' % found['files'])
    say('')
    say('ASSETS ASKED FOR BY NAME (the cook must be told: the start map refers to none of them)')
    game = folders(found['game'])
    say('  the game\'s own, %d names in %d folders (all of /Game is cooked, -CookAll):' % (len(found['game']), len(game)))
    for folder in sorted(game):
        say('    %-44s %3d' % (folder, game[folder]))
    say("  the engine's own, %d (named to the cook one by one; package.sh looks whether each came out):" % len(packages(found['engine'])))
    for package in packages(found['engine']):
        say('    %s' % package)
    say('')
    say('LOOSE FILES UNDER Content (no cook takes them; carry.py lays them into the finished app)')
    sizes = loose(project)
    for top in sorted(sizes, key=lambda t: -sizes[t][1]):
        say('    %-14s %6d files %8.1f MB' % (top, sizes[top][0], sizes[top][1] / 1e6))
    say('    %-14s %6d files %8.1f MB in all' % ('', sum(v[0] for v in sizes.values()), sum(v[1] for v in sizes.values()) / 1e6))
    say('  first folders the code names under Content: %s' % ', '.join('%s (%d)' % (k, v) for k, v in sorted(found['content'].items(), key=lambda kv: -kv[1])))
    say('')
    say("THE REPOSITORY'S OWN DATA (read beside the project today; a copy in Content/Data/Campaign wins where it lies)")
    for folder, each in found['data']:
        at = os.path.join(repo, folder, each)
        say('    %-16s %-28s %s' % (folder, each, ('%.1f MB' % (os.path.getsize(at) / 1e6)) if os.path.isfile(at) else 'NOT THERE'))
    say('')
    say('OTHER ROOTS')
    notes = {(f, r): (n, why) for f, r, n, why in OUTSIDE}
    for (name, fn), lines in sorted(found['outside'].items()):
        n, why = notes.get((name, fn), (0, 'NOT KNOWN TO THIS KIT'))
        say('    %-30s %-22s x%d  %s' % (name, fn, len(lines), why))
    say('')
    say("KEPT THINGS (FPaths::ProjectSavedDir; a trial gets its own folder and at most a copy of the player's)")
    for first in sorted(found['saved']):
        say('    Saved/%-40s x%d' % (first, found['saved'][first]))
    say('')
    say("THE MAC'S OWN FILES AND PROGRAMS")
    for path in sorted(found['system']):
        say('    %-84s %s' % (path, SYSTEM.get(path, 'NOT KNOWN TO THIS KIT')))
    say('')
    say('MODULES LOADED BY THEIR NAME')
    for module in sorted(found['modules']):
        say('    %-22s %s' % (module, MODULES.get(module, 'NOT KNOWN TO THIS KIT')))
    say('')
    say('WHERE THE CODE KNOWS WHICH KIND OF PROGRAM IT IS')
    for word in sorted(found['editor']):
        files = found['editor'][word]
        say('    %-22s %s' % (word, ', '.join('%s (%d)' % (k, v) for k, v in sorted(files.items()))))
    if found['never_compiled']:
        say('  never compiled on the Mac so far (#if !WITH_EDITOR): %s' % ', '.join('%s:%d' % x for x in found['never_compiled']))
    say('')


def main(argv):
    source, repo, project = SOURCE, REPO, PROJECT
    check = engine_assets = False
    disk = cook = None
    args = list(argv)
    while args:
        a = args.pop(0)
        if a == '--source':
            source = args.pop(0)
        elif a == '--repo':
            repo = args.pop(0)
            project = os.path.join(repo, 'unreal', 'TheaterCommand')
        elif a == '--check':
            check = True
        elif a == '--engine-assets':
            engine_assets = True
        elif a == '--disk':
            disk = args.pop(0)
        elif a == '--cooked':
            cook = args.pop(0)
        else:
            sys.stderr.write(__doc__)
            return 2
    found = read(source)
    if engine_assets:
        print('\n'.join(packages(found['engine'])))
        return 0
    if disk is not None:
        missing = on_disk(found, project, disk)
        for package in missing:
            print('NOT ON THIS DISK  %s' % package)
        print('reaches.py: %d of the %d assets named outright are not on this disk%s'
              % (len(missing), len(packages(found['game'])) + len(packages(found['engine'])),
                 ' (the Play icon makes the materials, the music and the sounds at its first run)' if missing else ''))
        return 1 if missing else 0
    if cook is not None:
        missing = cooked(found, cook)
        for package in missing:
            print('NOT COOKED  %s' % package)
        print('reaches.py: %d of the %d assets named outright are not in %s' % (len(missing), len(packages(found['game'])) + len(packages(found['engine'])), cook))
        return 1 if missing else 0
    report(found, repo, project)
    wrong = problems(found, repo, project)
    for line in wrong:
        print(line)
    print('reaches.py: %s' % ('%d reaches this kit has no answer for' % len(wrong) if wrong else 'every reach is known'))
    return 1 if (check and wrong) else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
