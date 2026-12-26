// The player's words in American spelling, over the C++ and the game's own data files, and the check of it all.
//   node Tools/american/american.mjs apply [--dry]   respells the C++ literals, the data files and the picture steps (run it after any merge)
//   node Tools/american/american.mjs check [--keys]  changes nothing; says what British a player would still read, and
//                                                    whether the bundles are the rules' own; ends with 1 if anything is left
// The rules need no apply: the bundles' build does them (plugin.mjs). README.md tells the rest.

import { readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { ALIKE, DATA, FINE, LOOKS_BRITISH, SHOWN } from './words.mjs';
import { change, editsCpp, editsJson, editsSteps, editsTs, met } from './sources.mjs';
import { american, named, REPO } from './plugin.mjs';
import { americanWord } from './speller.mjs';

const PROJECT = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const args = process.argv.slice(2), dry = args.includes('--dry');
const read = (f) => readFileSync(f, 'utf8');
const clip = (s, at = 0) => { const t = s.replace(/\s+/g, ' '); return t.length > 150 ? `${at > 60 ? '...' : ''}${t.slice(Math.max(0, at - 60), at + 90)}...` : t; };

function* under(dir, ok) {
  for (const e of readdirSync(dir, { withFileTypes: true })) {
    const p = join(dir, e.name);
    if (e.isDirectory()) { if (e.name !== 'ThirdParty' && e.name !== 'node_modules') yield* under(p, ok); } else if (ok.test(e.name)) yield p;
  }
}

/** The files `apply` writes, each with its places: the C++, the data files, and the picture steps that press a button by its words. */
function* written() {
  for (const p of under(join(PROJECT, 'Source'), /\.(?:cpp|h|inl)$/)) { const src = read(p); yield [p, src, editsCpp(src, named(p))]; }
  for (const [f, only] of DATA) { const p = join(PROJECT, 'Content', 'Data', f), src = read(p); yield [p, src, editsJson(src, named(p), only)]; }
  for (const p of under(join(PROJECT, 'Tools'), /\.steps\.txt$/)) { const src = read(p); yield [p, src, editsSteps(src)]; }
}

function apply() {
  let files = 0, places = 0;
  for (const [p, src, { edits, line }] of written()) {
    if (!edits.length) continue;
    files++; places += edits.length;
    if (dry) for (const [a, b, now, text] of edits) console.log(`${named(p)}:${line(a)} ${src.slice(a, b)} -> ${now} | ${clip(text)}`);
    else writeFileSync(p, change(src, edits));
  }
  console.log(places ? `${dry ? 'would change' : 'changed'} ${places} words in ${files} files` : 'nothing to change');
}

const DOORS = [['Rules/campaign-bridge.ts', 'Content/Rules/campaign-rules.js', 'Tools/build_rules.sh'], ['Rules/land-bridge.ts', 'Content/Rules/land-rules.js', 'Tools/build_land_rules.sh']];

async function check() {
  let wrong = 0;
  const say = (s) => { wrong++; console.log(s); };
  const alike = new Set([...ALIKE.split(/\s+/), ...FINE]), odd = new Map(), said = new Map();
  const look = (text, where) => {
    for (const w of text.match(/(?<![\w:{}\/.\\-])[a-z]{4,}(?![\w:{}\/-])/g) ?? []) if (LOOKS_BRITISH.test(w) && !alike.has(w) && americanWord(w) === undefined && !odd.has(w)) odd.set(w, `${where}: "${clip(text, text.indexOf(w))}"`);
  };
  const keyed = (f, { keys, line }) => { if (args.includes('--keys')) for (const [a, word, where] of keys) console.log(`key  ${f}:${line(a)} ${word}: ${clip(where)}`); };
  // 1. The C++ and the data files: nothing left for `apply`.
  for (const [p, src, r] of written()) {
    for (const [a, b, , text] of r.edits) say(`${named(p)}:${r.line(a)}: "${src.slice(a, b)}" in "${clip(text)}" (run apply)`);
    for (const [a, , text] of r.shown) look(text, `${named(p)}:${r.line(a)}`);
    keyed(named(p), r);
  }
  // 2. The bundles: what a build gives now is what lies in Content/Rules. (Only the first line, the date, may differ.)
  const { build } = createRequire(join(REPO, 'package.json'))('esbuild');
  const files = new Set();
  for (const [door, out, script] of DOORS) {
    const r = await build({ entryPoints: [join(PROJECT, door)], bundle: true, write: false, metafile: true, format: 'iife', platform: 'neutral', target: 'es2020', charset: 'utf8', logLevel: 'silent', absWorkingDir: PROJECT, plugins: [american] });
    for (const f of Object.keys(r.metafile.inputs)) files.add(named(join(PROJECT, f)));
    const lies = read(join(PROJECT, out)), at = lies.indexOf('\n') + 1;
    if (lies.slice(at) !== r.outputFiles[0].text) say(`${out} is not what the rules say now (run ${script})`);
    for (const w of r.warnings) if (/^Tools\/american/.test(w.text)) wrong++;
  }
  // 3. The rules' texts: single words left as keys, names said two ways, and words that look British and are not in the table.
  for (const f of files) {
    if (!/^(?:src|data|unreal\/TheaterCommand\/Rules)\//.test(f)) continue;
    const src = read(join(REPO, f)), r = f.endsWith('.json') ? editsJson(src, f) : editsTs(src, f);
    keyed(f, r);
    const now = r.edits.sort((p, q) => p[0] - q[0]);
    let k = 0;
    for (const [a, b, text, path] of r.shown) {
      look(text, `${f}:${path || r.line(a)}`);
      if (!f.endsWith('.json') || !/\d|\(/.test(text)) continue;
      // (a unit's name is looked up from one table in another: it must come out the same everywhere)
      while (k < now.length && now[k][0] < a) k++;
      const mine = []; for (let j = k; j < now.length && now[j][0] < b; j++) mine.push([now[j][0] - a, now[j][1] - a, now[j][2]]);
      const all = said.get(text) ?? new Map();
      all.set(change(src.slice(a, b), mine), `${f} ${path}`);
      said.set(text, all);
    }
  }
  for (const [name, ways] of said) if (ways.size > 1) say(`one name, two spellings: ${[...ways].map(([w, at]) => `"${clip(w)}" (${at})`).join(', ')}`);
  for (const [w, where] of odd) say(`"${w}" looks British: put it in words.mjs, in SPELL_STEMS or in ALIKE (${where})`);
  // 4. Rows of the table whose place is gone: a word to somebody who keeps the table, not a fault.
  for (const [row, n] of met) if (!n && !row[0].includes('/Source/') && SHOWN.includes(row)) console.log(`(a row of SHOWN has lost its place: ${row[0]}, '${row[1]}' near ${row[2]})`);
  console.log(wrong ? `${wrong} left` : 'all American');
  process.exit(wrong ? 1 : 0);
}

if (args[0] === 'apply') apply();
else if (args[0] === 'check') await check();
else { console.error('usage: node Tools/american/american.mjs apply [--dry] | check [--keys]'); process.exit(2); }
