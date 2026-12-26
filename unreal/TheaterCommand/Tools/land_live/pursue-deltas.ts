// Fighting on after the break (release 2, the Battle rules card's row "pursue"), as the 3D game hears it through the
// rules' doorway (Rules/land-bridge.ts): the Normandy set piece fought by the attacker, who wins it, and by the defender,
// whose army breaks. Writes each battle's header and deltas for land_live_pursue_test.cpp, and holds what the rules'
// thread (Battle/LandLive.cpp) relies on: "ask":true straight after a delta's t, nothing fought while it is there.
//
// Built and run by pursue.sh:  node land-live-pursue.mjs <out folder>
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import '../../Rules/land-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const out = process.argv[2] ?? '.';
let bad = 0;
const check = (ok: boolean, what: string): void => { if (!ok) { bad++; console.log(`WRONG: ${what}`); } };
type Delta = { t: number; end?: number; ask?: boolean; events: { what: string; text: string }[]; views: { after?: { phase: string; until?: number }; over?: { lines: string[]; winner: string; how: string; R: number; lost: { att: number; def: number }; pursued?: { seconds: number; ended: string } } }[] };

/** Fights it on as the rules' thread does, half a second a call, until the player is asked, the battle is over, or `until`. */
function fight(lines: string[], from: number, until = Infinity): Delta {
  let d: Delta, t = from;
  do {
    const s = JSON.stringify(TC.landTo(t + 0.5, 50));
    lines.push(s);
    d = JSON.parse(s) as Delta;
    if (d.ask) check(s.startsWith(`{"t":${d.t},"ask":true,`), 'the ask stands straight after t');
    t = d.t;
  } while (d.end === undefined && !d.ask && t < until);
  return d;
}
const last = (d: Delta) => d.views[d.views.length - 1];
const over = (d: Delta) => last(d).over!;
/** Opens the battle and writes what it is given out under `name`. */
function battle(name: string, me: 'att' | 'def', pursue: boolean, play: (lines: string[], d: Delta) => Delta): Delta {
  const header = JSON.stringify(TC.landStart('normandy-1944', 11, { me, pursue })), lines: string[] = [];
  const end = play(lines, fight(lines, 0));
  mkdirSync(join(out, name), { recursive: true });
  writeFileSync(join(out, name, 'header.json'), header);
  writeFileSync(join(out, name, 'deltas.jsonl'), lines.join('\n') + '\n');
  const o = over(end);
  console.log(`${name}: over at ${end.end} s, ${o.how}, ${o.winner} won, R ${o.R}, lost ${(100 * o.lost.att).toFixed(1)}% / ${(100 * o.lost.def).toFixed(1)}%${o.pursued ? `, pursued ${o.pursued.seconds} s (${o.pursued.ended})` : ''}`);
  return end;
}
const order = (what: string) => (TC.landOrder({ do: what }) as { ok: boolean }).ok;

const off = battle('off', 'att', false, (_l, d) => { check(!d.ask, 'with the row off nobody is asked'); return d; });
const ended = battle('end', 'att', true, (lines, d) => {
  check(d.ask === true && last(d).after?.phase === 'ask', 'the player who won is asked');
  for (let i = 0; i < 3; i++) {
    const still = fight(lines, d.t);
    check(still.t === d.t && still.ask === true && still.views.length === 0, 'nothing is fought while he is asked');
  }
  check((TC.landOrder({ do: 'withdrawAll', side: 'att' }) as { ok: boolean; why?: string }).why === 'Choose first: chase their army, or end the battle.', 'any other order is told to wait for his choice');
  check(order('land:end'), 'END is taken');
  return fight(lines, d.t - 0.5);
});
check(JSON.stringify(over(ended)) === JSON.stringify(over(off)), 'END is the battle as it ends with the row off');
const won = battle('pursue', 'att', true, (lines, d) => {
  check(order('land:pursue'), 'PURSUE is taken');
  const next = fight(lines, d.t, d.t + 0.4);
  check(next.t > d.t && !next.ask && last(next).after?.phase === 'pursue' && (last(next).after?.until ?? 0) > next.t, 'the pursuit runs, with its latest end');
  return fight(lines, next.t);
});
check(over(won).winner === over(off).winner && over(won).R === over(off).R && over(won).how === over(off).how, 'the verdict is the break\'s');
check(over(won).lost.def > over(off).lost.def, 'the pursuit cost the broken army more');
{
  // (SKIP TO THE RESULT: the chase he ordered fought out at once, some way into it and right at the question, to the result it came to)
  for (const at of [0, 12]) {
    TC.landStart('normandy-1944', 11, { me: 'att', pursue: true });
    const lines: string[] = [];
    let d = fight(lines, 0);
    check(d.ask === true, 'he is asked again');
    if (at > 0) { check(order('land:pursue'), 'the chase begins'); d = fight(lines, d.t, d.t + at); }
    const began = performance.now();
    check(order('land:skip'), 'SKIP TO THE RESULT is taken');
    const ms = performance.now() - began, end = fight(lines, d.t - 0.5);
    check(end.end !== undefined && JSON.stringify(over(end)) === JSON.stringify(over(won)), 'skipped, the result the chase came to');
    console.log(`skipped to the result ${at} s into the chase: ${ms.toFixed(0)} ms`);
  }
}
const stay = battle('pursued', 'def', true, (_lines, d) => { check(d.end !== undefined && !d.ask, 'the player whose army broke is not asked'); return d; });
const quit = battle('pursued-end', 'def', true, (_lines, d) => d);
check(JSON.stringify(over(quit)) === JSON.stringify(over(stay)), 'the same battle twice');
{
  // (and ended by him part of the way through: the result he would have come to)
  TC.landStart('normandy-1944', 11, { me: 'def', pursue: true });
  const lines: string[] = [];
  let d = fight(lines, 0, 0.4);
  while (!last(d)?.after && d.end === undefined) d = fight(lines, d.t, d.t + 0.4);
  d = fight(lines, d.t, d.t + 10);
  const began = performance.now();
  check(order('land:end'), 'he may end it');
  const ms = performance.now() - began;
  d = fight(lines, d.t - 0.5);
  check(d.end !== undefined && JSON.stringify(over(d).lost) === JSON.stringify(over(stay).lost), 'ended by him, the losses he would have come to');
  console.log(`ended by the player whose army broke: the rest fought out in ${ms.toFixed(0)} ms`);
  writeFileSync(join(out, 'pursued-end', 'deltas.jsonl'), lines.join('\n') + '\n');
}
console.log(bad ? `FAIL: ${bad}` : 'the rules\' doorway: PASS');
process.exit(bad ? 1 : 0);
