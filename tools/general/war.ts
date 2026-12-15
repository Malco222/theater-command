// A war nobody plays, started as the 3D game starts it (the bridge's own start, then the release 2 ship list read from
// Release2Ship.cpp), with what the computer staffs did under 'The staff prepares' (src/campaign/staffcards.ts) counted.
// For measuring the computer opponent: the same war with the switch off and on, or with one staff alone using it.
//
// Usage, from the repository's root:
//   npx esbuild tools/general/war.ts --bundle --platform=node --format=esm --outfile=dist/general-war.mjs --log-level=warning
//   node dist/general-war.mjs --seed=1 --months=36            (the ship list as it stands)
//   node dist/general-war.mjs --seed=1 --months=36 --prep=0   (the staff's switch off, whatever the ship list says)
//   node dist/general-war.mjs --seed=1 --months=36 --only=GER (only Germany's staff uses it: is it worth having?)
//   node dist/general-war.mjs --seed=1 --months=36 --drop=retoolsrule   (without 'The enemy retools': the war it was)
//   --world=0 keeps to the map of Europe; --v=1 prints every order as it is given; --drop=a,b leaves ship acts out.
// The heading ends with an md5 of the whole save. For "off is the war it was" against a tree without the rule, leave
// its act out of the ship list (--drop=preparesrule): --prep=0 runs the same war but leaves the switch's own flags in the save.

import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { attackWatch } from '../../src/campaign/ai';
import { loadGame, saveGame } from '../../src/campaign/save';
import { staffWatch } from '../../src/campaign/staffcards';
import { retoolWatch } from '../../src/campaign/staffretools';
import { runTurnAI } from '../../src/campaign/turn';
import type { Game } from '../../src/campaign/types';
import { staffOnly } from '../../src/campaign/unitcards';
import '../../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const arg = (k: string, d: string): string => { const a = process.argv.find((x) => x.startsWith(`--${k}=`)); return a ? a.slice(k.length + 3) : d; };
const seed = Number(arg('seed', '1')), months = Number(arg('months', '36')), world = arg('world', '1') === '1';
const prep = arg('prep', ''), only = arg('only', ''), drop = arg('drop', '').split(',').filter(Boolean), verbose = arg('v', '0') === '1';

// The campaign rules the ship list turns on: every CampaignRule row that is on, by its act.
// (Read from the repository's root, where the usage above runs it: the bundle does not sit beside this file.)
const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8');
const acts: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') acts.push(m[2]);

TC.start({ human: null, view: 'grand', seed, world });
TC.r2Ship(acts.filter((x) => !drop.includes(x)));
const g: Game = loadGame(TC.save().text)!;
if (prep !== '') g.flags.staffCards = prep === '1' ? 1 : 0;
if (only) staffOnly.nats = new Set(only.split(','));

interface Tally { sent: number; refill: number; refillPp: number; rush: number; rushPp: number; cadre: number; group: number; back: number; why: Record<string, number> }
const tally: Record<string, Tally> = {};
const T = (nat: string): Tally => (tally[nat] ??= { sent: 0, refill: 0, refillPp: 0, rush: 0, rushPp: 0, cadre: 0, group: 0, back: 0, why: {} });
attackWatch.tell = (e) => { if (e.target && e.sent) T(e.nat).sent++; };
staffWatch.tell = (e) => {
  const t = T(e.nat);
  if (e.what === 'refill') { t.refill++; t.refillPp += e.paid ?? 0; t.why[e.why ?? ''] = (t.why[e.why ?? ''] ?? 0) + 1; }
  else if (e.what === 'rush') { t.rush++; t.rushPp += e.paid ?? 0; t.why[`rush-${e.why}`] = (t.why[`rush-${e.why}`] ?? 0) + 1; }
  else t[e.what]++;
  if (verbose) console.log(`  t${g.turn} ${e.nat} ${e.what} ${e.why ?? ''} ${e.corps?.name ?? e.build?.name ?? ''}${e.to ? ` -> ${e.to.name}` : ''}${e.paid ? ` paid ${e.paid}` : ''}`);
};

// 'The enemy retools' (src/campaign/staffretools.ts): each corps sent to retrain and how it ended, each order from old stocks.
const retools: string[] = [];
const training = new Map<number, string>();
let retrained = 0, cutShort = 0;
retoolWatch.tell = (e) => {
  retools.push(e.what === 'retrain' ? `t${g.turn} ${e.nat} retrains ${e.corps?.name} (${e.corps?.divs} div, ${e.paid.toFixed(1)})` : `t${g.turn} ${e.nat} buys ${e.kind} from ${e.seller} (${e.paid.toFixed(1)})`);
  if (e.corps) training.set(e.corps.id, e.nat);
  if (verbose) console.log(`  ${retools[retools.length - 1]}`);
};
// (Orders from old stocks: handed over, and the seller paid, or paid back because the seller went to war.)
const onOrder = new Map<number, { seller: string; cost: number; eta: number }>();
const sold: Record<string, number> = {};
let handed = 0, paidBack = 0;
function retoolsMonth(): void {
  const live = new Set<number>();
  for (const nat of Object.keys(g.nations)) for (const b of g.nations[nat].queue) if (b.surplus !== undefined) { live.add(b.id); onOrder.set(b.id, { seller: b.surplus, cost: b.cost, eta: b.eta }); }
  for (const [id, o] of [...onOrder]) {
    if (live.has(id)) continue;
    onOrder.delete(id);
    if (g.turn >= o.eta) { handed++; sold[o.seller] = (sold[o.seller] ?? 0) + o.cost; } else paidBack++;
  }
  for (const [id] of [...training]) {
    const c = g.corps.find((x) => x.id === id);
    if (c && !c.dead && c.retrain) continue;
    training.delete(id);
    if (c && !c.dead && c.kind === 'arm') retrained++; else cutShort++;
  }
}

const t0 = Date.now();
for (let m = 0; m < months; m++) { runTurnAI(g); retoolsMonth(); }
const md5 = createHash('md5').update(saveGame(g)).digest('hex').slice(0, 10);
console.log(`seed ${seed} months ${months} staff ${g.flags.staffCards === 1 ? 'ON' : 'off'}${only ? ` only ${only}` : ''} ${((Date.now() - t0) / 1000).toFixed(1)}s turn ${g.turn} save ${md5}`);
const won: Record<string, [number, number]> = {};
for (const r of g.reports) { const w = (won[r.attNat] ??= [0, 0]); w[0]++; if ((r as { taken?: boolean }).taken) w[1]++; }
for (const nat of arg('nats', 'GER,ITA,SOV,UK,FRA,USA,JAP,POL,FIN,ROM,HUN').split(',')) {
  const n = g.nations[nat];
  if (!n) continue;
  const t = T(nat);
  const corps = g.corps.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort');
  const divs = corps.reduce((s, c) => s + c.divs * c.str, 0), xp = corps.reduce((s, c) => s + c.xp, 0) / Math.max(1, corps.length);
  const held = g.regions.filter((r) => r.ctrl === nat);
  console.log(`${nat}${n.alive ? '' : '(fallen)'} land ${held.length} vp ${held.reduce((s, r) => s + r.vp, 0)} corps ${corps.length} divs ${divs.toFixed(0)} xp ${xp.toFixed(2)} | attacks ${t.sent} battles ${JSON.stringify(won[nat] ?? [0, 0])} | refill ${t.refill} (${t.refillPp.toFixed(0)}pp) rush ${t.rush} (${t.rushPp.toFixed(0)}pp) cadre ${t.cadre} group ${t.group} back ${t.back} ${JSON.stringify(t.why)}`);
}
if (retools.length) console.log(`retools: ${retools.length} orders (retrained ${retrained}, cut short ${cutShort}, still training ${training.size}): ${retools.join('; ')}`);
else console.log('retools: none');
if (handed + paidBack) console.log(`old stocks: ${handed} orders handed over (sellers paid ${Object.keys(sold).sort().map((k) => `${k} ${sold[k].toFixed(0)}`).join(', ')}), ${paidBack} paid back, ${onOrder.size} on the way`);
