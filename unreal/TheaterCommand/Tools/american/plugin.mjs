// The word table laid over the rules as they are bundled: every TypeScript and JSON file of the rules is read, its texts
// respelt, and handed on. The files themselves stay as they are, so nobody's work on them clashes with the words.

import { readFileSync } from 'node:fs';
import { dirname, join, relative, sep } from 'node:path';
import { fileURLToPath } from 'node:url';
import { RULES_BESIDES } from './words.mjs';
import { change, editsJson, editsTs, readJson } from './sources.mjs';

const HERE = dirname(fileURLToPath(import.meta.url));
export const REPO = join(HERE, '..', '..', '..', '..');
export const named = (path) => relative(REPO, path).split(sep).join('/');

/** One file of the rules as the bundle takes it. `gone` hears of a row of RULES_BESIDES whose place is no longer there. */
export function rulesText(src, file, gone = () => {}) {
  const mine = RULES_BESIDES.filter((r) => r.file === file);
  if (file.endsWith('.json')) {
    const { edits } = editsJson(src, file);
    for (const r of mine) {
      const at = r.at.reduce((x, k) => x?.rows?.find(([f]) => f.s === k)?.[1], readJson(src));
      if (!at?.rows?.length) { gone(r); continue; }
      // (a country the file already names a word for keeps the file's)
      const add = r.each.filter((nat) => !at.rows.some(([f]) => f.s === nat)).map((nat) => `${JSON.stringify(nat)}: ${JSON.stringify(r.give)}, `);
      edits.push([at.open, at.open, add.join('')]);
    }
    return change(src, edits);
  }
  const { edits } = editsTs(src, file);
  const puts = [];
  for (const r of mine) {
    const at = src.indexOf(r.find);
    if (at < 0) { gone(r); continue; }
    puts.push([at, at + r.find.length, r.put]);
  }
  let out = change(src, [...edits.filter(([a, b]) => !puts.some(([x, y]) => a < y && b > x)), ...puts]);
  // (the campaign's doorway: a war saved in the old spelling is read in the new one)
  if (file === 'unreal/TheaterCommand/Rules/campaign-bridge.ts') out += `\nimport { readsOldWars } from ${JSON.stringify(join(HERE, 'old-saves.mjs'))};\nreadsOldWars((globalThis as any).TC);\n`;
  return out;
}

export const american = {
  name: 'american',
  setup(build) {
    const warnings = [];
    build.onLoad({ filter: /\.(?:ts|json)$/ }, ({ path }) => {
      const file = named(path);
      if (!/^(?:src|data|unreal\/TheaterCommand\/Rules)\//.test(file)) return null;
      const contents = rulesText(readFileSync(path, 'utf8'), file, (r) => warnings.push({ text: `Tools/american/words.mjs, RULES_BESIDES: the place is gone in ${r.file} (${r.why}). Look at the file and mend the row.` }));
      return { contents, loader: file.endsWith('.ts') ? 'ts' : 'json' };
    });
    build.onEnd((r) => { r.warnings.push(...warnings); for (const w of warnings) console.warn(`american: ${w.text}`); });
  },
};
