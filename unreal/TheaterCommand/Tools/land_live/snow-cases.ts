// Snow lying on a field, reckoned by the rules (src/battle/land/snow.ts) for snow_test.cpp to hold to the 3D game's own code:
// one line a case, a recording's header with nothing in it but what the reckoning reads, the looks on ("trial") and the
// rules' answer ("rules"). Places all over the world, every month, every ground, look, weather word and set of looks. Then
// real battles' headers: `own <folder>` writes a battle of his own on every battlefield of the table, with the row on, off.
import '../../Rules/campaign-bridge';
import '../../Rules/custom-bridge';
import { mkdirSync, writeFileSync } from 'node:fs';
import { latLonOf } from '../../../../src/battle/air/sky';
import { liveTicket, livePiece, ticketSky, type LiveOpts } from '../../../../src/battle/land/live';
import { PIECES } from '../../../../src/battle/land/pieces';
import { snowLying, type SnowField } from '../../../../src/battle/land/snow';
import { createGame } from '../../../../src/campaign/game';
import { LAND_PLACES } from '../../Rules/custom-bridge';

const [out = '.', looksShipped = 'climate,rice,plain,america,city'] = process.argv.slice(2);
mkdirSync(out, { recursive: true });
let s = 20261222;
const roll = (): number => { s = (Math.imul(s ^ (s >>> 15), 0x2c1b3c6d) + 0x9e3779b9) >>> 0; let x = s; x = Math.imul(x ^ (x >>> 12), 0x297a2d39); return ((x ^ (x >>> 15)) >>> 0) / 4294967296; };
const pick = <T>(a: readonly T[]): T => a[Math.floor(roll() * a.length)];
const months = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December'];
const lines: string[] = [];
let snowy = 0;
const add = (lat: number, lon: number, month: string): void => {
  const water = pick([0, 0, 1, 2, 5]), steppe = roll() < 0.04, look = roll() < 0.12 ? pick(['bocage', 'steppe', 'desert', 'med', 'italy', 'jungle', 'island', 'beach', 'farmland', 'drysteppe', 'mongolia', 'rice', 'china', 'america', 'plain', 'india', 'city', 'town', 'nonsense']) : '';
  const h = {
    recording: true, seed: pick([0, 1, 7, 1939, Math.floor(roll() * 4294967296)]), date: `${month} 1943`, ...(roll() < 0.6 ? { weather: pick(['snow', 'rain', 'mud', 'clear', 'cloud']) } : {}),
    sky: roll() < 0.02 ? {} : { latLon: [lat, lon] as [number, number] }, men: [],
    field: {
      w: 100, h: 100, cell: 25, cols: 4, rows: 4, grounds: ['open', 'water', 'woods'], ground: Array.from({ length: 16 }, (_, k) => (k < water ? 1 : k > 12 ? 2 : 0)), height: Array(16).fill(0),
      zones: { att: [0, 0, 1, 1], def: [0, 0, 1, 1] }, place: roll() < 0.05 ? {} : { terrain: pick(['plains', 'plains', 'hills', 'mountain', 'forest', 'marsh', 'desert', 'coast', 'island', 'beach', 'urban']) }, ...(look ? { look } : {}), ...(steppe ? { steppe: roll() < 0.5 ? {} : { fields: { xs: [0, 50, 100], ys: [0, 100] } } } : {}),
      ...(roll() < 0.02 ? { snow: pick([0, 0.4, 1, 1.3]) } : {}),
    },
  };
  const trial = pick(['', '', 'climate', 'all', looksShipped, looksShipped, 'rice', 'plain,america', 'climate,rice', 'city']);
  const rules = snowLying(h as unknown as SnowField, trial);
  if (rules > 0) snowy++;
  lines.push(JSON.stringify({ ...h, trial, rules }));
};
for (let lat = -58; lat <= 74; lat += 2.3) for (let lon = -180; lon <= 180; lon += 4.7) for (let k = 0; k < 2; k++) add(lat + roll(), lon + roll(), pick(months));
// (where the winter is laid: Europe, Russia, the Near East, China, Korea, Japan and North America, November to April)
for (let lat = 29; lat <= 66; lat += 1.1) for (let lon = -10; lon <= 146; lon += 2.3) add(lat + roll(), lon + roll(), pick(['November', 'December', 'January', 'February', 'March', 'April', 'October']));
for (let lat = 28; lat <= 58; lat += 1.1) for (let lon = -126; lon <= -52; lon += 2.3) add(lat + roll(), lon + roll(), pick(['November', 'December', 'January', 'February', 'March']));
writeFileSync(`${out}/cases.jsonl`, `${lines.join('\n')}\n`);
console.log(`${lines.length} cases, snow lying in ${snowy}`);

// Real headers: each battlefield of "a battle of your own", and the two set pieces, with the row off and on.
const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => unknown> }).TC;
const force = { nat: 'GER', kit: 3, train: 1, buys: { arm: 1, inf: 2 } };
const rows: string[] = [];
// (the place on the earth, which the 3D game sends with the ticket: CampaignCustomBattle.cpp)
const earth = new Map(createGame(1, null).regions.map((r) => [r.name, latLonOf(r.x, r.y)]));
const write = (key: string, off: Record<string, unknown>, on: Record<string, unknown>): void => {
  writeFileSync(`${out}/${key}.off.json`, JSON.stringify({ ...off, trial: looksShipped }));
  writeFileSync(`${out}/${key}.on.json`, JSON.stringify({ ...on, trial: looksShipped }));
  const f = on.field as { snow: number; quiet?: number };
  rows.push(`${key.padEnd(18)}${String(on.date).padEnd(16)}snow lying ${f.snow.toFixed(2)}${f.quiet ? `, a tank in cover heard at ${f.quiet} of its distance` : ''}`);
};
for (const p of LAND_PLACES) {
  const look = TC.customLook({ domain: 'land', place: p.id, size: 'battle', role: 'att', seed: 1939, luck: true, me: force, them: { ...force, nat: 'SOV' } }) as { ticket: Parameters<typeof liveTicket>[0] | null };
  const at = earth.get(p.region);
  if (!look.ticket) { rows.push(`${p.id}: no ticket`); continue; }
  const o = (snowquiet: boolean): LiveOpts => ({ me: null, sky: { ...ticketSky(look.ticket!), ...(at ? { latLon: at } : {}) }, snowquiet, looksOn: looksShipped });
  write(p.id, liveTicket(look.ticket, o(false)).header(), liveTicket(look.ticket, o(true)).header());
}
for (const p of PIECES) write(p.key, livePiece(p.key, p.seeds[0], {}).header(), livePiece(p.key, p.seeds[0], { snowquiet: true, looksOn: looksShipped }).header());
writeFileSync(`${out}/fields.txt`, `${rows.join('\n')}\n`);
console.log(rows.join('\n'));
