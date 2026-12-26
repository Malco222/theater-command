// Plays a war by the game's own rules (Rules/campaign-bridge.ts), its player idle, and writes down the others' months as the
// 3D table is told them: who stood where before, and of each step that came near him its arrows and the war as it was then.
// month_test.cpp reads it. Only what the watch of the month reads is written.
// Usage: node months.mjs <nation> <months> <seed> <file> [from] (after esbuild; TC_FAR=1 in the environment: the whole world)
import { writeFileSync } from 'node:fs';

const far = process.env.TC_FAR === '1';
(globalThis as Record<string, unknown>).TC_FAR = far ? 1 : 0;
await import('../../Rules/campaign-bridge');

type Any = Record<string, any>; // eslint-disable-line @typescript-eslint/no-explicit-any
const TC = (globalThis as Any).TC;
const [human, months, seed, file, from] = [process.argv[2], Number(process.argv[3]), Number(process.argv[4]), process.argv[5], Number(process.argv[6] ?? 1)];
const out: string[] = [];
const flag = (x: unknown): number => (x ? 1 : 0);
const word = (x: unknown): string => (x ? String(x) : '-');
const laid = (v: Any): void => {
  const holders: string[] = [];
  for (const r of v.regions ?? []) holders[r.id] = r.ctrl;
  out.push(`V ${v.turn ?? 1} ${holders.length} ${Array.from(holders, word).join(' ')} ${(v.glimpsed ?? []).length} ${(v.glimpsed ?? []).join(' ')} ${(v.wars ?? []).length} ${(v.wars ?? []).join(' ')}`);
  for (const c of v.corps ?? []) out.push(`C ${c.id} ${c.nat} ${c.reg} ${word(c.kind)} ${word(c.elite)} ${c.men ?? Math.round(c.divs * c.str * 15000)} ${c.divs} ${flag(c.dim)} ${flag(c.town)} ${flag(c.reported)}`);
};

let last: Any = TC.start({ view: 'grand', human, seed, from, world: far });
last = last.view ?? last;
out.push(`W ${human}`);
let attacks = 0;
for (let m = 0; m < months; m++) {
  let r: Any = TC.endMonth();
  for (let asked = 0; r?.scramble && asked < 40; asked++) r = TC.scrambleLeave(r.scramble.key);
  if (!r || r.error || !r.steps) break;
  out.push(`M ${m + 1}`);
  laid(last);
  for (const s of r.steps as Any[]) {
    const near = !!s.near || !!s.nearAllies;
    out.push(`S ${s.nat} ${flag(s.mine)} ${flag(s.near)} ${flag(s.nearAllies)} ${flag(s.moved)} ${(s.raids ?? []).length} ${(s.sunk ?? []).length} ${(s.seas ?? []).length} ${(s.battles ?? []).length} ${(s.battles ?? []).join(' ')} ${(s.focus ?? []).length} ${(s.focus ?? []).join(' ')}`);
    if (!near) continue;
    for (const a of (s.arrows ?? []) as Any[]) {
      out.push(`A ${a.kind === 'attack' ? 1 : a.kind === 'fell' ? 2 : 0} ${a.from} ${a.to} ${a.nat} ${flag(a.war)} ${flag(a.away)} ${flag(a.taken)} ${flag(a.siege)} ${flag(a.yielded)} ${flag(a.ally)} ${flag(a.ours)} ${a.corps ?? 1} ${a.divs ?? -1} ${Math.round(a.lost?.[0] ?? 0)} ${Math.round(a.lost?.[1] ?? 0)}`);
      attacks += a.kind === 'attack' && !a.ally ? 1 : 0;
    }
    if (s.view) laid(s.view);
  }
  if (r.fallen) break;
  last = r.view ?? last;
}
out.push('E');
writeFileSync(file, out.join('\n') + '\n');
console.log(`${human}: ${out.length} lines, ${attacks} attacks on them`);
