// The wars of wars.ts, side by side: node wars-table.mjs <off.jsonl> <on.jsonl>.
import { readFileSync } from 'node:fs';
const rows = process.argv.slice(2).flatMap((f) => readFileSync(f, 'utf8').split('\n').filter(Boolean).map((l) => JSON.parse(l)));
const BANDS = ['under 0.8', '0.8 to 1.2', '1.2 to 1.7', '1.7 to 2.5', '2.5 to 4', '4 up'];
// (the card's chance beside it is the one for open ground: a dug-in line's is a little lower)
const band = (R, i) => { const n = sum(R.map((r) => r.attacks[i].n)); return n ? `${pc(sum(R.map((r) => r.attacks[i].won)), n)} (card ${((100 * sum(R.map((r) => r.attacks[i].said))) / n).toFixed(0)}%)` : '-'; };
const pc = (w, n) => (n ? `${((100 * w) / n).toFixed(0)}% of ${n}` : '-');
const sum = (a) => a.reduce((x, y) => x + y, 0);
for (const seed of [...new Set(rows.map((r) => r.seed))]) for (const arm of ['off', 'on']) {
  const r = rows.find((x) => x.seed === seed && x.arm === arm);
  if (!r) continue;
  console.log(`war ${seed} ${arm.padEnd(3)} ${r.months} months: ${String(r.hands).padStart(4)} provinces changed hands; ${sum(r.attacks.map((b) => b.n))} attacks, towns ${pc(r.town.won, r.town.n)}; men lost attacking ${(r.attLost / 1e6).toFixed(1)}m, defending ${(r.defLost / 1e6).toFixed(1)}m, prisoners ${(r.prisoners / 1e6).toFixed(1)}m`);
  console.log(`      ${Object.entries(r.holds).filter(([n]) => ['GER', 'SOV', 'UK', 'USA', 'ITA', 'JAP', 'FRA'].includes(n)).map(([n, [a, b]]) => `${n} ${a}>${b}`).join('  ')}   out: ${Object.entries(r.fell).filter(([, t]) => t > 2).map(([n, t]) => `${n} ${t}`).join(', ') || 'none'}`);
}
for (const arm of ['off', 'on']) {
  const R = rows.filter((x) => x.arm === arm);
  if (!R.length) continue;
  console.log(`\nswitch ${arm}, ${R.length} wars: ${(sum(R.map((r) => r.hands)) / R.length).toFixed(0)} provinces a war; attacks won by odds: ${BANDS.map((b, i) => `${b}: ${band(R, i)}`).join(', ')}; towns ${pc(sum(R.map((r) => r.town.won)), sum(R.map((r) => r.town.n)))}`);
}
