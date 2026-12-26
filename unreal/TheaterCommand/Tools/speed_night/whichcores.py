#!/usr/bin/env python3
"""whichcores.py: on which of the Mac's cores the campaign's rules work while the player waits for a new month. IT ONLY READS.

Why (25 December 2026). On the night of 24 December four month ends of America's war of spring 1942 took the rules 17.5 to
20.1 s on the MacBook Air. The same months take a cloud machine 9 to 10 s, and one quick core of that Mac should beat it.
The game's log says the helper that plays the rules (the Mac's JavaScript shell, a child of the game) was at work all of
that time, one core's worth, so it did not wait for its turn: it worked slowly. An M chip has two kinds of core, quick ones
and thrifty ones at about a third of the pace, and the game's own threads ask for the quick ones first. This watcher tells
the readings apart: on the thrifty cores (then how the game treats the helper is the cure), on the quick ones but held back
by the heat (then drawing less while he waits is), or neither (then only less work helps).

    whichcores.py watch <the flight's log> <out.tsv> <seconds at most> [<process id whose end ends the watch>]
    whichcores.py table <out.tsv> <the flight's log>

watch waits for the log to appear (an hour at most), finds the game by the log's own path in its launch words and the
helper by the log's own line, and notes twice a second what each has used so far: seconds at work, of them on the quick
cores, steps worked and beats of the clock, and seconds ready but without a core (proc_pid_rusage, a call that any program
may make about its own user's programs; it neither stops nor touches them). It ends with the game, with the process named,
or after the seconds given.

table prints for every month's end of a second or more, and for a land battle fought live from its first to its last word on
its clock (its rules play in a helper of their own): the rules' seconds, how much of a core the helper had, how much of
that on the quick cores, the pace of either kind of core in GHz, the steps a second, and the cores the game kept meanwhile.
"""
import ctypes
import os
import re
import signal
import subprocess
import sys
import time
from datetime import datetime, timezone

LOG_WAIT = 3600.0  # (s: how long the log may take to appear)
EVERY = 0.5
HELPER = re.compile(r'JavaScript shell, compiled as they run \(helper process (\d+)\)')
ENDED = re.compile(r'^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):(\d{3})\].*Speed: the rules took ([\d.]+) ms over endMonth')
CLOCK = re.compile(r'^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):(\d{3})\].*Land battle \(live\): the clock was asked for')
HEAT = re.compile(r'^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):(\d{3})\].*Speed: the machine: heat (\w+)')
# proc_pid_rusage's answer (struct rusage_info_v6 of sys/resource.h; v4 is its beginning): 16 bytes of name, then whole
# numbers of 8 bytes. Times are in the chip's own ticks. The quick cores' share ("p") came with v6.
WHOLE = {'user': 0, 'system': 1, 'steps': 29, 'beats': 30, 'ready': 34}
QUICK = {'quser': 36, 'qsystem': 37, 'qsteps': 38, 'qbeats': 39}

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


def reader():
    """A function pid -> {'at work': s, 'quick': s or None, 'steps', 'qsteps', 'beats', 'qbeats': billions, 'ready': s}, or None where the machine has not got the call."""
    try:
        call = ctypes.CDLL(os.environ.get('TC_LIBPROC', '/usr/lib/libproc.dylib')).proc_pid_rusage  # (another only in a rehearsal away from a Mac)
    except (OSError, AttributeError):
        return None
    tick = 1e-9
    try:
        base = (ctypes.c_uint32 * 2)()
        if ctypes.CDLL(None).mach_timebase_info(ctypes.byref(base)) == 0 and base[1]:
            tick = base[0] / base[1] * 1e-9
    except (OSError, AttributeError):
        pass
    room = (ctypes.c_uint64 * 128)()

    def read(pid):
        kind = next((k for k in (6, 4) if call(ctypes.c_int(pid), ctypes.c_int(k), ctypes.byref(room)) == 0), None)
        if kind is None:
            return None
        n = {name: room[2 + at] for name, at in list(WHOLE.items()) + (list(QUICK.items()) if kind == 6 else [])}
        got = {'work': (n['user'] + n['system']) * tick, 'steps': n['steps'] / 1e9, 'beats': n['beats'] / 1e9, 'ready': n['ready'] * tick}
        if kind == 6:
            got.update({'quick': (n['quser'] + n['qsystem']) * tick, 'qsteps': n['qsteps'] / 1e9, 'qbeats': n['qbeats'] / 1e9})
        return got
    return read


def told(before, after, wall):
    """What a program did between two readings, in words: (share of a core, a line)."""
    d = {k: after[k] - before[k] for k in after if k in before}
    core = d['work'] / wall if wall > 0 else 0.0
    line = 'at work %3.0f %% of the time' % (100 * core)
    if 'quick' in d and d['work'] > 0:
        slow, qs = d['work'] - d['quick'], d['quick']
        line += ', %3.0f %% of it on the quick cores' % (100 * qs / d['work'])
        if qs > 0.05:
            line += ' at %.1f GHz' % (d['qbeats'] / qs)
        if slow > 0.05:
            line += ', the thrifty ones at %.1f GHz' % ((d['beats'] - d['qbeats']) / slow)
    elif d['work'] > 0:
        line += ', %.1f GHz on average (this Mac does not tell the two kinds of core apart)' % (d['beats'] / d['work'])
    if d['work'] > 0:
        line += ', %.1f billion steps a second' % (d['steps'] / d['work'])
    # (every thread that is ready counts, so it can pass the wall clock)
    line += '; ready without a core %.1f s' % d['ready']
    return core, line


def game_of(log):
    """The process whose launch words name this log (-abslog=...), or 0."""
    try:
        r = subprocess.run(['ps', '-axww', '-o', 'pid=', '-o', 'command='], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=6.0)
    except (OSError, subprocess.SubprocessError):
        return 0
    for line in r.stdout.decode('utf-8', 'replace').splitlines():
        pid, _, words = line.strip().partition(' ')
        if '-abslog=' + log in words and pid.isdigit() and int(pid) != os.getpid():
            return int(pid)
    return 0


def watch(log, path, limit, parent):
    signal.signal(signal.SIGTERM, halt)
    signal.signal(signal.SIGINT, halt)
    log = os.path.abspath(log)
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    read = reader()
    if not read:
        return 1
    ends, pid = time.monotonic() + LOG_WAIT, 0
    while not stop and not pid and time.monotonic() < ends and (not parent or alive(parent)):
        pid = game_of(log) if os.path.exists(log) else 0
        if not pid:
            time.sleep(1.0)
    if not pid:
        return 1
    with open(path, 'w', encoding='utf-8') as out, open(log, encoding='utf-8', errors='replace') as follow:
        out.write('# whichcores 1: process %d and its rules helper beside %s (read only)\n' % (pid, os.path.basename(log)))
        ends, helper, rest = time.monotonic() + limit, 0, ''
        while not stop and time.monotonic() < ends and alive(pid) and (not parent or alive(parent)):
            began = time.monotonic()
            rest += follow.read()
            *whole, rest = rest.split('\n')
            for line in whole:
                m = HELPER.search(line)
                helper = int(m[1]) if m else helper
            for who, one in (('game', pid), ('rules', helper)):
                got = read(one) if one else None
                if got:
                    out.write('%.2f\t%s\t%d\t%s\n' % (time.time(), who, one, ';'.join('%s=%.4f' % kv for kv in got.items())))
            out.flush()
            time.sleep(max(0.0, EVERY - (time.monotonic() - began)))
    return 0


def at(rows, t):
    """The counts at a moment, between the two readings beside it, or None outside the watch."""
    for (a, one, x), (b, other, y) in zip(rows, rows[1:]):
        if a <= t <= b and one == other:
            f = (t - a) / (b - a) if b > a else 0.0
            return {k: x[k] + f * (y[k] - x[k]) for k in x if k in y}
    return None


def stamp(day, ms):
    return datetime.strptime(day, '%Y.%m.%d-%H.%M.%S').replace(tzinfo=timezone.utc).timestamp() + int(ms) / 1e3


def table(path, log):
    rows = {'game': [], 'rules': []}
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if not line.startswith('#') and line.count('\t') == 3:
                t, who, one, text = line.rstrip('\n').split('\t')
                rows[who].append((float(t), int(one), {k: float(v) for k, v in (kv.split('=') for kv in text.split(';'))}))
    heat, shown, clock = '?', 0, []
    print('%s: %d readings of the rules helper, %d of the game' % (os.path.basename(path), len(rows['rules']), len(rows['game'])))
    with open(log, encoding='utf-8', errors='replace') as f:
        for line in f:
            h = HEAT.match(line)
            heat = h[3] if h else heat
            c = CLOCK.match(line)
            if c:
                clock.append(stamp(c[1], c[2]))
            m = ENDED.match(line)
            if not m or float(m[3]) < 1000.0:
                continue
            end, wall = stamp(m[1], m[2]), float(m[3]) / 1e3
            shown += 1
            print('  a month of %.1f s, the Mac\'s heat %s' % (wall, heat))
            for who, name in (('rules', 'the rules helper'), ('game', 'the game        ')):
                x, y = at(rows[who], end - wall), at(rows[who], end)
                print('    %s  %s' % (name, told(x, y, wall)[1] if x and y else 'not watched through all of it'))
    if len(clock) > 1:
        shown += 1
        print('  a land battle fought live, %.0f s of it, the Mac\'s heat %s at its end' % (clock[-1] - clock[0], heat))
        for who, name in (('rules', 'the rules helper'), ('game', 'the game        ')):
            x, y = at(rows[who], clock[0]), at(rows[who], clock[-1])
            print('    %s  %s' % (name, told(x, y, clock[-1] - clock[0])[1] if x and y else 'not watched through all of it'))
    if not shown:
        print('  no month\'s end of a second or more in the log')
    return 0


def main():
    if len(sys.argv) >= 5 and sys.argv[1] == 'watch':
        return watch(sys.argv[2], sys.argv[3], float(sys.argv[4]), int(sys.argv[5]) if len(sys.argv) > 5 else 0)
    if len(sys.argv) >= 4 and sys.argv[1] == 'table':
        return table(sys.argv[2], sys.argv[3])
    sys.exit(__doc__)


if __name__ == '__main__':
    sys.exit(main())
