// How well a staff under the fog reads a front (src/campaign/staffknows.ts): a war nobody plays, started as the 3D game
// starts it, and every month each country's fronts read twice, by the true map and by what its staff knows.
// Prints, by country, how the fogged reading of the enemy's defence stands to the true one (1.00 is right), and how
// often the two readings fall on different sides of the odds a staff asks before it attacks.
//
// Usage, from the repository's root:
//   npx esbuild tools/general/fogread.ts --bundle --platform=node --format=esm --outfile=dist/general-fogread.mjs --log-level=warning
//   node dist/general-fogread.mjs --seed=1 --months=40            (the staffs play under the fog)
//   node dist/general-fogread.mjs --seed=1 --months=40 --fog=0    (they play by the true map; the fogged reading then has no reports of its own to go by)
//   --world=0 keeps to the map of Europe; --nats=GER,SOV picks the countries listed; --v=1 prints every front.

import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { loadGame, saveGame } from '../../src/campaign/save';
import { fronts, temper } from '../../src/campaign/staff';
import { runTurnAI } from '../../src/campaign/turn';
import type { Game } from '../../src/campaign/types';
import '../../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const arg = (k: string, d: string): string => { const a = process.argv.find((x) => x.startsWith(`--${k}=`)); return a ? a.slice(k.length + 3) : d; };
const seed = Number(arg('seed', '1')), months = Number(arg('months', '40')), world = arg('world', '1') === '1';
const fog = arg('fog', '1') === '1', verbose = arg('v', '0') === '1', drop = arg('drop', '').split(',').filter(Boolean);

const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8');
const acts: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') acts.push(m[2]);

TC.start({ human: null, view: 'grand', seed, world });
TC.r2Ship(acts.filter((x) => !drop.includes(x) && x !== 'stafffogrule'));
const g: Game = loadGame(TC.save().text)!;
if (fog) g.flags.staffFog = 1; else delete g.flags.staffFog;

interface Row { n: number; logs: number[]; flips: number; openTrue: number; openFog: number }
const rows: Record<string, Row> = {};
const R = (nat: string): Row => (rows[nat] ??= { n: 0, logs: [], flips: 0, openTrue: 0, openFog: 0 });

function read(): void {
  for (const nat of Object.keys(g.nations)) {
    const n = g.nations[nat];
    if (!n.alive || !n.atWar.length) continue;
    const was = g.flags.staffFog;
    delete g.flags.staffFog;
    const T = fronts(g, nat);
    g.flags.staffFog = 1;
    const F = fronts(g, nat);
    if (was === undefined) delete g.flags.staffFog; else g.flags.staffFog = was;
    const at = temper(g, nat).attackAt;
    for (const t of T) {
      // The same front in both readings: the same edge.
      const f = F.find((x) => x.edge.length === t.edge.length && x.edge.every((id) => t.edge.includes(id)));
      if (!f || t.def <= 0.02) continue;
      const row = R(nat);
      row.n++;
      row.logs.push(Math.log(f.def / t.def));
      const a = t.ratio >= at, b = f.ratio >= at;
      if (a) row.openTrue++;
      if (b) row.openFog++;
      if (a !== b) row.flips++;
      if (verbose) console.log(`  t${g.turn} ${nat} v ${t.key} edge ${t.edge.length} def true ${t.def.toFixed(1)} fog ${f.def.toFixed(1)} (${(f.def / t.def).toFixed(2)}) ratio true ${t.ratio.toFixed(2)} fog ${f.ratio.toFixed(2)} asks ${at.toFixed(2)}`);
    }
  }
}

const t0 = Date.now();
for (let m = 0; m < months; m++) { read(); runTurnAI(g); }
const md5 = createHash('md5').update(saveGame(g)).digest('hex').slice(0, 10);
console.log(`seed ${seed} months ${months} staffs play ${fog ? 'UNDER THE FOG' : 'by the true map'} ${((Date.now() - t0) / 1000).toFixed(1)}s turn ${g.turn} save ${md5}`);
const pick = arg('nats', '').split(',').filter(Boolean);
const q = (xs: number[], p: number): number => { const s = [...xs].sort((a, b) => a - b); return s.length ? s[Math.min(s.length - 1, Math.floor(p * s.length))] : NaN; };
const all: number[] = [];
let flips = 0, n = 0;
for (const nat of Object.keys(rows).sort((a, b) => rows[b].n - rows[a].n)) {
  const r = rows[nat];
  all.push(...r.logs); flips += r.flips; n += r.n;
  if (pick.length ? !pick.includes(nat) : r.n < 12) continue;
  console.log(`${nat.padEnd(4)} fronts read ${String(r.n).padStart(4)} | fogged defence / true: median ${Math.exp(q(r.logs, 0.5)).toFixed(2)} (one in ten below ${Math.exp(q(r.logs, 0.1)).toFixed(2)}, one in ten above ${Math.exp(q(r.logs, 0.9)).toFixed(2)}) | would open: true ${r.openTrue} fog ${r.openFog}, differ ${r.flips}`);
}
console.log(`ALL  fronts read ${n} | median ${Math.exp(q(all, 0.5)).toFixed(2)} (p10 ${Math.exp(q(all, 0.1)).toFixed(2)}, p25 ${Math.exp(q(all, 0.25)).toFixed(2)}, p75 ${Math.exp(q(all, 0.75)).toFixed(2)}, p90 ${Math.exp(q(all, 0.9)).toFixed(2)}) | readings on different sides of the odds asked: ${flips} of ${n} (${(100 * flips / Math.max(1, n)).toFixed(1)}%)`);
const alive = ['GER', 'ITA', 'SOV', 'UK', 'FRA', 'USA', 'JAP', 'JPN', 'POL', 'CHI', 'CHN'].filter((x) => g.nations[x]).map((x) => `${x}${g.nations[x].alive ? '' : '(fallen)'} ${g.regions.filter((r) => r.ctrl === x).length}`).join(', ');
console.log(`ground held: ${alive}`);
