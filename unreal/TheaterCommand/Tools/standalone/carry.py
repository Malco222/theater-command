#!/usr/bin/env python3
"""carry.py: lays into a finished stand-alone game the files no cook takes along.

A cook prepares Unreal's own assets (.uasset, .umap) and nothing else. This game reads most of what it shows from
plain files: 1,348 of them under Content on 25 December 2026, 2 GB (models, pictures, data, the rules' bundle), 15 of
the repository's own beside the project (src/generated, data/campaign) and one of the project's (the credits).
reaches.py beside this finds them in the code; this lays them where the stand-alone game looks:

    <into>/Content/...                 every file under the project's Content that is no Unreal asset, as it lies
    <into>/Content/Data/Campaign/<f>   the repository's map and campaign data (the game's own rule: a copy there wins)
    <into>/<project file>              what the game reads beside Content (Sounds/Real/credits.json)

    python3 -I carry.py --into <the project's folder inside the app> [--copy] [--dry] [--list <file>]
    (--into is the folder that holds Content/Paks: package.sh finds it. --source/--repo: other trees.)

On the MacBook Air the 2 GB are not copied but CLONED (cp -c, APFS's clonefile): a clone is a second name for the same
blocks and takes no room until one of the two is changed, and the disk has had 1 to 2.5 GB free in December. A clone
needs both on one disk: where they are not, this stops and says so, unless --copy asks for real copies. What the
laying really took of the disk is measured and printed. Nothing is ever taken away from <into>, and nothing under the
project is written. --dry lays nothing and prints what it would. Run with python3 -I. Standard library only.
"""
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # (-I leaves this folder off the path)
sys.dont_write_bytecode = True                                  # (no __pycache__ left in the tree)
import reaches  # noqa: E402

BATCH = 200          # files to one cp, so no command line grows too long


def plan(project, repo, found):
    """Every file to lay: (where it is, where it goes under <into>)."""
    out = []
    content = os.path.join(project, 'Content')
    for folder, dirs, files in os.walk(content):
        dirs.sort()
        rel = os.path.relpath(folder, project)
        for name in sorted(files):
            if name.endswith(reaches.ASSET_KINDS) or name == '.DS_Store':
                continue
            out.append((os.path.join(folder, name), os.path.join(rel, name)))
    have = {to for _src, to in out}
    for folder, name in found['data']:
        to = os.path.join('Content', 'Data', 'Campaign', name)
        if to in have:
            continue                    # (the project's own copy wins today as well, and is laid above)
        out.append((os.path.join(repo, folder, name), to))
        have.add(to)
    for each in reaches.PROJECT_FILES:
        out.append((os.path.join(project, each), each))
    return out


def free_mb(path):
    return shutil.disk_usage(path).free / 1e6


def clone_words():
    """The cp that makes a clone where the disk can: macOS's -c, Linux's --reflink=auto (for the kit's own check)."""
    return ['/bin/cp', '-c'] if sys.platform == 'darwin' else ['cp', '--reflink=auto']


def lay(pairs, into, copy=False, dry=False, say=print):
    """Lays the pairs; returns (files laid, bytes, files that failed)."""
    by_folder = {}
    for src, to in pairs:
        by_folder.setdefault(os.path.dirname(to), []).append(src)
    laid = size = 0
    failed = []
    for folder in sorted(by_folder):
        dest = os.path.join(into, folder)
        srcs = by_folder[folder]
        missing = [s for s in srcs if not os.path.isfile(s)]
        failed += missing
        srcs = [s for s in srcs if s not in missing]
        if dry:
            laid += len(srcs)
            size += sum(os.path.getsize(s) for s in srcs)
            continue
        os.makedirs(dest, exist_ok=True)
        for i in range(0, len(srcs), BATCH):
            part = srcs[i:i + BATCH]
            if copy:
                for s in part:
                    shutil.copy2(s, os.path.join(dest, os.path.basename(s)))
            else:
                done = subprocess.run(clone_words() + part + [dest], capture_output=True, text=True)
                if done.returncode != 0:
                    say('carry.py: cp said: %s' % done.stderr.strip()[:300])
        for s in srcs:
            at = os.path.join(dest, os.path.basename(s))
            if os.path.isfile(at) and os.path.getsize(at) == os.path.getsize(s):
                laid += 1
                size += os.path.getsize(s)
            else:
                failed.append(s)
    return laid, size, failed


def main(argv):
    into = None
    project, repo = reaches.PROJECT, reaches.REPO
    copy = dry = False
    listing = None
    args = list(argv)
    while args:
        a = args.pop(0)
        if a == '--into':
            into = args.pop(0)
        elif a == '--source':
            project = args.pop(0)
        elif a == '--repo':
            repo = args.pop(0)
        elif a == '--copy':
            copy = True
        elif a == '--dry':
            dry = True
        elif a == '--list':
            listing = args.pop(0)
        else:
            sys.stderr.write(__doc__)
            return 2
    if not into:
        sys.stderr.write(__doc__)
        return 2
    if os.path.abspath(into).startswith(os.path.abspath(project) + os.sep) or os.path.abspath(into) == os.path.abspath(project):
        print("carry.py: --into lies inside the project itself (%s): nothing laid. It must be the stand-alone game's own folder." % into)
        return 2
    found = reaches.read(os.path.join(project, 'Source'))
    wrong = reaches.problems(found, repo, project)
    if wrong:
        for line in wrong:
            print(line)
        print('carry.py: reaches.py has no answer for %d reaches: nothing laid' % len(wrong))
        return 1
    pairs = plan(project, repo, found)
    total = sum(os.path.getsize(s) for s, _to in pairs if os.path.isfile(s))
    if not dry:
        if not os.path.isdir(into):
            print('carry.py: there is no folder %s: nothing laid' % into)
            return 1
        if not copy and os.stat(into).st_dev != os.stat(project).st_dev:
            print('carry.py: %s is on another disk than the project, where no clone can be made, and real copies '
                  'would take %.0f MB: nothing laid. Pack onto the project\'s disk, or say --copy.' % (into, total / 1e6))
            return 1
        if copy and free_mb(into) < total / 1e6 + 500:
            print('carry.py: real copies take %.0f MB and %s has %.0f MB free: nothing laid' % (total / 1e6, into, free_mb(into)))
            return 1
    before = free_mb(into) if not dry else 0.0
    laid, size, failed = lay(pairs, into, copy, dry)
    took = before - free_mb(into) if not dry else 0.0
    if listing:
        with open(listing, 'w') as f:
            for _src, to in pairs:
                f.write(to.replace(os.sep, '/') + '\n')
    for s in failed[:20]:
        print('NOT LAID  %s' % s)
    print('carry.py: %s %d of %d files, %.1f MB, into %s%s'
          % ('would lay' if dry else 'laid', laid, len(pairs), size / 1e6, into,
             '' if dry else '; the disk has %.0f MB less than before (%s)' % (took, 'real copies' if copy else 'clones take none where the disk can make them')))
    if not dry and not copy and took > size / 1e6 * 0.5 and size > 50e6:
        print('carry.py: THESE WERE NO CLONES: the laying took room like a copy. This disk makes none (not APFS?).')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
