// Writes a whole battle as he plays it, for the film maker (Tools/land_film): every rule and option of the ship list
// (Release2Ship.cpp) as his game has them, and the field as the game lays it, so that the men and the vehicles go round the
// houses and through the hedges' gates as on his Mac. deltas.ts beside it knows neither, so its men walk through houses,
// and the film maker leaves those houses out; a film of this one is made with LAND_FILM_NO_WAYS=1.
//
// Built and run by record.sh:  node record.mjs <out folder> <ticket file or set piece> [seed] [words] [seconds a tick]
//   words: rules on, or off with "no" before them, on top of the ship list (none: "-").
import { execFileSync } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import '../../Rules/land-bridge';
import { LiveBattle, LiveKeeper, type LiveDelta } from '../../../../src/battle/land/live';

const [folder, what, seedArg = '0', wordsArg = '-', tickArg = '0.5'] = process.argv.slice(2);
const SHIP = readFileSync(process.env.SHIP!, 'utf8');
const rows = (kind: string): [string, boolean][] => [...SHIP.matchAll(new RegExp(`EKind::${kind}, TEXT\\("(?:[^"\\\\]|\\\\.)*"\\), TEXT\\("(?:[^"\\\\]|\\\\.)*"\\), TEXT\\("([^"]*)"\\), (true|false)`, 'g'))].map((m) => [m[1], m[2] === 'true']);
const opts: Record<string, unknown> = { me: null, platoons: false, ...Object.fromEntries(rows('LandRule')) };
for (const w of wordsArg.split(',').filter((x) => x && x !== '-')) opts[w.replace(/^no/, '')] = !w.startsWith('no');
const looks = rows('TrialWord').filter((r) => r[1]).map((r) => r[0]).join(',');

const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => unknown> }).TC;
let live: LiveBattle | undefined;
const head = LiveBattle.prototype.header;
LiveBattle.prototype.header = function (this: LiveBattle, ...a: Parameters<typeof head>) { live = this; return head.apply(this, a); };
const file = what.endsWith('.json') ? JSON.parse(readFileSync(what, 'utf8')) : null;
if (file && Number(seedArg)) file.ticket.seed = (file.ticket.seed + Number(seedArg) * 7919) >>> 0;
const header = (file ? TC.landStartTicket(file, opts) : TC.landStart(what, Number(seedArg) || undefined, opts)) as Record<string, unknown>;
if (!live) throw new Error('the bridge wrote no header');

mkdirSync(folder, { recursive: true });
const h = join(folder, 'header.json'), f = join(folder, 'field.json');
writeFileSync(h, JSON.stringify(header));
execFileSync(process.env.FIELD!, [h, f], { stdio: 'ignore', env: { ...process.env, LAND_FIELD_TRIAL: looks } });
const F = JSON.parse(readFileSync(f, 'utf8')) as { hedges: unknown[]; gates: unknown[]; solids: unknown[]; decks: unknown[] };
TC.landHedges(F.hedges, F.gates, F.solids, F.decks);
TC.landBegin();

const deltas: LiveDelta[] = [];
for (let i = 0; !live.sim.over && i < 100000; i++) deltas.push(live.tick(Number(tickArg), 1000));
const last = deltas[deltas.length - 1], phases = new Map<number, unknown[]>();
for (const d of deltas) for (const p of d.phases) phases.set(p.b, [...(phases.get(p.b) ?? []), ...p.ph]);
const whole = {
  ...header, live: false, men: LiveKeeper.assemble(deltas), rounds: deltas.flatMap((d) => d.rounds), events: deltas.flatMap((d) => d.events), views: deltas.flatMap((d) => d.views),
  phases: [...phases.entries()].map(([b, ph]) => ({ b, ph })), contact: deltas.find((d) => d.contact !== null)?.contact ?? null, over: last.over ?? null, end: last.end ?? last.t,
};
writeFileSync(join(folder, 'whole.json'), JSON.stringify(whole));
console.log(`${what.replace(/.*\//, '')}: to t=${last.t}, contact ${whole.contact}; ${F.hedges.length} hedges, ${F.solids.length} houses and walls; ${whole.men.length} tracks, ${whole.rounds.length} rounds`);
