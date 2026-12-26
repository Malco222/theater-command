// Battles for the test of how each fight is going (release 2, row `fares`; Battle/LandFares, fares.sh): the practice
// grounds, his side run by his staff, written as the 3D game's screen hears of the units, one view a battle second, without
// the drawn men (nothing here reads them). About a second a battle. Usage, built by fares.sh:
//   node fares-battles.mjs <out file> <first seed> <last seed> [part parts]
// A battle is "battle <name> <0 attack, 1 defence>", its units "unit <id> <side> <kind> <team, - none>", then each view
// "view <t>" and its units "at <id> <side> <state> <heart> <the enemy it fights, -1 none> <met 1 0> <found by its fire 1 0>";
// "cracks <t>" after the view in which an army comes apart (the rule `cracks`: from then units run for the army's sake).
import { appendFileSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { PRACTICE_GROUNDS, practiceTicket, withTeams } from '../../../../src/battle/land';
import { landUnitOut, liveTicket, type LiveOpts } from '../../../../src/battle/land/live';
import type { FieldTicket } from '../../../../src/battle/core/types';
import type { LandPlace } from '../../../../src/battle/land/field';

const out = process.argv[2], [first, last, part, parts] = [...process.argv.slice(3).map(Number), 0, 0, 0, 0], share = parts || 1;

/** The rules as they ship: the rows of Release2Ship.cpp (the chase after a won battle waits for an answer: left out). */
const ship = readFileSync(join(process.env.THEATER_REPO ?? process.cwd(), 'unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp'), 'utf8');
const rows: Record<string, boolean> = {};
for (const m of ship.matchAll(/TEXT\("(\w+)"\), EKind::LandRule, TEXT\("[^"]*"\), TEXT\("[^"]*"\), TEXT\("(\w*)"\), (true|false)/g)) rows[m[2] || m[1]] = m[3] === 'true';
rows.pursue = false;

const NATIONS = [{ att: 'USA', def: 'GER' }, { att: 'GER', def: 'SOV' }, { att: 'SOV', def: 'GER' }];
writeFileSync(out, '');
let k = 0;
for (let seed = first; seed <= last; seed++) for (let ground = 0; ground < PRACTICE_GROUNDS.length; ground++) {
  if (k++ % share !== part) continue;
  const me = (seed + ground) % 2 ? 'att' : 'def';
  const t = withTeams(practiceTicket(PRACTICE_GROUNDS[ground], { seed: seed * 13 + ground, date: seed % 2 ? 'June 1943' : 'July 1944', nat: NATIONS[(seed + ground) % 3] })) as FieldTicket<LandPlace>;
  t.att.human = me === 'att'; t.def.human = me === 'def';
  const L = liveTicket(t, { ...rows, me, setup: false } as LiveOpts), b = L.sim;
  L.header();
  b.drill = null;
  const lines = [`battle ${PRACTICE_GROUNDS[ground]}-${seed}-${me} ${me === 'att' ? 0 : 1}`, ...b.units.map((u) => `unit ${u.id} ${u.side === 'att' ? 0 : 1} ${u.kind} ${u.team ?? '-'}`)];
  let apart = false;
  for (let next = 0; !b.over && b.t < 900;) {
    b.step();
    if (!apart && (b as unknown as { events: { what: string }[] }).events.some((e) => e.what === 'land:cracks')) {
      apart = true;
      lines.push(`cracks ${b.t.toFixed(2)}`);
    }
    if (b.t < next) continue;
    next += 1;
    lines.push(`view ${b.t.toFixed(2)}`);
    for (const u of b.units) {
      const v = landUnitOut(u, b.t, b.known(u), u.side === me, b);
      lines.push(`at ${u.id} ${u.side === 'att' ? 0 : 1} ${String(v.state)} ${String(v.mor ?? 1)} ${String(v.engaged ?? -1)} ${v.known === false ? 0 : 1} ${v.vague ? 1 : 0}`);
    }
  }
  appendFileSync(out, lines.join('\n') + '\n');
}
