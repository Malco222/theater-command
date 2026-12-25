#!/usr/bin/env python3
"""months.py: how long the campaign's rules take over a month's end on this Mac, late in a war, the game itself shut.

Why (25 December 2026). The game plays the other countries' month in a helper of its own: the Mac's JavaScript shell
(jsc, part of the system), spoken to down a pipe, one line in and one line out (Rules/RulesHost.cpp). So a month's end
can be timed without the game: the same shell, the same rules file, the same lines. That allows what a flight cannot:
the rules as they are, the rules with the shorter wait (the thread "Shorten the wait between months") and the rules
with that thread's third round on top, over the same saved wars, minutes apart on the same Mac, and whether all leave
the same war behind, to the letter.

    python3 -I months.py <the game's folder, unreal/TheaterCommand> <where the figures go> [<seconds at most>]

It reads the rules of the installed version out of git (the commit named in shorter-wait.patch.json), lays each change
over them (known by their sha256 before and after, or it is not used) and opens each saved war beside this script with
all of them. If git has not got that commit, the game folder's own rules are timed alone. The clock is the game's own:
from the line sent to the answer read, so a figure here is the "N ms over endMonth" of a flight's speed log. Three
copies of the rules (44 MB) lie in the folder of the figures while it runs and are taken away again. Nothing of the game, of its
saves or of git is written to, and no window opens.

Under each month stands on which of the Mac's cores the shell worked and how fast (whichcores.py in the folder above):
with the game shut, that is what the same line of a flight is to be set beside.

For a rehearsal away from a Mac: TC_RULES_SHELL gives the words that start another shell with print, readline and load.
"""
import gzip
import hashlib
import importlib.util
import json
import os
import re
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
SHELLS = ('/System/Library/Frameworks/JavaScriptCore.framework/Versions/Current/Helpers/jsc',
          '/System/Library/Frameworks/JavaScriptCore.framework/Helpers/jsc')
BUNDLE = 'Content/Rules/campaign-rules.js'
MONTHS_A_WAR = 2
ONE_ANSWER = 180.0  # (s: a shell that says nothing for so long is stopped)
MONTH_NAMES = ('January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December')
# The changes to the installed rules, and what a figure with each is called.
CHANGES = (('new', 'shorter-wait.patch.json', 'with the shorter wait'), ('third', 'third-round.patch.json.gz', 'with the third round too'))
# The wars, the slowest known first. Which rules go first changes from war to war: the Mac grows warmer as it works.
WARS = (('sui-1944-03-late-war', 'Switzerland, idle', ('old', 'new', 'third')), ('ger-1943-09-late-war', 'Germany, played', ('third', 'new', 'old')))
# What the game tells the rules before they load (CampaignSession.cpp: the whole world, the home front, the BUILD door, HOLD THIS LINE).
TOLD = 'globalThis.TC_FAR = 1; globalThis.TC_HOME_FRONT = 1; globalThis.TC_BUILD_DOOR = 1; globalThis.TC_HOLD_ORDER = 1;'
# The game's own doorway (HelperDoorway in Rules/RulesHost.cpp), its log lines left out.
DOORWAY = r'''
var __ascii = function (s) { return s.replace(/[\u007f-\uffff]/g, function (c) { return '\\u' + ('0000' + c.charCodeAt(0).toString(16)).slice(-4); }); };
var __quiet = function () {};
globalThis.console = { log: __quiet, info: __quiet, warn: __quiet, error: __quiet, debug: __quiet };
for (;;) {
  var __line = readline();
  if (__line === undefined || __line === null || __line === '') break;
  var __kind = __line.charAt(0), __rest = __line.slice(1), __out;
  try {
    if (__kind === 'L') { load(JSON.parse(__rest)); __out = 'null'; }
    else if (__kind === 'E') { (0, eval)(JSON.parse(__rest)); __out = 'null'; }
    else {
      var __at = __rest.indexOf('\t'), __name = __at < 0 ? __rest : __rest.slice(0, __at), __args = __at < 0 ? '' : __rest.slice(__at + 1);
      var __r = TC[__name].apply(TC, __args ? JSON.parse(__args) : []);
      __out = __r === undefined ? 'null' : JSON.stringify(__r);
    }
    print('=' + __ascii(__out));
  } catch (__e) { print('!' + __ascii(String(__e))); }
}
'''


def cores():
    """whichcores.py's two functions: what a program has used of the Mac's cores so far, and two such readings in words."""
    path = os.path.join(os.path.dirname(HERE), 'whichcores.py')
    if not os.path.exists(path):
        return None, None
    sys.dont_write_bytecode = True  # (nothing is left beside the tools)
    spec = importlib.util.spec_from_file_location('whichcores', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.reader(), module.told


def say(text):
    print('    ' + text, flush=True)


def sha(text):
    return hashlib.sha256(text.encode('utf-8')).hexdigest()


def change_of(name):
    """One of the changes beside this script, or None where it was not brought along."""
    path = os.path.join(HERE, name)
    if not os.path.exists(path):
        return None
    with (gzip.open if name.endswith('.gz') else open)(path, 'rt', encoding='utf-8') as f:
        return json.load(f)


def month(turn):
    """The month a turn plays: turn 1 is September 1939."""
    at = 8 + turn - 1
    return '%s %d' % (MONTH_NAMES[at % 12], 1939 + at // 12)


def ships_on(game):
    """The campaign rules the ship list switches on in every war (Release2Ship.cpp), as the game sends them."""
    with open(os.path.join(game, 'Source/TheaterCommand/Release2Ship.cpp'), encoding='utf-8') as f:
        rows = re.findall(r'\{ TEXT\("\w+"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)', f.read())
    return [words for words, on in rows if on == 'true']


def all_rules(game, folder):
    """The rules files as {'old': path, 'new': path, 'third': path}; without those whose change could not be laid over them."""
    text, change, paths = None, change_of('shorter-wait.patch.json'), {}
    try:
        r = subprocess.run(['git', '-C', game, 'show', change['commit'] + ':unreal/TheaterCommand/' + BUNDLE], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=60)
        if r.returncode == 0:
            text = r.stdout.decode('utf-8')
    except (OSError, subprocess.SubprocessError, UnicodeDecodeError):
        pass
    if text is None or sha(text) != change['old_sha256']:
        say('speed-months-jsc: git here has not got the rules of %s: the game folder\'s own rules are timed alone' % change['commit'][:9])
        return {'old': os.path.join(game, BUNDLE)}
    bodies = {'old': text}
    for side, name, called in CHANGES:
        change = change_of(name)
        if change is None:
            continue
        lines = text.split('\n')
        for before, gone, come in reversed(change['replacements']):
            lines[before:before + gone] = come
        body = '\n'.join(lines)
        if change['old_sha256'] == sha(text) and change['new_sha256'] == sha(body):
            bodies[side] = body
        else:
            say('speed-months-jsc: %s did not lie over the rules as it should: the months %s are left out' % (name, called))
    for side, body in bodies.items():
        paths[side] = os.path.join(folder, 'rules-%s.js' % side)
        with open(paths[side], 'w', encoding='utf-8', newline='') as f:
            f.write(body)
    return paths


class Shell:
    """The rules in a shell of their own, as the game keeps them."""

    def __init__(self, words, doorway):
        self.p = subprocess.Popen(words + [doorway], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)

    def ask(self, line):
        """The answer to one line, and the ms from sending it to having read it."""
        timer = threading.Timer(ONE_ANSWER, self.p.kill)
        timer.start()
        t = time.monotonic()
        try:
            self.p.stdin.write(line.encode('ascii') + b'\n')
            self.p.stdin.flush()
            got = self.p.stdout.readline()
        except OSError:
            got = b''
        finally:
            timer.cancel()
        ms = (time.monotonic() - t) * 1e3
        if got[:1] != b'=':
            raise RuntimeError(got[1:400].decode('ascii', 'replace').strip() or 'the shell ended or gave no answer in %.0f s' % ONE_ANSWER)
        return got[1:].decode('ascii').rstrip('\n'), ms

    def call(self, name, args=None):
        return self.ask('C' + name + ('' if args is None else '\t' + json.dumps(args)))

    def end(self):
        try:
            self.p.stdin.close()
            self.p.wait(5)
        except (OSError, subprocess.TimeoutExpired):
            self.p.kill()
            self.p.wait()


def play(words, doorway, rules, war, rows):
    """One war opened with one rules file and played on: [(month, ms, the war's fingerprint, armies waiting before it, the cores it used)]."""
    with gzip.open(os.path.join(HERE, war + '.json.gz'), 'rt', encoding='utf-8') as f:
        text = f.read()
    shell = Shell(words, doorway)
    out, (used, told) = [], cores()
    try:
        shell.ask('E' + json.dumps(TOLD))
        shell.ask('L' + json.dumps(rules))
        shell.call('load', [text])
        shell.call('r2Ship', [rows])
        view = json.loads(shell.call('view')[0])
        for _ in range(MONTHS_A_WAR):
            turn, waiting = view['turn'], (view.get('round') or {}).get('bright', 0)
            began = used(shell.p.pid) if used else None
            ms = shell.call('endMonth')[1]
            ended = used(shell.p.pid) if began else None
            left = json.loads(shell.call('save')[0])['text']
            out.append((month(turn), ms, sha(left)[:12], waiting, told(began, ended, ms / 1e3)[1] if ended else ''))
            view = json.loads(shell.call('view')[0])
            if view['turn'] == turn:
                raise RuntimeError('%s did not end (the rules hold it for an answer)' % month(turn))
    finally:
        shell.end()
    return out


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    game, folder, limit = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), float(sys.argv[3]) if len(sys.argv) > 3 else 420.0
    words = os.environ['TC_RULES_SHELL'].split() if os.environ.get('TC_RULES_SHELL') else [s for s in SHELLS if os.path.exists(s)][:1]
    if not words:
        say('speed-months-jsc: this machine has no jsc at %s: nothing timed (the game would play the rules inside itself here)' % SHELLS[0])
        return 1
    os.makedirs(folder, exist_ok=True)
    began, got, wrong = time.monotonic(), {}, 0
    doorway = os.path.join(folder, 'doorway.js')
    with open(doorway, 'w', encoding='utf-8') as f:
        f.write(DOORWAY)
    rules = all_rules(game, folder)
    rows = ships_on(game)
    try:
        for war, whose, order in WARS:
            for side in order:
                if side not in rules:
                    continue
                if time.monotonic() - began > limit:
                    say('speed-months-jsc: %s with the %s rules not begun: %.0f s are over' % (war, side, limit))
                    continue
                try:
                    got[war, side] = play(words, doorway, rules[side], war, rows)
                except (RuntimeError, OSError, ValueError, KeyError) as e:
                    wrong += 1
                    say('speed-months-jsc: %s with the %s rules: %s' % (war, side, e))
        with open(os.path.join(folder, 'months.tsv'), 'w', encoding='utf-8') as f:
            f.write('war\trules\tmonth\tms\twar after it\tarmies without orders\tthe cores\n')
            for (war, side), months in got.items():
                for name, ms, after, waiting, core in months:
                    f.write('%s\t%s\t%s\t%.0f\t%s\t%d\t%s\n' % (war, side, name, ms, after, waiting, core))
        say('speed-months-jsc: the wait at a month\'s end late in a war, in seconds, %d rules of the ship list on:' % len(rows))
        for war, whose, _ in WARS:
            old = got.get((war, 'old'), [])
            for i in range(max(len(got.get((war, side), [])) for side in ('old', 'new', 'third'))):
                a = old[i] if i < len(old) else None
                others = [(called, got[war, side][i]) for side, _, called in CHANGES if i < len(got.get((war, side), []))]
                line = '%-18s %-15s' % (whose, (a or others[0][1])[0])
                line += '  as it is %5.1f' % (a[1] / 1e3) if a else ''
                for called, b in others:
                    line += '  %s %5.1f' % (called, b[1] / 1e3) + (' (%.1f times)' % (a[1] / b[1]) if a else '')
                if a and others:
                    parted = [called for called, b in others if b[2] != a[2]]
                    line += '  the same war after it' if not parted else '  NOT THE SAME WAR AFTER IT ' + ' and '.join(parted)
                    wrong += len(parted)
                say('  ' + line)
                if a and a[4]:
                    say('      as it is: ' + a[4])
    finally:
        for name in ('rules-old.js', 'rules-new.js', 'rules-third.js', 'doorway.js'):
            if os.path.exists(os.path.join(folder, name)):
                os.remove(os.path.join(folder, name))
    return 1 if wrong or not got else 0


if __name__ == '__main__':
    sys.exit(main())
