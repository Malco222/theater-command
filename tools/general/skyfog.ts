// How well does an air staff under the fog know the enemy's air force? (The enemy under your fog, src/campaign/airfog.ts
// skiesReckoned; data/campaign/stafffog.json 'air'.) Plays a war nobody plays, started as the 3D game starts it, and every
// third month, for each country at war:
//   - the enemy aircraft within 1,500 km of its ground as it reckons them, beside those truly there (the reading);
//   - how full the enemy airfields it knows nothing of really are, by kind of field (what 'fill' should be).
//
// Usage, from the repository's root:
//   npx esbuild tools/general/skyfog.ts --bundle --platform=node --format=esm --outfile=dist/general-skyfog.mjs --log-level=warning
//   node dist/general-skyfog.mjs --seed=1 --months=42

import { readFileSync } from 'node:fs';
import { atWar } from '../../src/campaign/game';
import { sightOf } from '../../src/campaign/intel';
import { AIR, km } from '../../src/campaign/air';
import { skiesReckoned } from '../../src/campaign/airfog';
import { fieldKnown, roomBuilt } from '../../src/campaign/fieldstate';
import { loadGame } from '../../src/campaign/save';
import { stepAI } from '../../src/campaign/turn';
import type { Game } from '../../src/campaign/types';
import '../../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const arg = (k: string, d: string): string => { const a = process.argv.find((x) => x.startsWith(`--${k}=`)); return a ? a.slice(k.length + 3) : d; };
const seed = Number(arg('seed', '1')), months = Number(arg('months', '42')), NEAR = Number(arg('near', '1500'));

const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8');
const acts: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') acts.push(m[2]);
TC.start({ human: null, view: 'grand', seed, world: true });
TC.r2Ship(acts);
const g: Game = loadGame(TC.save().text)!;

const fill: Record<string, { n: number; room: number; air: number; ftr: number }> = {};
const reads: number[] = [];
const by: Record<string, { seen: number; met: number; field: number; truth: number }> = {};
let last = 0;
while (g.turn < months) {
  if (g.turn !== last && g.turn % 3 === 0) {
    last = g.turn;
    for (const nat of g.order) {
      if (!g.nations[nat]?.alive || !g.nations[nat].atWar.length) continue;
      const list = skiesReckoned(g, nat);
      if (!list) continue;
      const mine = g.regions.filter((r) => r.ctrl === nat).map((r) => r.id);
      const near = (base: number): boolean => base >= 0 && mine.some((m) => km(g, base, m) <= NEAR);
      let truth = 0;
      for (const f of g.airFleets) if (f.ship === undefined && atWar(g, nat, f.nat) && near(f.base)) truth += f.ftr + f.bmr;
      const T = (by[nat] ??= { seen: 0, met: 0, field: 0, truth: 0 });
      let reckoned = 0;
      for (const x of list) if (x.ship === undefined && near(x.base)) { reckoned += x.ftr + x.bmr; T[x.how] += x.ftr + x.bmr; }
      T.truth += truth;
      if (truth >= 50) reads.push(reckoned / truth);
      // The fields it knows nothing of: what really stands on them.
      const sight = sightOf(g, nat);
      const named = new Set(list.filter((x) => x.how !== 'field').map((x) => x.base));
      for (const r of g.regions) {
        if (!r.ctrl || !atWar(g, nat, r.ctrl) || !near(r.id) || fieldKnown(g, nat, r.id, sight) || named.has(r.id)) continue;
        const room = roomBuilt(g, r.id);
        if (room <= 0) continue;
        const cap = g.nations[r.ctrl]?.capital === r.id;
        const k = AIR.production[r.ctrl] ? (cap ? 'capital' : r.overseas ? 'far' : r.owner === r.ctrl ? 'home' : 'held') : cap ? 'small' : 'small, not its capital';
        const F = (fill[k] ??= { n: 0, room: 0, air: 0, ftr: 0 });
        F.n++; F.room += room;
        for (const f of g.airFleets) if (f.ship === undefined && f.base === r.id) { F.air += f.ftr + f.bmr; F.ftr += f.ftr; }
      }
    }
  }
  stepAI(g);
}
reads.sort((a, b) => a - b);
const q = (p: number): string => (reads.length ? reads[Math.min(reads.length - 1, Math.floor(p * reads.length))].toFixed(2) : '-');
console.log(`seed ${seed} to month ${months}: enemy aircraft within ${NEAR} km, reckoned over true, ${reads.length} readings: low ${q(0.1)} middle ${q(0.5)} high ${q(0.9)}`);
for (const nat of Object.keys(by).sort((a, b) => by[b].truth - by[a].truth).slice(0, 8)) { const T = by[nat]; console.log(`  ${nat.padEnd(4)} true ${Math.round(T.truth)} reckoned ${Math.round(T.seen + T.met + T.field)} (seen ${Math.round(T.seen)}, met ${Math.round(T.met)}, by the field ${Math.round(T.field)})`); }
for (const k of Object.keys(fill).sort()) { const F = fill[k]; console.log(`  fields it knows nothing of, ${k.padEnd(24)} ${String(F.n).padStart(5)}: fill ${(F.air / F.room).toFixed(3)}, fighters ${(F.ftr / Math.max(1, F.air)).toFixed(2)}`); }
