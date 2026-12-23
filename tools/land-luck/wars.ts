// Whole computer-played wars with luck like real battles off and on, from the same seeds, started as his game starts one:
// a grand campaign with every campaign rule on his ship list (Release2Ship.cpp's CampaignRule rows that are on).
// For each war: provinces that changed hands, the attacks and how they went by the odds, the men they cost, and who
// holds what. Not a test and not shipped. Run by tools/land-luck/run.sh wars.
//
//   node wars.mjs <out.jsonl> <months> <seed,seed,...> <off|on>[,<off|on>] [flag=value ...]
import '../../unreal/TheaterCommand/Rules/campaign-bridge';
import { appendFileSync, existsSync, readFileSync } from 'node:fs';
import { loadGame } from '../../src/campaign/save';
import { setRealLuck } from '../../src/campaign/realluck';
import { stepAI } from '../../src/campaign/turn';
import type { Game } from '../../src/campaign/types';

const [out, months, seeds, arms, ...extra] = process.argv.slice(2);
const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => unknown> }).TC;
const ship = [...readFileSync(`${process.env.TREE ?? '.'}/unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp`, 'utf8').matchAll(/EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("[^"]*"\), TEXT\("([^"]*)"\), true/g)].map((m) => m[1]);
const BANDS: [number, number][] = [[0, 0.8], [0.8, 1.2], [1.2, 1.7], [1.7, 2.5], [2.5, 4], [4, 1e9]];

function opened(seed: number, on: boolean): Game {
  TC.start({ human: null, view: 'grand', seed });
  TC.r2Ship(ship);
  const g = loadGame((TC.save() as { text: string }).text) as Game;
  setRealLuck(g, on);
  for (const x of extra) { const [k, v] = x.split('='); g.flags[k] = Number(v); }
  return g;
}

const had = new Set(existsSync(out) ? readFileSync(out, 'utf8').split('\n').filter(Boolean).map((l) => { const r = JSON.parse(l); return `${r.seed}:${r.arm}:${r.months}`; }) : []);
for (const seed of seeds.split(',').map(Number)) for (const arm of arms.split(',')) {
  if (had.has(`${seed}:${arm}:${Number(months)}`)) continue;
  const g = opened(seed, arm === 'on'), hold = g.regions.map((r) => r.ctrl), first = [...hold];
  let hands = 0, seen = 0;
  const by = BANDS.map(() => ({ n: 0, won: 0, said: 0 })), town = { n: 0, won: 0, said: 0 };
  let attLost = 0, defLost = 0, prisoners = 0, walks = 0;
  const pace: number[] = [], fell: Record<string, number> = {};
  for (let i = 0; i < 1e6 && g.turn <= Number(months); i++) {
    const t = g.turn;
    stepAI(g);
    for (const r of g.reports) {
      if (r.id <= seen) continue;
      seen = r.id;
      if (r.yielded) { walks++; continue; }
      // (the card's odds: a report's own 'odds' is the day's result, the odds times the luck)
      const card = r.aPower / Math.max(1e-6, r.dPower), b = r.town ? town : by[BANDS.findIndex(([a, z]) => card >= a && card < z)];
      b.said += r.town ? 0 : arm === 'on' ? Math.max(0, 1 - 0.438 / Math.max(1e-6, card)) : Math.max(0, Math.min(1, (1.2 - 1.2 / Math.max(1e-6, card)) / 0.4));
      b.n++;
      if (r.town ? r.taken : /victory/.test(r.level)) b.won++;
      attLost += r.attLost; defLost += r.defLost; prisoners += r.prisoners;
    }
    if (g.turn === t) continue;
    let moved = 0;
    g.regions.forEach((r, j) => { if (r.ctrl !== hold[j]) { hold[j] = r.ctrl; moved++; } });
    hands += moved; pace.push(moved);
    for (const [n, N] of Object.entries(g.nations)) if (!N.alive && fell[n] === undefined && (N as { alive: boolean }).alive === false) fell[n] = g.turn;
  }
  const count = (who: string[]): Record<string, number> => who.reduce<Record<string, number>>((a, n) => { a[n] = (a[n] ?? 0) + 1; return a; }, {});
  const now = count(hold), was = count(first), top = Object.fromEntries(Object.entries(now).filter(([n, v]) => v >= 8 || (was[n] ?? 0) - v >= 5 || v - (was[n] ?? 0) >= 3).map(([n, v]) => [n, [was[n] ?? 0, v]]));
  const men = Object.fromEntries(['GER', 'SOV', 'UK', 'USA', 'JAP', 'ITA', 'FRA'].map((n) => [n, g.corps.filter((c) => !c.dead && c.nat === n).length]));
  appendFileSync(out, JSON.stringify({ seed, arm, months: Number(months), ship: ship.length, hands, pace, attacks: by, town, walks, attLost, defLost, prisoners, holds: top, corps: men, fell }) + '\n');
}
