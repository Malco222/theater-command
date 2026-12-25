#!/usr/bin/env python3
"""selfcheck.py: trimwords.py and trimread.py held against launches made up here (no Mac's log is kept in the tree).

The made-up logs have the lines the two readers look for, in the shape the MacBook Air's 5.8.4 writes them: the
plugins mounted (no stamps yet), every library with its path, the asset search's two lines, the engine's last two.
Flown: twice as built, list B taken whole with two plugins that come back and one new warning, list A, a word the
engine did not take, a word cut short, a launch that never stood, a slow one, one that worked at shaders. Run by run.sh with python3 -I.
"""
import io
import os
import subprocess
import sys
import tempfile
from contextlib import redirect_stdout

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import trimread  # noqa: E402
import trimwords  # noqa: E402

FAULTS = []


def hold(what, ok):
    print(('  ok    ' if ok else '  FAULT ') + what)
    if not ok:
        FAULTS.append(what)


def stamp(t):
    ms = int(round(t * 1000))
    return '[2026.12.23-17.%02d.%02d:%03d][  0]' % (ms // 60000 % 60, ms // 1000 % 60, ms % 1000)


def launch(path, names, libs, word='', files=13577, gather=1.7, extra=(), ready=True, slow=1.0):
    """A launch's log: these plugins mounted, their libraries loaded 13 ms apart (the first 36 before the stamps)."""
    out = ['LogInit: Display: Running engine for game: TheaterCommand']
    out += ['LogPluginManager: Mounting Engine plugin ' + n for n in names]
    out.append('LogInit: Command Line: -windowed -nosound ' + word + ' -unattended')
    out.append('LogShaderCompilers: Display: Using 5 local workers for shader compilation')
    rows = [('Core%d' % i, '/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/libUnrealEditor-Core%d.dylib' % i)
            for i in range(173)]
    folder = {v: k for k, v in trimwords.FOLDER.items()}
    for n in names:
        for i in range(libs.get(n, 0)):
            rows.append(('%s%d' % (n, i), '/Users/Shared/Epic Games/UE_5.8/Engine/Plugins/Some/%s/Binaries/Mac/'
                         'libUnrealEditor-%s%d.dylib' % (folder.get(n, n), n, i)))
    rows.append(('TheaterCommand', '/Users/someone/Game/unreal/TheaterCommand/Binaries/Mac/libUnrealEditor-TheaterCommand.dylib'))
    t, seen = 60.0, 0
    for module, lib in rows:
        line = "LogModuleManager: InternalLoadLibrary: '%s' ('%s')" % (module, lib)
        if '/Plugins/' in lib:
            seen += 1
        if '/Plugins/' in lib and seen <= 36:
            out.append(line)
        else:
            out.append(stamp(t) + line)
            t += 0.013 * slow if '/Plugins/' in lib else 0.005
    for line in extra:
        out.append(stamp(t) + line)
    out.append(stamp(t) + 'LogAssetRegistry: Display: FindShardedCacheFiles: 0 via .ref, 0 via migration fallback, 0 total')
    t += gather
    out.append(stamp(t) + 'LogAssetRegistry: AssetRegistryGather time %.4fs: AssetDataDiscovery 0.0000s, AssetDataGather %.4fs, '
               'StoreResults 0.0293s. Wall time 7.5190s.' % (gather, gather))
    out.append('\tNumCachedDirectories 0. NumUncachedDirectories %d. NumCachedFiles 0. NumUncachedFiles %d.' % (files // 7, files))
    if ready:
        out.append(stamp(t) + 'LogInit: Display: Engine is initialized. Leaving FEngineLoop::Init()')
        out.append(stamp(t) + 'LogLoad: (Engine Initialization) Total time: %.2f seconds' % (t - 60.0 + 7.0))
    out.append(stamp(t + 5) + 'LogTheater: Warning: a warning every launch has, 17 of them')
    with open(path, 'w') as f:
        f.write('\n'.join(out) + '\n')


def read(*args):
    buf = io.StringIO()
    with redirect_stdout(buf):
        code = trimread.main(['trimread.py'] + list(args))
    return code, buf.getvalue()


def main():
    names, libs, cost = trimwords.mounted(os.path.join(HERE, 'mounted-5.8.4.txt'))
    print('the lists')
    hold('263 plugins in the list of 23 December, 250 libraries', len(names) == 263 and sum(libs.values()) == 250)
    a, wa = trimwords.word(names, 'A', libs=libs, cost=cost)
    b, wb = trimwords.word(names, 'B', libs=libs, cost=cost)
    ak, _ = trimwords.word(names, 'A', keep_tools=True, libs=libs, cost=cost)
    bl, wbl = trimwords.word(names, 'B', libs=libs, cost=cost, lean=True)
    hold('list A is within list B', set(a) <= set(b))
    hold('no list asks a kept plugin off', not (set(b) & set(trimwords.KEEP)))
    hold('list B leaves in the kept plugins alone', set(names) - set(b) == set(trimwords.KEEP))
    hold('--keep-tools leaves every tool in and nothing else', set(a) - set(ak) == set(trimwords.TOOLS))
    hold('the lean list is list B less the plugins that load no library',
         set(bl) == set(n for n in b if libs[n] > 0) and len(wbl) < trimwords.LONG < len(wb))
    hold('the dearest plugin stands first, one without a library last', b[0] == 'Interchange' and libs[b[-1]] == 0)
    hold('a word is the names with commas and nothing else', wa == '-DisablePlugins=' + ','.join(a) and ' ' not in wb)
    kind = trimwords.foreign()
    hold('no name stands in two places',
         not (set(kind) & set(trimwords.TOOLS)) and not (set(kind) & set(trimwords.KEEP))
         and not (set(trimwords.TOOLS) & set(trimwords.KEEP))
         and len(' '.join(trimwords.FOREIGN.values()).split()) == len(kind))
    hold('every sorted name was mounted on 23 December (none misspelt)',
         all(n in names for n in list(kind) + list(trimwords.TOOLS) + list(trimwords.KEEP)))
    c, _ = trimwords.word(names + ['SomethingNew'], 'A', libs=libs, cost=cost)
    d, _ = trimwords.word(names + ['SomethingNew'], 'B', libs=libs, cost=cost)
    hold('a plugin nobody has sorted is left in by list A and asked off by list B',
         'SomethingNew' not in c and 'SomethingNew' in d)
    e, _ = trimwords.word(names, 'A', also=['Niagara', 'EnhancedInput', 'NotMounted'], libs=libs, cost=cost)
    hold('--also adds a mounted name, never a kept one or one not mounted',
         'Niagara' in e and 'EnhancedInput' not in e and 'NotMounted' not in e)

    with tempfile.TemporaryDirectory() as tmp:
        def at(name):
            return os.path.join(tmp, name + '.log')
        launch(at('built1'), names, libs)
        launch(at('built2'), names, libs, gather=0.55)
        back = ['Niagara', 'RigVM']
        left = [n for n in names if n not in b] + back
        launch(at('b1'), left, libs, word=wb, files=4100, gather=0.4,
               extra=["LogLinker: Warning: Can't find class InterchangeGenericAssetsPipeline in 3 imports"])
        launch(at('b2'), left, libs, word=wb, files=4100, gather=0.45,
               extra=["LogLinker: Warning: Can't find class InterchangeGenericAssetsPipeline in 5 imports"])
        launch(at('a1'), [n for n in names if n not in a], libs, word=wa, files=9000, gather=1.2)
        launch(at('nottaken'), names, libs, word=wb)
        cut = b[:len(b) - 30]
        launch(at('cut'), [n for n in names if n not in cut], libs, word=wb, files=5000)
        launch(at('fell'), left, libs, word=wb, ready=False)
        launch(at('slow'), names, libs, slow=3.0)
        launch(at('shaders'), [n for n in names if n not in a], libs, word=wa, files=9000, extra=[
            'LogShaderCompilers: Display: a line of the shader compiler at work, 212 jobs',
            'LogMaterial: Display: a material made anew'])

        print('the names out of a launch\'s own log')
        n2, l2, c2 = trimwords.mounted(at('built1'))
        hold('the same plugins and libraries as the list', n2 == names and l2 == libs)
        hold('each plugin\'s cost by the stamps (Interchange\'s twelve libraries, 13 ms each)', 140 <= c2['Interchange'] <= 170)
        hold('the four plugins whose folder is called otherwise are found',
             all(l2[n] == libs[n] for n in trimwords.FOLDER.values()))
        out = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'trimwords.py'), '--list', 'B', at('built1')],
                             capture_output=True, text=True)
        hold('trimwords.py run by itself under -I writes the word alone on its first line',
             out.returncode == 0 and set(out.stdout.split('\n')[0][len('-DisablePlugins='):].split(',')) == set(b))

        print('the reader')
        code, text = read('as built=' + at('built1'), 'as built=' + at('built2'),
                          'list B=' + at('b1'), 'list B=' + at('b2'), 'list A=' + at('a1'))
        rows = text.split('\n')
        hold('as built: 263 plugins, 424 libraries, 250 out of plugins, 36 before the stamps',
             'as built (2 launches): 263 plugins mounted, 424 libraries (250 out of plugins)' in text
             and '(36 loaded before the stamps begin)' in rows[0])
        hold('as built: the asset search as the middle of both with least and most',
             'the asset search 13577 files in 1.12 s (0.55 to 1.70)' in rows[0])
        hold('list B: 5 plugins left, 13 libraries out of them (the kept ones\' 4, Niagara\'s 7, RigVM\'s 2)',
             'list B (2 launches): 5 plugins mounted, 187 libraries (13 out of plugins)' in text)
        hold('list B against as built: 237 libraries and 9477 files fewer',
             '237 libraries fewer' in text and '9477 files fewer' in text)
        hold('list B: the two that came back are named, the rest gone',
             'asked off: 260; gone: 258' in text and 'STILL MOUNTED though asked off (2;' in text
             and text.split('STILL MOUNTED')[1].split('\n')[0].endswith(': Niagara RigVM'))
        hold('list B: the new warning is told once, though its number differs between the launches',
             text.count("LogLinker: Warning: Can't find class InterchangeGenericAssetsPipeline in # imports") == 1
             and 'NEW IN ITS LOG (1;' in text)
        hold('a warning every launch has is not new', 'a warning every launch has' not in text)
        hold('list A: nothing new, and the exit says a kind has something to read',
             text.split('list A (1 launch)')[1].count('nothing new in its log') == 1 and code == 1)
        code, text = read('as built=' + at('built1'), 'list A=' + at('a1'))
        hold('a clean list alone ends with 0', code == 0 and 'asked off: 159; gone: 159' in text
             and 'STILL MOUNTED' not in text)
        code, text = read('as built=' + at('built1'), 'list B=' + at('nottaken'))
        hold('a word the engine did not take is said so', 'THE WORD WAS NOT TAKEN' in text and code == 1)
        code, text = read('as built=' + at('built1'), 'list B=' + at('cut'))
        hold('a word cut short: its last thirty names are named as still mounted',
             'STILL MOUNTED though asked off (30;' in text
             and set(text.split('STILL MOUNTED')[1].split('\n')[0].split(': ')[1].split()) == set(b[-30:]))
        code, text = read('as built=' + at('built1'), 'list B=' + at('fell'))
        hold('a launch that never stood is said so and not priced', 'list B: DID NOT START' in text and code == 1
             and 'list B (' not in text)
        code, text = read('as built=' + at('built1'), 'as built=' + at('slow'))
        hold('a slow launch shows in the plugins\' libraries by the stamps',
             "the plugins' libraries 5.56 s (2.78 to 8.35)" in text)
        code, text = read('as built=' + at('built1'), 'list A=' + at('shaders'), 'list A=' + at('a1'))
        hold('a launch that worked at shaders is told apart from one that did not',
             'IT WORKED AT SHADERS in 1 of its 2 launches (the shader compiler wrote 3 lines, as built at most 1)' in text
             and code == 1)
        code, text = read('as built=' + at('built1'), 'list B')
        hold('a launch given without its kind is refused', code == 2)
    print('SELF-CHECK %s: %d fault%s' % ('FAILS' if FAULTS else 'HOLDS', len(FAULTS), '' if len(FAULTS) == 1 else 's'))
    return 1 if FAULTS else 0


if __name__ == '__main__':
    sys.exit(main())
