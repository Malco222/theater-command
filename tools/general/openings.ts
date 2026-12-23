// Who takes a chance, when, against whom and why: a war nobody plays (or one with a seat that passes every month),
// started as the 3D game starts it, with 'Countries take their chance' (src/campaign/opening.ts) on or off.
// For measuring the rule over many seeds: it shows, it is different from war to war, and off is the war it was.
//
// Usage, from the repository's root:
//   npx esbuild tools/general/openings.ts --bundle --platform=node --format=esm --outfile=dist/general-openings.mjs --log-level=warning
//   node dist/general-openings.mjs --seed=1 --months=48                 (the rule on, the ship list as it stands besides)
//   node dist/general-openings.mjs --seed=1 --months=48 --on=0          (the rule off: the war it was)
//   node dist/general-openings.mjs --seed=1 --months=48 --fog=1         ('The enemy under your fog' on as well)
//   node dist/general-openings.mjs --seed=1 --months=48 --stop=5        (another stop of the history dial)
//   node dist/general-openings.mjs --seed=1 --months=48 --human=FRA     (a seat that only ends its months: the news it is given)
//   node dist/general-openings.mjs --load=war.save.json --months=12      (a saved war carried on, its seat only ending its months, its switches as saved)
//   --taste=1 prints what each great power's staff was dealt; --v=1 every reading that passed.

import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { couldPounce, openingFor, openingWatch, pounceRead, tasteOf, tiedRead } from '../../src/campaign/opening';
import { loadGame, saveGame } from '../../src/campaign/save';
import { characterOf, offensiveWatch, opsOf, prospect } from '../../src/campaign/staff';
import { turnToDate } from '../../src/core/ticket';
import { beginHuman, endHuman, humanUp, runTurnAI, stepAI } from '../../src/campaign/turn';
import type { Game } from '../../src/campaign/types';
import '../../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const arg = (k: string, d: string): string => { const a = process.argv.find((x) => x.startsWith(`--${k}=`)); return a ? a.slice(k.length + 3) : d; };
const seed = Number(arg('seed', '1')), months = Number(arg('months', '48')), on = arg('on', '1') === '1', fog = arg('fog', '0') === '1';
const stop = Number(arg('stop', '0')), showTaste = arg('taste', '0') === '1', verbose = arg('v', '0') === '1', saved = arg('load', '');
let human = arg('human', '');

const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8');
const acts: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') acts.push(m[2]);

let g: Game;
if (saved) {
  // (A saved war, with the switches it was saved with: --on=0 alone turns the chances off in it.)
  g = loadGame(readFileSync(saved, 'utf8'))!;
  if (!g) throw new Error(`${saved}: not a saved war`);
  human = g.human ?? '';
  if (!on) delete g.flags.openings;
} else {
  TC.start({ human: human || null, view: 'grand', seed, world: true });
  TC.r2Ship(acts.filter((x) => x !== 'openingsrule' && x !== 'stafffogrule'));
  g = loadGame(TC.save().text)!;
  if (on) g.flags.openings = 1; else delete g.flags.openings;
  if (fog) g.flags.staffFog = 1; else delete g.flags.staffFog;
}
if (stop) g.flags.hist = stop;

const MONTHS = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'];
const when = (t: number): string => { const d = turnToDate(t); return `${MONTHS[d.month]} ${d.year}`; };
const log: string[] = [];
const count: Record<string, number> = {};
openingWatch.tell = (e) => {
  count[e.what] = (count[e.what] ?? 0) + 1;
  const why = e.why === 'took' ? `it holds ${e.friend}` : e.why === 'help' ? `to help ${e.friend}` : e.why === 'tied' ? `tied ${(e.tied ?? 0).toFixed(2)} against ${e.with ?? '?'}` : '';
  log.push(`  ${when(e.turn)}  ${e.nat} ${e.what === 'attack' ? 'opens an offensive on' : e.what === 'local' ? 'strikes at a weak point of' : e.what === 'effort' ? 'names a main effort against' : e.what === 'up' ? 'brings its army up against' : e.what === 'off' ? 'stands down from' : 'declares war on'} ${e.on}${why ? ` (${why}${e.ask !== undefined ? `, odds x${e.ask.toFixed(2)}` : ''})` : ''}`);
};

if (showTaste) for (const nat of ['GER', 'ITA', 'SOV', 'UK', 'FRA', 'USA', 'JAP', 'ESP', 'TUR', 'HUN', 'ROM', 'BUL']) {
  if (!g.nations[nat]) continue;
  const t = tasteOf(g, nat);
  console.log(`  ${nat} ${characterOf(g, nat)}: eye ${t.eye.toFixed(2)} appetite ${t.appetite.toFixed(2)} loyalty ${t.loyalty.toFixed(2)} keen ${t.keen.toFixed(2)} prep ${t.prep}`);
}

// (--v=1) Every front a staff weighed with an opening in sight, and at peace every country it could go for.
if (verbose) offensiveWatch.tell = (e) => {
  if (e.own || (e.how !== 'quiet' && e.how !== 'opened' && e.how !== 'eager')) return;
  const O = openingFor(g, e.nat, e.front);
  if (O) console.log(`    ${when(g.turn)} ${e.nat} front ${e.front.enemies.join('+')} ratio ${e.front.ratio.toFixed(2)} asks ${e.marks.attackAt.toFixed(2)} x${O.ask.toFixed(2)} ${O.why} tied ${O.tied.toFixed(2)} with ${O.with} ${O.friend ? `friend ${O.friend} ` : ''}-> ${e.how}`);
};
function peaceRows(): void {
  for (const nat of Object.keys(g.nations)) for (const x of Object.keys(g.nations)) {
    if (!couldPounce(g, nat, x)) continue;
    const op = opsOf(g, nat).find((o) => o.id === `opening:${x}`);
    const p = op ? prospect(g, nat, op, undefined) : null;
    const r = pounceRead(g, nat, x);
    console.log(`    ${when(g.turn)} ${nat} could go for ${x}: tied ${tiedRead(g, nat, x).tied.toFixed(2)} eye ${tasteOf(g, nat).eye.toFixed(2)} keen ${tasteOf(g, nat).keen.toFixed(2)} prospect ${p ? p.ratio.toFixed(2) : 'none'} ${r ? `REASON ${r.why}` : ''}`);
  }
}

const t0 = Date.now();
const wars: string[] = [];
const news: string[] = [];
const TOLD = /takes its chance|take the weight off|draw his army off|bringing its army up|stood its army down|comes in to take|has watched|means to take back|made war on/;
if (human && !saved) { for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g); beginHuman(g); }
for (let m = 0; m < months && (!human || g.nations[human]?.alive); m++) {
  const from = g.headlines.length;
  if (verbose && m % 3 === 0) peaceRows();
  if (human) {
    endHuman(g);
    for (let k = 0; !humanUp(g) && k < 600 && g.nations[human]?.alive; k++) stepAI(g);
    if (g.nations[human]?.alive) beginHuman(g);
  } else runTurnAI(g);
  for (const h of g.headlines.slice(from)) {
    if (h.kind === 'war' && /declares war on/.test(h.text)) wars.push(`  ${when(h.turn)}  ${h.text}`);
    if (TOLD.test(h.text)) news.push(`  ${when(h.turn)}  ${h.warn ? `[${h.warn}] ` : ''}${h.text}`);
  }
}
const md5 = createHash('md5').update(saveGame(g)).digest('hex').slice(0, 10);
console.log(`${saved ? `${saved} carried on,` : `seed ${seed}`}${human ? ` human ${human}` : ''} months ${months} stop ${g.flags.hist ?? 3} chances ${g.flags.openings === 1 ? 'ON' : 'off'} fog ${g.flags.staffFog === 1 ? 'ON' : 'off'} ${((Date.now() - t0) / 1000).toFixed(1)}s save ${md5} | ${Object.keys(count).sort().map((k) => `${k} ${count[k]}`).join(', ') || 'no chance taken'}`);
for (const l of log) console.log(l);
if (human) { console.log(` what ${human} was told${g.nations[human]?.alive ? '' : ' (it fell)'}:`); for (const l of news) console.log(l); }
console.log(' wars declared:');
for (const l of wars) console.log(l);
const row = (nat: string): string => {
  const n = g.nations[nat];
  if (!n) return '';
  const corps = g.corps.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort');
  return `${nat}${n.alive ? '' : '(fallen)'} ${g.regions.filter((r) => r.ctrl === nat).length}/${corps.reduce((s, c) => s + c.divs * c.str, 0).toFixed(0)}`;
};
console.log(` at the end (provinces/divisions): ${['GER', 'ITA', 'SOV', 'UK', 'FRA', 'USA', 'JAP', 'ESP', 'TUR', 'HUN', 'ROM', 'BUL', 'YUG', 'GRE', 'FIN'].map(row).filter(Boolean).join('  ')}`);
