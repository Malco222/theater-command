#!/usr/bin/env python3
"""memmarks.py: what one long sitting of the game leaves of the Mac's memory, second by second and war by war. IT ONLY READS.

Why (25 December 2026, asked by the thread that hunts waste in the whole game). In a sitting on the whole world the
memory the game holds climbs from about 7 GB to about 13 GB over the first wars opened and then stays level. The game's
own log cannot say what the level is: its figure leaves out every page the Mac has squeezed. The Mac counts a program
three ways, and together they tell: the footprint (all that is the program's own, squeezed pages and the graphics
memory with them), what of it lies in memory uncompressed, and the squeezed rest.

    memmarks.py watch <the flight's log> <out.tsv> <seconds at most> [<process id whose end ends the watch>] [parts]
    memmarks.py table <out.tsv> [<the flight's log>]

watch waits for the log to appear (an hour at most), finds the game by the log's own path in its launch words and then
notes, beside the flight:
  own    every second: footprint, resident, wired and the most the footprint has been, in MB (proc_pid_rusage, a call
         that any program may make about its own user's programs; it neither stops nor touches the game)
  mark   the log's lines that matter: the table built, a war opened or begun, a month ended, a clear-out
  look   6 s after a war is opened: one look of top (footprint and squeezed) and vm_stat (the whole Mac)
  parts  only with that word at the end, every 20 s at most, and only where the Mac's developer mode is on already
         (DevToolsSecurity -status), so that no window can ask for a password: the list of what the memory is (graphics,
         heap, files) by the Mac's tool footprint. It walks through all of the game's memory, so never beside a flight
         whose frames count
It ends with the game, with the process named, or after the seconds given.

table prints a line for every war opened: the footprint, resident and squeezed memory once the war had settled, against
the line before it, and the game's own figure from its log beside them.
"""
import ctypes
import os
import re
import signal
import subprocess
import sys
import time
from datetime import datetime, timezone

MB = 1024.0 * 1024.0
LOG_WAIT = 3600.0    # (s: how long the log may take to appear)
SETTLED = 6.0        # (s after a war is opened: the look)
MARKS = (
    ('table', re.compile(r'Campaign table built in')),
    ('war', re.compile(r'Steps: \d+ \(line \d+\) (?:load|start) (.*?): DID')),
    ('month', re.compile(r'Speed: the rules took [\d.]+ ms over endMonth')),
    ('clear-out', re.compile(r"Speed: the engine's clear-out is asked for")),
)
STAMP = re.compile(r'^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):(\d{3})\]')
HOLDS = re.compile(r'the game holding (\d+) MB')
# proc_pid_rusage's answer (struct rusage_info_v4 of sys/resource.h): 16 bytes of name, then whole numbers of 8 bytes.
FIELDS = {'wired': 5, 'resident': 6, 'footprint': 7, 'most': 28}

stop = False


def halt(*_):
    global stop
    stop = True


def alive(pid):
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except OSError:
        return True
    return True


def run(words, limit=6.0):
    """A command's text, or None where the machine has no such command or it fails."""
    try:
        r = subprocess.run(words, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=limit)
    except (OSError, subprocess.SubprocessError):
        return None
    return r.stdout.decode('utf-8', 'replace') if r.returncode == 0 else None


def own_memory():
    """A function pid -> {field: MB}, or None where the machine has not got the call."""
    try:
        call = ctypes.CDLL(os.environ.get('TC_LIBPROC', '/usr/lib/libproc.dylib')).proc_pid_rusage  # (another only in a rehearsal away from a Mac)
    except (OSError, AttributeError):
        return None
    room = (ctypes.c_uint64 * 128)()

    def read(pid):
        if call(ctypes.c_int(pid), ctypes.c_int(4), ctypes.byref(room)) != 0:
            return None
        return {name: room[2 + at] / MB for name, at in FIELDS.items()}
    return read


def game_of(log):
    """The process whose launch words name this log (-abslog=...), or 0."""
    # (two -o: the Mac's ps takes all that follows an "=" for a heading, a comma and the next column too)
    text = run(['ps', '-axww', '-o', 'pid=', '-o', 'command=']) or ''
    for line in text.splitlines():
        pid, _, words = line.strip().partition(' ')
        if '-abslog=' + log in words and pid.isdigit() and int(pid) != os.getpid():
            return int(pid)
    return 0


def on_one_line(text, most=1500):
    return re.sub(r'\s*\n\s*', ' | ', text.strip()).replace('\t', ' ')[:most]


def watch(log, path, limit, parent, parts_too):
    signal.signal(signal.SIGTERM, halt)
    signal.signal(signal.SIGINT, halt)
    log = os.path.abspath(log)
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    ends = time.monotonic() + LOG_WAIT
    pid = 0
    while not stop and not pid and time.monotonic() < ends and (not parent or alive(parent)):
        if os.path.exists(log):
            pid = game_of(log)
        if not pid:
            time.sleep(1.0)
    if not pid:
        return 1
    memory = own_memory()
    # (asked once, and only read: "Developer mode is currently enabled." or "... disabled.")
    may_list = parts_too and 'enabled' in (run(['DevToolsSecurity', '-status']) or '')
    with open(path, 'w', encoding='utf-8') as out:
        def note(kind, text):
            out.write('%.1f\t%s\t%s\n' % (time.time(), kind, text))
            out.flush()
        out.write('# memmarks 1: the memory of process %d beside %s (read only)\n' % (pid, os.path.basename(log)))
        out.write('# %s; %s\n' % ('its own count every second' if memory else 'no proc_pid_rusage here: only the looks of top', 'the list of parts too' if may_list else 'no list of parts (not asked for, or the Mac\'s developer mode is off)'))
        ends, looks, listed = time.monotonic() + limit, [], 0.0
        with open(log, encoding='utf-8', errors='replace') as follow:
            rest = ''
            while not stop and time.monotonic() < ends and alive(pid) and (not parent or alive(parent)):
                second = time.monotonic()
                got = memory(pid) if memory else None
                if memory and not got:
                    break  # (it has ended, and its parent has not yet taken note)
                if got:
                    note('own', ';'.join('%s=%.0f' % kv for kv in got.items()))
                rest += follow.read()
                *whole, rest = rest.split('\n')
                for line in whole:
                    for name, what in MARKS:
                        m = what.search(line)
                        if m:
                            note('mark', '%s %s' % (name, m[1] if what.groups else ''))
                            if name in ('table', 'war'):
                                looks.append(second + SETTLED)
                if looks and second >= looks[0]:
                    looks = [x for x in looks if x > second]
                    top = run(['top', '-l', '1', '-pid', str(pid), '-stats', 'pid,mem,cmprs,purg'])
                    if top:
                        note('look', 'top ' + on_one_line('\n'.join(top.strip().splitlines()[-2:])))  # (its heading and the game's row)
                    whole_mac = run(['vm_stat'])
                    if whole_mac:
                        note('look', 'vm_stat ' + on_one_line(whole_mac))
                    if may_list and second - listed > 20.0:
                        listed = second
                        parts = run(['footprint', '-p', str(pid)], 20.0)
                        note('parts', on_one_line(parts, 6000) if parts else 'footprint gave no answer')
                time.sleep(max(0.0, 1.0 - (time.monotonic() - second)))
        note('end', 'the game ended' if not alive(pid) or (memory and not memory(pid)) else 'the watch ended first')
    return 0


def megabytes(word):
    """top's own way of writing a size: 9216M+, 11G, 512K."""
    m = re.match(r'^([\d.]+)([BKMG])', word)
    return float(m[1]) * {'B': 1 / MB, 'K': 1 / 1024.0, 'M': 1.0, 'G': 1024.0}[m[2]] if m else None


def table(path, log=None):
    rows = []
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if not line.startswith('#'):
                t, kind, text = line.rstrip('\n').split('\t', 2)
                rows.append((float(t), kind, text))
    holds = []  # (the game's own figure, at the log's times, UTC)
    if log and os.path.exists(log):
        with open(log, encoding='utf-8', errors='replace') as f:
            for line in f:
                m, h = STAMP.match(line), HOLDS.search(line)
                if m and h:
                    holds.append((datetime.strptime(m[1], '%Y.%m.%d-%H.%M.%S').replace(tzinfo=timezone.utc).timestamp(), int(h[1])))
    own = [(t, {k: float(v) for k, v in (kv.split('=') for kv in text.split(';'))}) for t, kind, text in rows if kind == 'own']
    wars = [(t, text) for t, kind, text in rows if kind == 'mark' and text.split()[0] in ('table', 'war')]
    print('%s: %d readings, %d wars opened' % (os.path.basename(path), len(own), sum(1 for _, x in wars if x.startswith('war'))))
    if not own:
        print('  no reading of the game\'s own memory in it: see its looks of top')
    print('  MB once settled, %.0f s after it opened       footprint  (more than before)  in memory  squeezed (top)  wired  the game\'s own figure' % SETTLED)
    before = None
    for i, (t, text) in enumerate(wars):
        until = wars[i + 1][0] if i + 1 < len(wars) else float('inf')
        after = [r for u, r in own if t + SETTLED - 1 <= u <= min(until, t + SETTLED + 3)] or [r for u, r in own if t <= u < until][-1:]
        if not after:
            continue
        mid = after[len(after) // 2]
        squeezed = next((megabytes(w[2]) for w in (x[4:].split(' | ')[-1].split() for u, kind, x in rows if kind == 'look' and x.startswith('top ') and t <= u < until) if len(w) > 2), None)
        told = next((mb for u, mb in holds if t <= u < until), None)
        name = 'the table, no war yet' if text.startswith('table') else text[4:].strip()
        print('  %-44s %7.0f  %18s  %9.0f  %14s  %5.0f  %s' % (name[:44], mid['footprint'], '' if before is None else '%+.0f' % (mid['footprint'] - before), mid['resident'],
              '' if squeezed is None else '%.0f' % squeezed, mid['wired'], '' if told is None else told))
        before = mid['footprint']
    if own:
        print('  the most it ever was: %.0f MB' % max(r['most'] for _, r in own))
        # (does it still climb at the end, or has it come to a level: the last third of the sitting, its first half against its second)
        last = own[len(own) * 2 // 3:]
        if len(last) >= 20:
            half = len(last) // 2
            mean = [sum(r['footprint'] for _, r in part) / len(part) for part in (last[:half], last[half:])]
            print('  over the last third of the sitting it went from %.0f to %.0f MB on average: %s' % (mean[0], mean[1], 'level' if abs(mean[1] - mean[0]) < 250 else 'still climbing' if mean[1] > mean[0] else 'falling'))
    parts = [x for _, kind, x in rows if kind == 'parts']
    if parts:
        print('  the list of parts was taken %d times: in the file' % len(parts))
    return 0


def main():
    if len(sys.argv) >= 5 and sys.argv[1] == 'watch':
        more = sys.argv[5:]
        return watch(sys.argv[2], sys.argv[3], float(sys.argv[4]), next((int(w) for w in more if w.isdigit()), 0), 'parts' in more)
    if len(sys.argv) >= 3 and sys.argv[1] == 'table':
        return table(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else None)
    sys.exit(__doc__)


if __name__ == '__main__':
    sys.exit(main())
