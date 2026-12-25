// Whether the advice of his chief of staff wins battles (release 2, row `opening`; src/battle/land/counsel.ts): the
// practice grounds, each country and each side, fought twice with the same dice: left to his staff, and with every opening
// followed so many battle seconds after it is told, as a player who reads it would. A line of JSON a battle; the sums at
// the end. About ten seconds a battle. Usage, from the repository's top folder:
//   node_modules/.bin/esbuild unreal/TheaterCommand/Tools/land_live/opening-worth.ts --bundle --platform=node --format=cjs --outfile=/tmp/worth.cjs
//   node /tmp/worth.cjs <first seed> <last seed> [part parts]      (part 0 of 4 and so on, to share it among processors)
// Set THEATER_REPO where it is not run from the repository's top folder.
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { PRACTICE_GROUNDS, practiceTicket, withTeams } from '../../../../src/battle/land';
import { Counsel } from '../../../../src/battle/land/counsel';
import { liveTicket, type LiveOpts } from '../../../../src/battle/land/live';
import type { FieldTicket, Side } from '../../../../src/battle/core/types';
import type { LandPlace } from '../../../../src/battle/land/field';

/** How long he takes to read it, battle seconds; and the steps of a copy his staff gets for each of the battle's (a Mac at x1 has more). */
const READS = 6, SPARE = 200;
const [first, last, part, parts] = [...process.argv.slice(2).map(Number), 0, 0, 0, 0];
const share = parts || 1;

/** The rules as they ship: the rows of Release2Ship.cpp. (The chase after a won battle waits for an answer: left out, the winner is the same.) */
const ship = readFileSync(join(process.env.THEATER_REPO ?? process.cwd(), 'unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp'), 'utf8');
const rows: Record<string, boolean> = {};
for (const m of ship.matchAll(/TEXT\("(\w+)"\), EKind::LandRule, TEXT\("[^"]*"\), TEXT\("[^"]*"\), TEXT\("(\w*)"\), (true|false)/g)) rows[m[2] || m[1]] = m[3] === 'true';
rows.pursue = false;

const NATIONS = [{ att: 'USA', def: 'GER' }, { att: 'GER', def: 'SOV' }, { att: 'SOV', def: 'GER' }];

function fought(ground: number, seed: number, me: Side, follows: boolean) {
  const t = withTeams(practiceTicket(PRACTICE_GROUNDS[ground], { seed: seed * 13 + ground, date: seed % 2 ? 'June 1943' : 'July 1944', nat: NATIONS[(seed + ground) % 3] })) as FieldTicket<LandPlace>;
  t.att.human = me === 'att'; t.def.human = me === 'def';
  const L = liveTicket(t, { ...rows, me, setup: false } as LiveOpts), b = L.sim, staff = new Counsel(me), he: Side = me === 'att' ? 'def' : 'att';
  L.header();
  b.drill = null;
  let sent = 0, answered = 0;
  while (!b.over && b.t < 900) {
    b.step();
    if (!follows) continue;
    staff.work(b, SPARE);
    const o = staff.opening;
    if (!o || b.t < o.t + READS || o.n === answered) continue;
    answered = o.n;
    if (b.command({ do: 'attack', units: [o.unit], target: o.target }, me)) sent++;
  }
  return { won: b.over?.winner === me ? 1 : 0, lost: b.over?.lost[me] ?? 0, his: b.over?.lost[he] ?? 0, sent };
}

const sums = { att: { n: 0, alone: 0, followed: 0, lead: [] as number[], sent: 0 }, def: { n: 0, alone: 0, followed: 0, lead: [] as number[], sent: 0 } };
let k = 0;
for (let ground = 0; ground < PRACTICE_GROUNDS.length; ground++) for (let seed = first; seed <= last; seed++) for (const me of ['att', 'def'] as const) {
  if (k++ % share !== part) continue;
  const alone = fought(ground, seed, me, false), followed = fought(ground, seed, me, true), S = sums[me];
  S.n++; S.alone += alone.won; S.followed += followed.won; S.sent += followed.sent;
  S.lead.push(followed.his - followed.lost - (alone.his - alone.lost));
  console.log(JSON.stringify({ ground: PRACTICE_GROUNDS[ground], seed, me, alone, followed }));
}
for (const me of ['att', 'def'] as const) {
  const S = sums[me];
  if (!S.n) continue;
  const mean = S.lead.reduce((a, x) => a + x, 0) / S.n, spread = Math.sqrt(S.lead.reduce((a, x) => a + (x - mean) ** 2, 0) / S.n / S.n);
  console.log(`${me === 'att' ? 'attacking' : 'defending'}: won ${S.followed} of ${S.n} with his advice, ${S.alone} without; ${(100 * mean).toFixed(1)} (give or take ${(100 * spread).toFixed(1)}) of each hundred men better in what the two armies lost; ${(S.sent / S.n).toFixed(1)} orders a battle`);
}
