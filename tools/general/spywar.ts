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
//   node dist/general-spywar.mjs --human=SOV --seed=1 --dummies=1           (the player sets out dummy armies too:
//       each month, while his rule lets him, on the province of his front with the most enemy divisions beside it;
//       what the enemy's staffs did about them under 'The enemy checks your dummy armies', src/campaign/staffchecks.ts,
//       is counted; --drop=dummycheckrule for the war it was)
//   --v=1 prints each thing as it happens. The heading ends with an md5 of the whole save.

import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { loadGame, saveGame } from '../../src/campaign/save';
import { sectorsOn, spyWatch, staffSpiesOn } from '../../src/campaign/spystaff';
import { dummyWatch, enemyDummies, enemyDummiesLive } from '../../src/campaign/staffdummy';
import { checkWatch, checksLive } from '../../src/campaign/staffchecks';
import { retoolWatch } from '../../src/campaign/staffretools';
import { SPYOPS, buildDummy, dummiesOf, whyNotDummy } from '../../src/campaign/spyops';
import { allied, atWar } from '../../src/campaign/game';
import { beginHuman, endHuman, humanUp, stepAI } from '../../src/campaign/turn';
import type { Game } from '../../src/campaign/types';
import '../../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const arg = (k: string, d: string): string => { const a = process.argv.find((x) => x.startsWith(`--${k}=`)); return a ? a.slice(k.length + 3) : d; };
const seed = Number(arg('seed', '1')), months = Number(arg('months', '30')), human = arg('human', 'SOV'), drop = arg('drop', '').split(',').filter(Boolean), verbose = arg('v', '0') === '1', dummies = arg('dummies', '0') === '1';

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
// His own dummy armies (--dummies=1): what a staff did about each, and how each ended.
const checked = new Map<number, string>();
checkWatch.tell = (e) => {
  add(e.what === 'deterred' ? 'his dummy stopped an attack' : e.what === 'eyes' ? 'watcher sent to his dummy' : `his dummy found out by a check (${e.what})`);
  if (e.what !== 'deterred' && e.what !== 'eyes') checked.set(e.reg, e.what);
  if (verbose) console.log(`  t${g.turn} ${e.nat} ${e.what} at his dummy army, ${g.regions[e.reg]?.name}`);
};
const his = new Map<number, { reg: number; months: number }>();
function hisDummies(): void {
  const live = new Set(dummiesOf(g, human).map((d) => d.id));
  for (const [id, k] of [...his]) {
    if (live.has(id)) { k.months++; continue; }
    his.delete(id);
    const words = [...g.intel.notes].reverse().find((x) => x.what === 'dummy' && x.reg === k.reg && !x.good || x.what === 'dummy' && x.reg === k.reg && /packed away\. /.test(x.text))?.text ?? '';
    const why = checked.has(k.reg) ? `a check (${checked.get(k.reg)})` : /seen through/.test(words) ? (/agents watches/.test(words) ? 'a watcher' : 'chance') : /lost with the province/.test(words) ? 'lost with the province' : 'its time was up';
    checked.delete(k.reg);
    add(`his dummy ended: ${why}`);
    add(`his dummy stood ${k.months} month${k.months === 1 ? '' : 's'}`);
    if (verbose) console.log(`  t${g.turn} his dummy at ${g.regions[k.reg].name} ended after ${k.months}: ${why}`);
  }
}
/** The player sets out the dummy armies his rule lets him, where the most enemy divisions stand beside his front. */
function setDummies(): void {
  if (!dummies) return;
  for (let k = dummiesOf(g, human).length; k < SPYOPS.dummy.most; k++) {
    let best = -1, most = 0;
    for (const r of g.regions) {
      if (r.ctrl !== human || whyNotDummy(g, human, r.id) !== null) continue;
      let m = 0;
      for (const j of r.nb) for (const u of g.regions[j].units) if (!u.dead && u.kind !== 'fort' && atWar(g, human, u.nat)) m += u.divs;
      if (m > most) { most = m; best = r.id; }
    }
    const d = best < 0 ? null : buildDummy(g, human, best);
    if (!d) break;
    his.set(d.id, { reg: d.reg, months: 0 });
    add('his dummy set out');
    if (verbose) console.log(`  t${g.turn} his dummy army set out at ${g.regions[d.reg].name}`);
  }
}
// 'The enemy retools' (src/campaign/staffretools.ts): corps sent to retrain as tanks, orders from old stocks.
retoolWatch.tell = (e) => {
  add(e.what === 'retrain' ? 'retrained as tanks' : `old ${e.kind === 'arm' ? 'tanks' : 'fighters'} bought`);
  if (verbose) console.log(`  t${g.turn} ${e.nat} ${e.what === 'retrain' ? `retrains ${e.corps?.name}` : `buys ${e.kind} from ${e.seller}`}`);
};
const WORDS: [string, RegExp][] = [
  ['told of an arms purchase', /has bought (a corps' worth of older tanks|a wing of older fighters) from the old stocks/],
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
  hisDummies();
}

const t0 = Date.now();
for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g);
beginHuman(g);
month();
for (let m = 0; m < months && g.nations[human]?.alive; m++) {
  setDummies();
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 400 && g.nations[human]?.alive; k++) stepAI(g);
  if (g.nations[human]?.alive) { beginHuman(g); month(); }
}
const md5 = createHash('md5').update(saveGame(g)).digest('hex').slice(0, 10);
console.log(`human ${human} seed ${seed} months ${months} spies ${staffSpiesOn(g) ? 'ON' : 'off'} turn ${g.turn} alive ${g.nations[human]?.alive} ${((Date.now() - t0) / 1000).toFixed(1)}s save ${md5}`);
console.log(`  months an enemy staff had a sector on his ground: ${sectorMonths} (a general offensive pressing in ${pressMonths}; named main efforts ${efforts.size}); enemy agents on his ground now: ${(g.intel.foes ?? []).length}`);
console.log(`  enemy dummy armies ${enemyDummiesLive(g) ? 'ON' : 'off'}: months one stood on his map ${dummyMonths}; treasuries now ${g.order.filter((x) => x !== human && g.nations[x]?.alive && atWar(g, human, x)).map((x) => `${x} ${g.nations[x].pp.toFixed(0)}`).join(', ')}`);
if (dummies) console.log(`  the enemy checks his dummy armies ${checksLive(g) ? 'ON' : 'off'}`);
console.log(`  ${Object.keys(n).sort().map((k) => `${k} ${n[k]}`).join(', ') || 'nothing counted'}`);
