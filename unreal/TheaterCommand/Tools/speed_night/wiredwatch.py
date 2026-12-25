#!/usr/bin/env python3
"""wiredwatch.py: notes the Mac's memory beside a flight of the game, a few times a second. IT ONLY READS.

  wiredwatch.py <out.tsv> <seconds at most> [<process id whose end ends the watch>]

Why: Normandy's one-second stutters on a warm Mac (the chip five to ten times slower with nothing made, in rows about
4.3 s apart) were read as the fanless Mac holding its chip back. There is a second reading. Since macOS 15 the system
takes a program's graphics memory out of residency ("unwires" it) some seconds after its last declared use and wires it
back at the next, and while it does every pass of the chip waits (reports of 2026 from other Metal programs and from
Unreal 5.8 on Apple silicon; `sysctl iogpu.disable_wired_collector` reads 0 as it comes). The two readings part in what
this watcher notes: with the collector at work the Mac's wired memory falls and rises by hundreds of MB in step with
the stutters and the chip stands idle inside them; with the chip held back wired memory stays level and the chip is busy.

What it runs, all without any right but the user's own and none of it setting anything:
  vm_stat                                  the Mac's memory counts (pages wired down, free, compressed, swapped)
  ioreg -r -d 1 -w 0 -c IOAccelerator      the graphics driver's own counts (how busy the chip is, memory in use)
  sysctl iogpu, sysctl -n hw.memsize, sw_vers -productVersion     once, for the head of the file
It stops at the first of: the seconds given, the process named ending, or a stop signal (the night's script stops it
by its number when the flight is over). A machine without vm_stat (the cloud) gets a file that says so and no rows.

The file: lines beginning with # are the head; then one row a reading, tab between
  <seconds since 1970, UTC>  <vm or gpu>  <ms the reading took>  <name=value;name=value;...>
vm rows count pages (the head gives a page's bytes), every 0.2 s; gpu rows are the driver's own numbers, every 0.4 s.
wiredstorm.py beside this script sets them under the stutters of the flight's log.
"""
import os
import re
import signal
import subprocess
import sys
import time

VM_EVERY = 0.2  # (s)
GPU_EVERY = 2   # (every second vm reading)
VM_KEEP = {  # (vm_stat's line -> the short name written)
    'pages free': 'free', 'pages active': 'active', 'pages inactive': 'inactive', 'pages speculative': 'spec',
    'pages wired down': 'wired', 'pages purgeable': 'purgeable', 'pages purged': 'purged',
    'pages stored in compressor': 'stored', 'pages occupied by compressor': 'compressor',
    'decompressions': 'decompressions', 'compressions': 'compressions', 'pageins': 'pageins', 'pageouts': 'pageouts',
    'swapins': 'swapins', 'swapouts': 'swapouts',
}
GPU_TRIES = (
    ['ioreg', '-r', '-d', '1', '-w', '0', '-c', 'IOAccelerator'],
    ['ioreg', '-r', '-d', '1', '-w', '0', '-c', 'AGXAccelerator'],
)
VM_LINE = re.compile(r'^"?([A-Za-z -]+?)"?:\s+(\d+)\.?\s*$')
PAGE = re.compile(r'page size of (\d+) bytes')
STATS = re.compile(r'"PerformanceStatistics"\s*=\s*\{(.*?)\}')
PAIR = re.compile(r'"([^"]+)"\s*=\s*(-?\d+)')

stop = False


def halt(*_):
    global stop
    stop = True


def run(words, limit=2.0):
    """A command's text and the ms it took; None where the machine has no such command or it fails."""
    t = time.monotonic()
    try:
        r = subprocess.run(words, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=limit)
    except (OSError, subprocess.SubprocessError):
        return None, (time.monotonic() - t) * 1e3
    if r.returncode != 0:
        return None, (time.monotonic() - t) * 1e3
    return r.stdout.decode('utf-8', 'replace'), (time.monotonic() - t) * 1e3


def vm_row(text):
    got = {}
    for line in text.splitlines():
        m = VM_LINE.match(line.strip())
        if m:
            name = VM_KEEP.get(m[1].strip().lower())
            if name:
                got[name] = m[2]
    return got


def gpu_row(text):
    m = STATS.search(text)
    if not m:
        return {}
    return {k.replace(';', ',').replace('=', ':').replace('\t', ' '): v for k, v in PAIR.findall(m[1])}


def alive(pid):
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except OSError:
        return True
    return True


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    path, limit = sys.argv[1], float(sys.argv[2])
    pid = int(sys.argv[3]) if len(sys.argv) > 3 else 0
    signal.signal(signal.SIGTERM, halt)
    signal.signal(signal.SIGINT, halt)
    with open(path, 'w') as out:
        out.write('# wiredwatch 1: the Mac\'s memory beside a flight (read only)\n')
        out.write('# begun %.3f (%s UTC)\n' % (time.time(), time.strftime('%Y-%m-%d %H:%M:%S', time.gmtime())))
        first, took = run(['vm_stat'])
        if first is None or not vm_row(first):
            out.write('# vm_stat: not found or not understood on this machine: nothing watched\n')
            return 0
        page = PAGE.search(first)
        out.write('# page %s bytes\n' % (page[1] if page else '16384'))
        for name, words in (('macOS', ['sw_vers', '-productVersion']), ('memory bytes', ['sysctl', '-n', 'hw.memsize'])):
            text, _ = run(words)
            out.write('# %s: %s\n' % (name, (text or 'not read').strip()))
        text, _ = run(['sysctl', 'iogpu'])
        out.write('# sysctl iogpu: %s\n' % ('; '.join(x.strip() for x in (text or 'not read').splitlines() if x.strip())[:600]))
        gpu = None
        for words in GPU_TRIES:
            text, _ = run(words)
            if text and gpu_row(text):
                gpu = words
                break
        out.write('# gpu command: %s\n' % (' '.join(gpu) if gpu else 'none gave the driver\'s PerformanceStatistics: vm rows only'))
        out.flush()
        t0 = time.monotonic()
        k = 0
        flushed = t0
        while not stop:
            now = time.monotonic()
            if now - t0 >= limit or (pid and not alive(pid)):
                break
            text, took = run(['vm_stat'])
            row = vm_row(text) if text else {}
            if row:
                out.write('%.3f\tvm\t%.1f\t%s\n' % (time.time(), took, ';'.join('%s=%s' % kv for kv in row.items())))
            if gpu and k % GPU_EVERY == 0:
                text, took = run(gpu)
                row = gpu_row(text) if text else {}
                if row:
                    out.write('%.3f\tgpu\t%.1f\t%s\n' % (time.time(), took, ';'.join('%s=%s' % kv for kv in row.items())))
            k += 1
            if time.monotonic() - flushed > 1.0:
                out.flush()
                flushed = time.monotonic()
            rest = t0 + k * VM_EVERY - time.monotonic()
            if rest > 0:
                time.sleep(rest)
            elif rest < -1.0:  # (the Mac was busy: do not run to catch up)
                k = int((time.monotonic() - t0) / VM_EVERY) + 1
        out.write('# ended %.3f after %d vm readings\n' % (time.time(), k))
    return 0


if __name__ == '__main__':
    sys.exit(main())
