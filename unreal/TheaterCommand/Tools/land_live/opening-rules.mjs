// The rules' side of opening.sh: the game's own bundle (Content/Rules/land-rules.js), a battle opened as FLandLive opens
// it, his chief of staff asked as its thread asks him (LandLive.cpp: sixty steps of a copy at a time, in the time that is
// left), and every opening read by the game's own words (land_opening_test.cpp, "say") and given as an order. Holds that
// the rules take each one, that it is gone as soon as it is given, that he falls silent about units under orders, and
// says how long he takes. Usage: node opening-rules.mjs <bundle> <test program> <key> <att|def> <until>
import { spawn } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import vm from 'node:vm';

const [bundle, program, key, me, until] = process.argv.slice(2);
const world = vm.createContext({ console });
world.globalThis = world;
vm.runInContext(readFileSync(bundle, 'utf8'), world);
const TC = vm.runInContext('TC', world);
const rows = Object.fromEntries(['pursue', 'runs', 'gunwise', 'tankwise', 'atguns', 'mech', 'trucks', 'stand', 'facing', 'blast', 'escort', 'pierce', 'longshot', 'sight', 'life', 'soundranging', 'crossing', 'exits',
  'teamwork', 'cars', 'aa', 'seasoned', 'shellwise', 'leaders', 'tankmind', 'tankmg', 'hatches', 'fallen', 'spg', 'td'].map((k) => [k, true]));
const header = TC.landStart(key, 11, { me, setup: false, platoons: false, ...rows });
TC.landHedges([], []);
const name = (id) => header.blocks.find((b) => b.id === Number(id))?.name ?? '';
const say = spawn(program, ['say'], { stdio: ['pipe', 'pipe', 'inherit'] });
const heard = createInterface({ input: say.stdout })[Symbol.asyncIterator]();
let failed = 0, given = 0, calls = 0, spent = 0, longest = 0, note = '';
const check = (holds, what) => { if (!holds) { failed++; console.log(`FAIL ${key} (${me}): ${what}`); } };
const busy = new Map();
for (let t = 0.5; t <= Number(until); t += 0.5) {
  const said = TC.landTo(t, 200);
  if (said.over || said.t < t - 0.6) break;
  // (half a battle second is one second on the clock: some three quarters of it are the thread's own to spend)
  for (let from = performance.now(), more = true; more && performance.now() - from < 700;) {
    const began = performance.now(), word = TC.landCounsel(60), took = performance.now() - began;
    calls++; spent += took; longest = Math.max(longest, took); more = word.busy;
    if (word.note === note) continue;
    note = word.note;
    if (!note) continue;
    const [, at, end, unit, target, by] = note.split(' ');
    check(Math.abs(Number(at) - t) < 1.1 && Number(end) > Number(at), `told as it is found: ${note} at ${t}`);
    check(!busy.has(unit), `a unit already sent is left alone: ${note}`);
    say.stdin.write(`${note}\t${name(unit)}\t${name(target)}\t${by === '-1' ? '' : name(by)}\n`);
    const [command, order, why] = (await heard.next()).value.split('\t');
    console.log(`  ${key} (${me}) ${at} s: ${order}. ${why}`);
    check(!!why, `the game reads it: ${note}`);
    const answer = TC.landOrder(JSON.parse(command));
    check(answer?.ok === true || answer === true, `the rules take it: ${command} ${JSON.stringify(answer)}`);
    given++;
    busy.set(unit, target);
    check(TC.landCounsel(0).note === '', 'given: no longer offered');
    note = '';
    break;
  }
}
say.stdin.end();
console.log(`${failed ? 'FAIL' : 'holds'}: ${key} (${me}), ${given} openings, all taken by the rules; he thought for ${(spent / 1000).toFixed(1)} s in ${calls} pieces of ${(spent / calls).toFixed(1)} ms, the longest ${longest.toFixed(0)} ms`);
if (!given) console.log(`FAIL ${key} (${me}): not one opening, so nothing was held`);
process.exit(failed || !given ? 1 : 0);
