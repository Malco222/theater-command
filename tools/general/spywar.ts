// A played war in which the player only ends his months, started as the 3D game starts it (the bridge's own start,
// then the release 2 ship list read from Release2Ship.cpp), with what the enemy's services did for their staffs under
// 'The enemy's spies serve his general' (src/campaign/spystaff.ts) counted, and the dummy armies the enemy's staffs set
// out against him under 'The enemy's dummy armies' (src/campaign/staffdummy.ts). The secret war is only ever fought
// against the player's own country, so a war nobody plays shows none of it: this one needs a seat.
//
// Usage, from the repository's root:
//   npx esbuild tools/general/spywar.ts --bundle --platform=node --format=esm --outfile=dist/general-spywar.mjs --log-level=warning
//   node dist/general-spywar.mjs --human=SOV --seed=1 --months=30     (the ship list as it stands)
//   node dist/general-spywar.mjs --human=SOV --seed=1 --drop=spystaffrule   (without the rule: the war it was)
//   node dist/general-spywar.mjs --human=SOV --seed=1 --drop=enemydummyrule (without the enemy's dummy armies)
//   --v=1 prints each thing as it happens. The heading ends with an md5 of the whole save.

import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { loadGame, saveGame } from '../../src/campaign/save';
import { sectorsOn, spyWatch, staffSpiesOn } from '../../src/campaign/spystaff';
import { dummyWatch, enemyDummies, enemyDummiesLive } from '../../src/campaign/staffdummy';
import { allied, atWar } from '../../src/campaign/game';
import { beginHuman, endHuman, humanUp, stepAI } from '../../src/campaign/turn';
import type { Game } from '../../src/campaign/types';
import '../../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const arg = (k: string, d: string): string => { const a = process.argv.find((x) => x.startsWith(`--${k}=`)); return a ? a.slice(k.length + 3) : d; };
const seed = Number(arg('seed', '1')), months = Number(arg('months', '30')), human = arg('human', 'SOV'), drop = arg('drop', '').split(',').filter(Boolean), verbose = arg('v', '0') === '1';

const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8');
const acts: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') acts.push(m[2]);

TC.start({ human, view: 'grand', seed, world: true });
TC.r2Ship(acts.filter((x) => !drop.includes(x)));
const g: Game = loadGame(TC.save().text)!;

const n: Record<string, number> = {};
const add = (k: string): void => { n[k] = (n[k] ?? 0) + 1; };
spyWatch.tell = (e) => {
  add(e.what === 'agent' ? `agent-${e.kind}` : e.what);
  if (verbose) console.log(`  t${g.turn} ${e.nat} ${e.what}${e.kind ? ` ${e.kind}` : ''} at ${g.regions[e.reg]?.name}`);
};
dummyWatch.tell = (e) => {
  add(e.what === 'feint' || e.what === 'shield' ? `dummy-${e.what}` : `dummy seen through (${e.what})`);
  if (verbose) console.log(`  t${g.turn} ${e.nat} dummy ${e.what} at ${g.regions[e.reg]?.name}`);
};
const WORDS: [string, RegExp][] = [
  ['rail cut by saboteurs', /Saboteurs blow the railway/], ['factory wrecked', /Saboteurs wreck a factory/], ['airfield wrecked', /saboteurs wrecked the field/],
  ['stopped by a guard', /watchers catch/], ['uncovered by a hunter', / uncovers /], ['rifles dropped', /Rifles are dropped by night to the .* partisans .* Your police/],
];
let read = 0, sectorMonths = 0, pressMonths = 0, dummyMonths = 0;
// Each dummy army seen standing, and how it ended: found out (and how), its real army gone, the ground his, or its time up.
const stood = new Map<number, { nat: string; reg: number; until: number; months: number }>();
function dummiesEnd(): void {
  const live = new Set(enemyDummies(g).map((x) => x.id));
  for (const x of enemyDummies(g)) { const k = stood.get(x.id) ?? { nat: x.nat, reg: x.reg, until: x.dummy ?? 0, months: 0 }; k.months++; stood.set(x.id, k); }
  for (const [id, k] of [...stood]) {
    if (live.has(id)) continue;
    stood.delete(id);
    const x = (g.intel.ghosts ?? []).find((y) => y.id === id), r = g.regions[k.reg];
    const why = x?.out ? `found out (${x.out.how})` : r.ctrl === human || allied(g, r.ctrl, human) ? 'the ground became his' : !r.units.some((c) => !c.dead && c.nat === k.nat && c.kind !== 'fort') ? 'its real army left' : g.turn > k.until ? 'its time was up' : 'other';
    add(`dummy ended: ${why}`);
    add(`dummy stood ${k.months} month${k.months === 1 ? '' : 's'}`);
    if (verbose) console.log(`  t${g.turn} ${k.nat} dummy at ${r.name} ended after ${k.months}: ${why}`);
  }
}
const efforts = new Set<string>();
function month(): void {
  for (const h of g.headlines.slice(read)) for (const [k, re] of WORDS) if (re.test(h.text)) { add(k); if (verbose) console.log(`  t${g.turn} ${h.text}`); }
  read = g.headlines.length;
  let any = false, press = false;
  for (const foe of g.order) if (foe !== human && g.nations[foe]?.alive && atWar(g, human, foe)) for (const x of sectorsOn(g, human, foe)) {
    any = true;
    if (x.effort) efforts.add(`${x.nat}:${x.effort.first}:${x.effort.from}`); else press = true;
  }
  if (any) sectorMonths++;
  if (press) pressMonths++;
  dummyMonths += enemyDummies(g).length;
  dummiesEnd();
}

const t0 = Date.now();
for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g);
beginHuman(g);
month();
for (let m = 0; m < months && g.nations[human]?.alive; m++) {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 400 && g.nations[human]?.alive; k++) stepAI(g);
  if (g.nations[human]?.alive) { beginHuman(g); month(); }
}
const md5 = createHash('md5').update(saveGame(g)).digest('hex').slice(0, 10);
console.log(`human ${human} seed ${seed} months ${months} spies ${staffSpiesOn(g) ? 'ON' : 'off'} turn ${g.turn} alive ${g.nations[human]?.alive} ${((Date.now() - t0) / 1000).toFixed(1)}s save ${md5}`);
console.log(`  months an enemy staff had a sector on his ground: ${sectorMonths} (a general offensive pressing in ${pressMonths}; named main efforts ${efforts.size}); enemy agents on his ground now: ${(g.intel.foes ?? []).length}`);
console.log(`  enemy dummy armies ${enemyDummiesLive(g) ? 'ON' : 'off'}: months one stood on his map ${dummyMonths}; treasuries now ${g.order.filter((x) => x !== human && g.nations[x]?.alive && atWar(g, human, x)).map((x) => `${x} ${g.nations[x].pp.toFixed(0)}`).join(', ')}`);
console.log(`  ${Object.keys(n).sort().map((k) => `${k} ${n[k]}`).join(', ') || 'nothing counted'}`);
