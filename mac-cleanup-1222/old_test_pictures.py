#!/usr/bin/env python3
"""One clean-up of old test pictures and recordings on Brian's MacBook Air (his card pick of 22 December 2026,
"Yes, delete them once"). Two steps, so that nothing goes that was not on a list first:

  python3 old_test_pictures.py list   LIST.tsv          writes what would go, folder by folder; deletes nothing
  python3 old_test_pictures.py delete LIST.tsv          deletes the files on that list that have not changed since

Only pictures and recordings, only under ~/TC-mac-work, only from before 9 December 2026. Never a backup, a build,
a film, a saved war, a git checkout or a link; those are named at the end as left alone.
"""
import os, re, sys, time

HOME = os.path.expanduser("~")
ROOT = os.environ.get("CLEANUP_ROOT", os.path.join(HOME, "TC-mac-work"))
BEFORE = time.mktime((2026, 12, 9, 0, 0, 0, 0, 0, -1))
KINDS = {".png", ".jpg", ".jpeg", ".bmp", ".tga", ".exr", ".wav", ".m4a", ".aac", ".mp4", ".mov", ".webm"}
KEEP = re.compile(r"backup|binaries|built|bundle|film|final|movie|cut|campaign|saves?$|^content$|^source$|^sounds$"
                  r"|brian|\.app$|\.uasset|^\.git$", re.I)
MOST = 6 * 10**9  # he was told 4 to 5 GB


def look():
    go, left = [], []
    for here, dirs, files in os.walk(ROOT, followlinks=False):
        if here != ROOT and (".git" in dirs or ".git" in files):
            left.append((here, "a git checkout")); dirs[:] = []; continue
        for d in list(dirs):
            p = os.path.join(here, d)
            if os.path.islink(p) or KEEP.search(d):
                left.append((p, "a link" if os.path.islink(p) else "its name")); dirs.remove(d)
        for f in files:
            p = os.path.join(here, f)
            if os.path.islink(p) or os.path.splitext(f)[1].lower() not in KINDS or KEEP.search(os.path.splitext(f)[0]):
                continue
            s = os.stat(p)
            if s.st_mtime < BEFORE and s.st_nlink == 1:
                go.append((p, s.st_size, int(s.st_mtime)))
    return go, left


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ("list", "delete"):
        sys.exit(__doc__)
    if sys.argv[1] == "list":
        go, left = look()
        with open(sys.argv[2], "w") as out:
            for p, size, when in go:
                out.write(f"{size}\t{when}\t{p}\n")
        by = {}
        for p, size, when in go:
            top = os.path.relpath(p, ROOT).split(os.sep)[0]
            n, b, last = by.get(top, (0, 0, 0)); by[top] = (n + 1, b + size, max(last, when))
        for top, (n, b, last) in sorted(by.items(), key=lambda x: -x[1][1]):
            print(f"{b/1e6:9.1f} MB  {n:6d} files  newest {time.strftime('%d %b', time.localtime(last))}  {top}")
        print(f"IN ALL {sum(x[1] for x in go)/1e9:.2f} GB, {len(go)} files, list in {sys.argv[2]}")
        print("Left alone:"); [print(f"  {p} ({why})") for p, why in left]
        return
    rows = [l.rstrip("\n").split("\t", 2) for l in open(sys.argv[2])]
    if sum(int(r[0]) for r in rows) > MOST:
        sys.exit("STOP: the list is over 6 GB, more than Brian was told. Nothing deleted.")
    now = {p: (size, when) for p, size, when in look()[0]}
    gone = freed = kept = 0
    folders = set()
    for size, when, p in rows:
        if now.get(p) != (int(size), int(when)):
            kept += 1; print("changed or protected, kept:", p); continue
        os.remove(p); gone += 1; freed += int(size); folders.add(os.path.dirname(p))
    for d in sorted(folders, key=len, reverse=True):
        while d.startswith(ROOT + os.sep) and not os.listdir(d):
            os.rmdir(d); d = os.path.dirname(d)
    print(f"DELETED {gone} files, {freed/1e9:.2f} GB; kept {kept}")


main()
