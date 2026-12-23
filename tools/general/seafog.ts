// What the computer's admirals know of enemy ships (src/campaign/staffknows.ts and navy.ts): a war nobody plays, started
// as the 3D game starts it. Every month each country at war looks at each enemy fleet at sea, and the tool counts how
// it is known (identified, only reported, not found), how many ships stand behind each word of a report, and how the
// admirals' reckoning of a sea stands to the truth. At the end: the ships each navy has left.
//
// Usage, from the repository's root:
//   npx esbuild tools/general/seafog.ts --bundle --platform=node --format=esm --outfile=dist/general-seafog.mjs --log-level=warning
//   node dist/general-seafog.mjs --seed=1 --months=40             (the whole ship list)
//   node dist/general-seafog.mjs --seed=1 --months=40 --drop=stafffogrule     (the admirals by the true map)

import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { atWar } from '../../src/campaign/game';
import { fleetFound } from '../../src/campaign/carriers';
import { CLASSES, atSea, fleetPower, seaReckoned, seaSide, surfaceShips } from '../../src/campaign/navy';
import { loadGame, saveGame } from '../../src/campaign/save';
import { runTurnAI } from '../../src/campaign/turn';
import type { Game } from '../../src/campaign/types';
import '../../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const arg = (k: string, d: string): string => { const a = process.argv.find((x) => x.startsWith(`--${k}=`)); return a ? a.slice(k.length + 3) : d; };
const seed = Number(arg('seed', '1')), months = Number(arg('months', '40')), drop = arg('drop', '').split(',').filter(Boolean);
const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8');
const acts: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true' && !drop.includes(m[2].split(':')[0])) acts.push(m[2]);
TC.start({ human: null, view: 'grand', seed, world: true });
TC.r2Ship(acts);
const g: Game = loadGame(TC.save().text)!;

const known: Record<string, number> = {};
const ships: Record<string, number[]> = {};
const reads: number[] = [];
let blind = 0, seas = 0;
const q = (a: number[], p: number): number => { const s = [...a].sort((x, y) => x - y); return s.length ? s[Math.min(s.length - 1, Math.floor(p * s.length))] : NaN; };
function look(): void {
  for (const nat of Object.keys(g.nations)) {
    const n = g.nations[nat];
    if (!n.alive || !n.atWar.length || !g.fleets.some((f) => f.nat === nat)) continue;
    const zones = new Set<number>();
    for (const f of g.fleets) {
      if (!atSea(f) || !atWar(g, nat, f.nat)) continue;
      const s = surfaceShips(f), k = fleetFound(g, f, nat);
      known[`${s > 0 ? 'ships' : 'boats'} ${k}`] = (known[`${s > 0 ? 'ships' : 'boats'} ${k}`] ?? 0) + 1;
      if (s > 0) zones.add(f.zone);
    }
    for (const z of zones) {
      const t = seaSide(g, z, nat, true).ships, r = seaReckoned(g, z, nat).ships;
      seas++;
      if (t > 0 && r <= 0) blind++; else if (t > 0) reads.push(r / t);
    }
  }
  for (const f of g.fleets) {
    if (!atSea(f)) continue;
    const s = surfaceShips(f);
    (ships[s <= 0 ? 'boats' : s <= 6 ? 'few' : s <= 20 ? 'small' : 'fleet'] ??= []).push(s <= 0 ? f.ships.ss : s);
  }
}
const t0 = Date.now();
for (let m = 0; m < months; m++) { look(); runTurnAI(g); }
const md5 = createHash('md5').update(saveGame(g)).digest('hex').slice(0, 10);
console.log(`seed ${seed} months ${months} admirals ${acts.some((a) => a.startsWith('stafffogrule')) ? 'UNDER THE FOG' : 'by the true map'} ${((Date.now() - t0) / 1000).toFixed(1)}s save ${md5}`);
const all = (k: string): number => ['exact', 'report', 'none'].reduce((s, x) => s + (known[`${k} ${x}`] ?? 0), 0);
for (const k of ['ships', 'boats']) console.log(`  enemy ${k} at sea, looks ${all(k)}: ${['exact', 'report', 'none'].map((x) => `${x} ${Math.round(100 * (known[`${k} ${x}`] ?? 0) / Math.max(1, all(k)))}%`).join(', ')}`);
for (const k of ['few', 'small', 'fleet', 'boats']) if (ships[k]) console.log(`  a report's word '${k}': ${ships[k].length} fleet-months, ships median ${q(ships[k], 0.5)}, mean ${(ships[k].reduce((a, b) => a + b, 0) / ships[k].length).toFixed(1)}, from ${q(ships[k], 0.1)} to ${q(ships[k], 0.9)}`);
console.log(`  seas with enemy ships ${seas}: nothing known of them ${Math.round(100 * blind / Math.max(1, seas))}%; where something is, reckoned to true ${q(reads, 0.1).toFixed(2)} / ${q(reads, 0.5).toFixed(2)} / ${q(reads, 0.9).toFixed(2)} (low, middle, high)`);
const left = Object.keys(g.nations).map((nat) => { const t = CLASSES.map((c) => g.fleets.filter((f) => f.nat === nat).reduce((s, f) => s + f.ships[c], 0)); return { nat, t, p: g.fleets.filter((f) => f.nat === nat).reduce((s, f) => s + fleetPower(g, f), 0) }; }).filter((x) => x.t.some(Boolean)).sort((a, b) => b.p - a.p).slice(0, 7);
console.log(`  left (${CLASSES.join(' ')}): ${left.map((x) => `${x.nat} ${x.t.join('/')}`).join('  ')}`);
