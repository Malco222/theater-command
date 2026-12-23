// Does a computer staff peek? The proof for 'The enemy under your fog' (src/campaign/staffknows.ts): a war nobody plays,
// started as the 3D game starts it, and as a country's month comes up the same month is played twice from the same
// save: once as it stands, and once with everything that country cannot know about its enemies shuffled. Whatever it
// orders differently, it read off the true map. Like marking the backs of the cards you are not shown and seeing
// whether the other player bets differently.
//
// What is shuffled (--what=, one or several):
//   army   enemy corps in ground its side has no sight of: their kind, order, experience and posture change hands
//          among that country's unseen corps, and each stands somewhere else in that country's unseen ground (the
//          army's size, which anyone may know to the nearest ten divisions, stays)
//   air    enemy air groups on fields out of its sight: their strength changes hands and each flies from another such field
//   books  enemy treasuries, orders in the works and research under way
//   plans  what the enemy staffs have in mind (their flags: efforts, targets, descents)
//
// Usage, from the repository's root:
//   npx esbuild tools/general/peek.ts --bundle --platform=node --format=esm --sourcemap --outfile=dist/general-peek.mjs --log-level=warning
//   node dist/general-peek.mjs --seed=1 --from=2 --months=30 --what=army            (every country at war, every month)
//   node dist/general-peek.mjs --seed=1 --months=30 --what=army --nats=GER,SOV --every=3 --v=1
//   --hard=1 does not shuffle but overdoes it: his unseen army all veteran tanks, massed in the nearest unseen ground;
//   his unseen fighters all on the nearest unseen field. A staff that peeks at all should take fright.
//   --fog=0 plays with the switch off, for comparison: how much a staff that sees the true map changes its orders.
//   --scouts=0 and --strikes=0 leave out what a staff may honestly learn or read in the air (see below).
//   --trace=army lists the lines of the rules that read an unseen corps' strength, kind or order in those months.

import { readFileSync } from 'node:fs';
import { Rng, hashString } from '../../src/core/rng';
import { allied, atWar } from '../../src/campaign/game';
import { SIGHT, sightOf } from '../../src/campaign/intel';
import { loadGame, saveGame } from '../../src/campaign/save';
import { staffKnows } from '../../src/campaign/staffknows';
import { AIRWAR, CARRIERS } from '../../src/campaign/air';
import { stepAI } from '../../src/campaign/turn';
import type { Corps, Game } from '../../src/campaign/types';
import '../../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const arg = (k: string, d: string): string => { const a = process.argv.find((x) => x.startsWith(`--${k}=`)); return a ? a.slice(k.length + 3) : d; };
const seed = Number(arg('seed', '1')), from = Number(arg('from', '2')), months = Number(arg('months', '30')), every = Number(arg('every', '1')), world = arg('world', '1') === '1';
const what = arg('what', 'army').split(','), nats = arg('nats', '').split(',').filter(Boolean), fog = arg('fog', '1') === '1', verbose = arg('v', '0') === '1';
const hard = arg('hard', '0') === '1', trace = arg('trace', ''), drop = arg('drop', '').split(',').filter(Boolean);

// (--scouts=0: no staff photographs a target first. What a flight shows it that month is honestly seen, and marks no peek.)
if (arg('scouts', '1') === '0') AIRWAR.fog.scouts = 0;
// (--strikes=0: no strikes on ships, which staff and player alike weigh on the true fighters over the sea.)
if (arg('strikes', '1') === '0') CARRIERS.ai.success = 2;

const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8');
const acts: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') acts.push(m[2]);
TC.start({ human: null, view: 'grand', seed, world });
TC.r2Ship(acts.filter((x) => !drop.includes(x)));
const g: Game = loadGame(TC.save().text)!;
if (fog) g.flags.staffFog = 1; else delete g.flags.staffFog;

/** The enemy corps this country's side cannot see and has no report of. */
function unseen(x: Game, nat: string): Corps[] {
  const was = x.flags.staffFog;
  x.flags.staffFog = 1;
  const s = sightOf(x, nat);
  const out = x.corps.filter((c) => !c.dead && c.reg >= 0 && atWar(x, nat, c.nat) && !allied(x, nat, c.nat) && c.kind !== 'fort' && c.town === undefined && c.joint === undefined && s[c.reg] === SIGHT.none && staffKnows(x, nat, c).level === 'none');
  if (was === undefined) delete x.flags.staffFog; else x.flags.staffFog = was;
  return out;
}

function shuffle(x: Game, nat: string): number {
  const rng = new Rng(hashString(`peek:${seed}:${x.turn}:${nat}`));
  const mix = <T>(a: T[]): T[] => { for (let i = a.length - 1; i > 0; i--) { const j = Math.floor(rng.next() * (i + 1)); [a[i], a[j]] = [a[j], a[i]]; } return a; };
  let n = 0;
  const s = sightOf(x, nat);
  const away = x.regions.map(() => 999);
  let ring = x.regions.filter((r) => r.ctrl !== null && (r.ctrl === nat || allied(x, r.ctrl, nat))).map((r) => r.id);
  for (let d = 0; ring.length; d++) { const next: number[] = []; for (const id of ring) if (away[id] === 999) { away[id] = d; next.push(...x.regions[id].nb); } ring = next.filter((j) => away[j] === 999); }
  if (what.includes('army')) {
    const by = new Map<string, Corps[]>();
    for (const c of unseen(x, nat)) { const l = by.get(c.nat); if (l) l.push(c); else by.set(c.nat, [c]); }
    for (const [e, list] of by) {
      const ground = x.regions.filter((r) => r.ctrl === e && s[r.id] === SIGHT.none).map((r) => r.id);
      const traits = hard ? list.map(() => ({ kind: 'arm' as const, org: 1, xp: 1, dug: false, dugFor: 0, hold: false })) : mix(list.map((c) => ({ kind: c.kind, org: c.org, xp: c.xp, dug: c.dug, dugFor: c.dugFor, hold: c.hold })));
      // (Hard: his whole unseen army becomes veteran tanks and gathers in the unseen ground nearest this country's.)
      if (hard) ground.sort((p, q) => away[p] - away[q]).splice(3);
      list.forEach((c, i) => {
        Object.assign(c, traits[i]);
        const to = ground[Math.floor(rng.next() * ground.length)];
        const was = x.regions[c.reg];
        was.units.splice(was.units.indexOf(c), 1);
        c.reg = to;
        x.regions[to].units.push(c);
        n++;
      });
    }
    x.supplyDirty = true;
  }
  if (what.includes('air')) {
    const by = new Map<string, Game['airFleets']>();
    for (const f of x.airFleets) if (f.ship === undefined && f.base >= 0 && atWar(x, nat, f.nat) && s[f.base] === SIGHT.none) { const l = by.get(f.nat); if (l) l.push(f); else by.set(f.nat, [f]); }
    for (const list of by.values()) {
      const near = [...list].sort((p, q) => away[p.base] - away[q.base])[0].base;
      const at = hard ? list.map(() => near) : mix(list.map((f) => f.base)), size = hard ? list.map((f) => (f.ftr + f.bmr) * 3) : mix(list.map((f) => f.ftr + f.bmr));
      list.forEach((f, i) => { f.base = at[i]; const was = f.ftr + f.bmr, k = was > 0 ? size[i] / was : 1; f.ftr = Math.round(f.ftr * k); f.bmr = Math.round(f.bmr * k); n++; });
    }
  }
  if (what.includes('books')) for (const e of x.nations[nat].atWar) { const N = x.nations[e]; if (!N?.alive) continue; N.pp = N.pp * 3 + 50; N.queue = []; n++; }
  if (what.includes('plans')) for (const e of x.nations[nat].atWar) for (const k of Object.keys(x.flags)) if (k.startsWith('st:') && k.split(':').some((w) => w === e) && !k.split(':').includes(nat)) { delete x.flags[k]; n++; }
  return n;
}

/** What a country ordered and has at its month's end, by kind of order. */
function orders(x: Game, nat: string): Record<string, string> {
  const own = Object.keys(x.flags).filter((k) => k.split(':').includes(nat)).sort().map((k) => `${k}=${x.flags[k]}`);
  return {
    marches: x.corps.filter((c) => c.nat === nat && !c.dead).map((c) => `${c.id}@${c.reg}${c.town !== undefined ? 't' : ''}${c.hold ? 'h' : ''}`).join(' '),
    battles: x.reports.filter((r) => r.turn === g.turn && r.attNat === nat).map((r) => r.region).join(' '),
    air: x.airFleets.filter((f) => f.nat === nat).map((f) => `${f.id}@${f.base}/${f.mission}/${f.target}`).join(' '),
    fleets: x.fleets.filter((f) => f.nat === nat).map((f) => `${f.id}@${f.base}/${f.station}/${f.duty}/${f.stance}`).join(' '),
    works: JSON.stringify(x.nations[nat].queue),
    research: JSON.stringify(x.nations[nat].tech?.work ?? ''),
    plans: own.join(' '),
  };
}

const lines = new Map<string, number>();
/** The unseen corps made to tell who reads them: every read of a secret of theirs, by the line of the rules that asked. */
function wire(x: Game, nat: string): void {
  const secret = new Set(['kind', 'str', 'org', 'xp', 'divs', 'dug', 'dugFor', 'hold']);
  for (const c of unseen(x, nat)) {
    const v: Record<string, unknown> = {};
    for (const k of secret) {
      v[k] = (c as unknown as Record<string, unknown>)[k];
      Object.defineProperty(c, k, {
        enumerable: true, configurable: true,
        get() {
          const at = (new Error().stack ?? '').split('\n').slice(2, 9).map((l) => l.trim().replace(/^at /, '').replace(/ \(.*[\/]([\w.-]+:\d+):\d+\)$/, ' $1')).map((l) => l.replace(/^(\S+) .*?([\w.-]+:\d+)$/, '$1 $2')).join(' < ');
          lines.set(at, (lines.get(at) ?? 0) + 1);
          return v[k];
        },
        set(y) { v[k] = y; },
      });
    }
  }
}

const tally: Record<string, Record<string, number>> = {};
let played = 0, moved = 0;
const last = from + months;
while (g.turn < last) {
  const nat = g.order[g.phase];
  if (g.turn >= from && (g.turn - from) % every === 0 && (!nats.length || nats.includes(nat)) && g.nations[nat]?.alive && g.nations[nat].atWar.length) {
    const save = saveGame(g);
    if (trace) { const t = loadGame(save)!; wire(t, nat); stepAI(t); }
    else {
      const a = loadGame(save)!, b = loadGame(save)!;
      const n = shuffle(b, nat);
      if (n) {
        played++; moved += n;
        if (verbose) console.log(`t${g.turn} ${nat} shuffled ${n}`);
        stepAI(a); stepAI(b);
        const A = orders(a, nat), B = orders(b, nat);
        const T = (tally[nat] ??= { months: 0 });
        T.months++;
        for (const k of Object.keys(A)) if (A[k] !== B[k]) {
          T[k] = (T[k] ?? 0) + 1;
          if (verbose) {
            const p = A[k].split(' '), q = new Set(B[k].split(' ')), gone = p.filter((w) => !q.has(w)), P = new Set(p), come = [...q].filter((w) => !P.has(w));
            const name = (w: string): string => w.replace(/^(\d+)@(\d+)/, (_, c, r) => `${g.corps.find((y) => y.id === +c)?.name ?? c}@${g.regions[+r]?.name ?? r}`);
            console.log(`t${g.turn} ${nat} ${k}: ${gone.slice(0, 6).map(k === 'marches' ? name : String).join(', ')} -> ${come.slice(0, 6).map(k === 'marches' ? name : String).join(', ')}`.slice(0, 400));
          }
        }
      }
    }
  }
  stepAI(g);
}
if (trace) {
  const top = [...lines].sort((a, b) => b[1] - a[1]);
  console.log(`${top.length} ways an unseen corps' secrets were read`);
  for (const [k, v] of top.slice(0, Number(arg('top', '80')))) console.log(String(v).padStart(8), k);
} else {
  console.log(`seed ${seed} months ${from} to ${last - 1} shuffled ${what.join('+')} fog ${fog ? 'ON' : 'off'}: ${played} months of a country at war played twice, ${(moved / Math.max(1, played)).toFixed(0)} secrets shuffled in each`);
  const kinds = ['marches', 'battles', 'air', 'fleets', 'works', 'research', 'plans'];
  const sum: Record<string, number> = {};
  for (const nat of Object.keys(tally).sort((a, b) => tally[b].months - tally[a].months)) {
    const T = tally[nat];
    for (const k of kinds) sum[k] = (sum[k] ?? 0) + (T[k] ?? 0);
    if (nats.length || T.months >= 6) console.log(`${nat.padEnd(4)} ${String(T.months).padStart(3)} months | ${kinds.map((k) => `${k} ${T[k] ?? 0}`).join(', ')}`);
  }
  console.log(`ALL  ${String(played).padStart(3)} months | ordered differently: ${kinds.map((k) => `${k} ${sum[k] ?? 0} (${(100 * (sum[k] ?? 0) / Math.max(1, played)).toFixed(0)}%)`).join(', ')}`);
}
