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
//   act at a province before the months end.

import { readFileSync, writeFileSync } from 'node:fs';
import '../../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const arg = (k: string, d: string): string => { const a = process.argv.find((x) => x.startsWith(`--${k}=`)); return a ? a.slice(k.length + 3) : d; };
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
const begin = (human: string, seed: number): void => {
  TC.start({ human, view: 'grand', seed, level: 'colonel', world: true });
  TC.r2Ship(acts);
};
const seeds = (s: string): number[] => {
  const out: number[] = [];
  for (const part of list(s)) { const [a, b] = part.split('-').map(Number); for (let n = a; n <= (b ?? a); n++) out.push(n); }
  return out;
};
const months = Number(arg('months', '14'));
const find = arg('find', ''), make = arg('make', ''), check = arg('check', '');

if (find) {
  const re = new RegExp(find, 'i');
  for (const human of list(arg('human', 'UK'))) for (const seed of seeds(arg('seeds', '1-4'))) {
    begin(human, seed);
    let hits = 0;
    for (let k = 0; k < months; k++) {
      const ending = String(TC.view().date);
      const said = texts(TC.endMonth()).filter((t) => re.test(t));
      if (said.length) { hits++; console.log(`${human} seed ${seed}: ending ${ending} (into ${TC.view().date})`); for (const t of said) console.log(`    ${t.slice(0, 520)}`); }
    }
    if (!hits) console.log(`${human} seed ${seed}: nothing in ${months} months`);
  }
} else if (make) {
  const human = arg('human', 'UK'), seed = Number(arg('seed', '1')), until = arg('until', '');
  begin(human, seed);
  for (let k = 0; k < 80 && TC.view().date !== until; k++) TC.endMonth();
  if (TC.view().date !== until) throw new Error(`${human} seed ${seed}: never reached '${until}' (the game writes a month as 'February 1940')`);
  const text = String(TC.save().text);
  writeFileSync(make, text);
  console.log(`${make}: ${human} seed ${seed} as ${until} opens, ${text.length} bytes`);
} else if (check) {
  const re = new RegExp(arg('say', '.'), 'i');
  const r = TC.load(readFileSync(check, 'utf8'));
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
    const said = texts(TC.endMonth()).filter((t) => re.test(t));
    hits += said.length;
    console.log(`  ${ending} ended${said.length ? ':' : ': nothing matching'}`);
    for (const t of said) console.log(`    ${t.slice(0, 520)}`);
  }
  if (!hits) process.exitCode = 1;
} else {
  console.log('One of --find=, --make= or --check= (see the head of tools/general/scenes.ts).');
}
