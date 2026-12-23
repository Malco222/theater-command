// The saved games of the computer opponent's picture steps (unreal/TheaterCommand/Tools/general/*.steps.txt): finds a
// war in which a thing is said to the player, saves it the month before, and plays a save as the step file will, to
// read what the Mac's pictures should show. The bridge's own calls only (start, the ship list, end the month, save,
// load), so a save made here is a save the 3D game made.
//
// A scene holds only on the rules it was made with: whole wars part from small differences. After any change of the
// rules under these saves, check each one, and where its words no longer come, find the scene again and make the save.
//
// Usage, from the repository's root:
//   npx esbuild tools/general/scenes.ts --bundle --platform=node --format=esm --outfile=dist/general-scenes.mjs --log-level=warning
//   node dist/general-scenes.mjs --find='An army on your frontier' --human=UK,FRA --seeds=1-6 --months=14
//       (every month in which words matching are said to that seat, a seat that only ends its months)
//   node dist/general-scenes.mjs --make=unreal/TheaterCommand/Tools/general/x.save.json --human=UK --seed=1 --until='February 1940'
//       (the save as that month opens)
//   node dist/general-scenes.mjs --check=unreal/TheaterCommand/Tools/general/x.save.json --months=2 --say='frontier|declares war'
//       (loads it with the ship list on, ends the months, prints what matched; exit code 1 if nothing did)
//   --acts=a:on,b:on adds acts after the ship list; --drop=a,b leaves ship acts out; --press='spy:dummy@Alsace' gives an
//   act at a province before the months end. Each month's line says whether the step file needs `end-month` once or
//   twice there (the 3D game asks once while armies at the front wait without orders).
//   --from=<save> (with --find or --make) carries a saved war on instead of beginning one, its seat only ending its
//   months: for a scene that needs a war somebody played (a .gz of the save's text is read too).
//   --orders='September 1939=3rd Army>Saar;October 1939=3rd Army>Saar' (with --check or --make) gives the player's own attacks,
//   each in its month before the month ends, as the steps `select-unit`, `order-province <place> card` and
//   `press SEND THEM IN` give them: the army is every corps of his that takes orders in the named corps's province,
//   the card is the bridge's own (its verdict, how many go in, and the ticket lines matching --card, 'Your habit|Expected'
//   unless given), then the attack and what it said, and any orders of an enemy general he now holds with the arrows
//   his map draws for them. --page=spyreport prints that page's sentences matching --say after a month's attacks.
//   --as3d sets the three globals the 3D game sets before the rules load (the home front, the one build door, hold
//   this line), to play a save exactly as the Mac will.

import { readFileSync, writeFileSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
const arg = (k: string, d: string): string => { const a = process.argv.find((x) => x.startsWith(`--${k}=`)); return a ? a.slice(k.length + 3) : d; };
// (As CampaignSession.cpp sets them with the release 2 ship list, before the rules are read.)
if (process.argv.includes('--as3d')) Object.assign(globalThis, { TC_HOME_FRONT: 1, TC_BUILD_DOOR: 1, TC_HOLD_ORDER: 1 });
await import('../../unreal/TheaterCommand/Rules/campaign-bridge');

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const list = (s: string): string[] => s.split(',').map((x) => x.trim()).filter(Boolean);

const cpp = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8');
const drop = new Set(list(arg('drop', '')));
const acts: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) {
  if (m[3] === 'true' && !drop.has(m[2].split(':')[0])) acts.push(m[2]);
}
acts.push(...list(arg('acts', '')));

/** Every sentence in what the bridge handed back (the map's own view left out). */
const texts = (o: unknown): string[] => {
  const out: string[] = [];
  const walk = (x: any): void => {
    if (typeof x === 'string') { if (x.length > 12) out.push(x); }
    else if (Array.isArray(x)) x.forEach(walk);
    else if (x && typeof x === 'object') for (const k in x) if (k !== 'view') walk(x[k]);
  };
  walk(o);
  return [...new Set(out)];
};
const read = (p: string): string => (p.endsWith('.gz') ? gunzipSync(readFileSync(p)).toString('utf8') : readFileSync(p, 'utf8'));
const from = arg('from', '');
const begin = (human: string, seed: number): void => {
  if (from) {
    const r = TC.load(read(from));
    if (r && r.ok === false) throw new Error(`${from}: the game refused the save`);
  } else TC.start({ human, view: 'grand', seed, level: 'colonel', world: true });
  TC.r2Ship(acts);
};
const seeds = (s: string): number[] => {
  const out: number[] = [];
  for (const part of list(s)) { const [a, b] = part.split('-').map(Number); for (let n = a; n <= (b ?? a); n++) out.push(n); }
  return out;
};
const months = Number(arg('months', '14'));
const find = arg('find', ''), make = arg('make', ''), check = arg('check', '');

// The player's own attacks, month by month (--orders), given as the 3D game's steps give them.
const orders = arg('orders', '').split(';').map((x) => x.trim()).filter(Boolean).map((x) => { const [when, what] = x.split('='); const [army, place] = what.split('>'); return { when: when.trim(), army: army.trim(), place: place.trim() }; });
const card = new RegExp(arg('card', 'Your habit|Expected'), 'i');
const pageId = arg('page', '');
const nameOf = (id: number): string => String(TC.province(id)?.name ?? id);
const held = new Set<string>();
const give = (o: { army: string; place: string }): number => {
  const v = TC.view(), found = TC.find(o.army), to = Number(TC.find(o.place).region);
  // (`select-unit` takes in hand every corps of the player's that takes orders in that corps's province: the army in
  // the field, and the town's garrison only where nobody stands in the field. CampaignPlayerController PickUpArmyIn.)
  const there = (v.corps as { id: number; nat: string; reg: number; canOrder: boolean; town: boolean }[]).filter((c) => c.nat === v.human && c.reg === found.corpsRegion && c.canOrder);
  const ids = (there.some((c) => !c.town) ? there.filter((c) => !c.town) : there).map((c) => c.id);
  const named = (v.corps as { id: number; nat: string }[]).find((c) => c.id === found.corps);
  if (named && named.nat !== v.human) console.log(`    ${o.army}: the name answers to a corps of ${named.nat}, not the player's: the step would not pick it up`);
  if (found.corps < 0 || to < 0 || !ids.length) { console.log(`    ${o.army} > ${o.place}: NOT FOUND (corps ${found.corps}, province ${to}, ${ids.length} in hand)`); return 0; }
  const p = TC.previewAttack(ids, to, true);
  const lines = ((p.lines ?? []) as { label: string; value: string; effect?: string }[]);
  console.log(`    ${o.army} (${ids.length} corps in hand, in ${nameOf(found.corpsRegion)}) > ${o.place}: the card says '${p.verdict ?? ''}', ${p.chanceWords ?? ''}; ${(p.ids ?? []).length} corps go in at ${p.exact ? Number(p.odds).toFixed(2) : `${Number(p.lo).toFixed(2)} to ${Number(p.hi).toFixed(2)}`} to 1; ${lines.length} ticket lines${p.alone ? `; CANNOT GO: ${p.alone}` : ''}`);
  let n = 0;
  for (const l of lines) if (card.test(l.label)) { n++; console.log(`      ${l.label}:  ${l.value}${l.effect ? `  ·  ${l.effect}` : ''}`); }
  if (p.alone) return n;
  // (The card opens with the staff's wider pick in hand, every corps the roads will carry, and SEND THEM IN sends those:
  // CampaignPlayerController OpenFaceOff.)
  const r = TC.attack((p.pickedIds ?? []).length && (p.ids ?? []).length ? p.ids : ids, to);
  console.log(`      SEND THEM IN: ${String(r?.note ?? 'REFUSED').slice(0, 520)}`);
  // (The 3D result card is built from the report and its price, not from the note; a captured general's orders are the
  // one sentence it is handed beside them.)
  if (r?.orders) { n++; console.log(`      THE RESULT CARD ADDS: ${String(r.orders)}`); }
  for (const x of (TC.view().orders ?? []) as { line: string; arrows: { from: number; to: number; kind: string; corps: number }[]; seen: number[] }[]) {
    if (held.has(x.line)) continue;
    held.add(x.line); n++;
    console.log(`      ORDERS HELD: ${x.line}`);
    console.log(`        the map shows ${x.seen.length} provinces round it (${x.seen.map(nameOf).join(', ')}) and ${x.arrows.length} arrows${x.arrows.length ? `: ${x.arrows.map((a) => `${nameOf(a.from)} > ${nameOf(a.to)} (${a.kind}, ${a.corps} corps)`).join('; ')}` : ''}`);
  }
  return n;
};

if (find) {
  const re = new RegExp(find, 'i');
  for (const asked of from ? [''] : list(arg('human', 'UK'))) for (const seed of from ? [0] : seeds(arg('seeds', '1-4'))) {
    begin(asked, seed);
    const human = from ? `${from}: ${TC.view().human ?? '?'}` : asked;
    let hits = 0;
    for (let k = 0; k < months; k++) {
      const ending = String(TC.view().date);
      const end = TC.endMonth();
      const said = texts(end).filter((t) => re.test(t));
      if (said.length) { hits++; console.log(`${human} seed ${seed}: ending ${ending} (into ${TC.view().date})`); for (const t of said) console.log(`    ${t.slice(0, 520)}`); }
      if (TC.view().over || end?.over) { console.log(`${human} seed ${seed}: the war is over for this seat in ${TC.view().date}`); break; }
    }
    if (!hits) console.log(`${human} seed ${seed}: nothing in ${months} months`);
  }
} else if (make) {
  const human = arg('human', 'UK'), seed = Number(arg('seed', '1')), until = arg('until', '');
  begin(human, seed);
  for (let k = 0; k < 80 && TC.view().date !== until; k++) {
    const now = String(TC.view().date), mine = orders.filter((o) => o.when === now);
    if (mine.length) console.log(`  ${now}, the player's attacks:`);
    for (const o of mine) give(o);
    TC.endMonth();
  }
  if (TC.view().date !== until) throw new Error(`${from || `${human} seed ${seed}`}: never reached '${until}' (the game writes a month as 'February 1940')`);
  const text = String(TC.save().text);
  writeFileSync(make, text);
  console.log(`${make}: ${from ? `${TC.view().human ?? '?'}, carried on from ${from},` : `${human} seed ${seed}`} as ${until} opens, ${text.length} bytes`);
} else if (check) {
  const re = new RegExp(arg('say', '.'), 'i');
  const r = TC.load(read(check));
  if (r && r.ok === false) throw new Error(`${check}: the game refused the save`);
  TC.r2Ship(acts);
  console.log(`${check}: ${TC.view().human ?? '?'} in ${TC.view().date}`);
  for (const p of list(arg('press', ''))) {
    const [act, where] = p.split('@');
    const done = where ? TC.act(act, TC.find(where).region) : TC.act(act);
    console.log(`  ${p}: ${done?.ok === false ? 'REFUSED' : 'ok'} ${String(done?.note ?? '').slice(0, 300)}`);
  }
  let hits = 0;
  for (let k = 0; k < months; k++) {
    const ending = String(TC.view().date);
    const mine = orders.filter((o) => o.when === ending);
    if (mine.length) console.log(`  ${ending}, the player's attacks:`);
    for (const o of mine) hits += give(o);
    if (mine.length && pageId) for (const t of texts(TC.page(pageId)).filter((x) => re.test(x))) console.log(`      PAGE ${pageId}: ${t.slice(0, 700)}`);
    // (The 3D game asks once before a month ends while armies at the front wait without orders: with any waiting, a
    // step file needs `end-month` twice for that month, and with none a second one would end the month after it too.)
    const wait = Number(TC.view().round?.bright ?? 0);
    const said = texts(TC.endMonth()).filter((t) => re.test(t));
    hits += said.length;
    console.log(`  ${ending} ended (${wait ? `${wait} armies wait without orders: end-month TWICE` : 'no army waits: end-month once'})${said.length ? ':' : ': nothing matching'}`);
    for (const t of said) console.log(`    ${t.slice(0, 520)}`);
  }
  if (!hits) process.exitCode = 1;
} else {
  console.log('One of --find=, --make= or --check= (see the head of tools/general/scenes.ts).');
}
