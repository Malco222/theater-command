// No walls between armies (release 2, behind g.flags.seams; its ship row is on for the update after 26 December 2026 by
// the coordinator's choice for Brian, not his own pick, and he can switch it off on the Options screen).
//
// The find (the computer opponent thread, 26 December 2026, reading whole wars between the computers with the
// Mediterranean fleets in place). Italy landed six divisions in an empty Palestine, marched to Sinai and stood there
// for twelve months beside an undefended Suez and Port Said. In another war Britain had lost Egypt: seven divisions
// stood in Kufra beside one Italian division at Jarabub, two more south of Cairo and one in Sinai, and none of them
// ever entered it. Small forces stood so beside empty El Agheila, Jalo and Nalut in five more wars of thirty.
//
// Why. North Africa and Egypt are a theatre across the sea with a staff of its own (theatres.json, 'open'), for every
// country that has a base or a plan there, whether or not it has a single corps on that ground. The theatre's ground
// is that army's business: the main staff skips it wherever it reads the map (ai.ts aside), an army that stands apart
// leaves it out of its own ground (sidewar.ts), and the theatre's staff looks at nothing outside it. So an army of the
// same country that comes to the theatre's edge from outside, by a landing in Palestine or up from the Sudan, meets a
// wall no enemy built. By the same reading a computer Germany that holds Spain never looks at Gibraltar.
//
// With this on the theatre's line holds only where the theatre's army is the bigger force. Friendly ground is read
// piece by piece, each piece what hangs together by land. On a piece where the country's free field corps standing
// next to the theatre's ground are 'least' divisions or more, and more than 'more' times its field corps on the
// theatre's ground of that piece, the line is gone for the month. (Not on the strength of the map alone: the Axis ground that touches Gibraltar through an
// allied Spain, in six wars of eight, opens nothing while no corps of the country's own stands there.)
// Where it is gone, the theatre's ground on that piece and the enemy's ground of the theatre that touches the piece
// are ground like any other: the main staff weighs and attacks it, an army apart takes it into its own ground, and
// the corps on it are theirs and not the theatre's. Once most of the force has crossed, the theatre's army is the
// bigger again, its staff takes the whole of it over, and what stayed outside stays outside.
//
// What it leaves alone: the theatre's own army wherever it is the bigger force (every ordinary desert war), the
// player's own country, History's dated plans (the rule reads only in free play), who sails where, and what a staff
// knows of the enemy. Nothing follows the calendar or the record.
//
// What it did (26 December 2026, wars between the computers on the rows of the update after that day's, the
// Mediterranean fleets in place). The Suez war replayed from the month Italy reached Sinai: with it the Italian corps
// takes the empty Suez that month, Britain ships a corps and three brigades to the Canal, has Suez back two months
// later and keeps it garrisoned; without it both sides stand still for a year. A war where Britain had corps in the
// Fezzan, Kufra and Upper Egypt: with it they take Hon, El Agheila, Jalo and Sirte in the first month. Four whole wars
// from September 1939 to August 1945, each played with it and without: in one it never acts and all 72 months are the
// same to the province; in one Italy stands in Sinai beside a Canal Britain has already garrisoned, the line is gone
// for eight months and the Italians, at six tenths of their strength, rightly do not attack; in one a single British
// division stands beside an Axis-held Canal for thirteen months and the war is the same for the first seven of them;
// in one two British corps up from the Sudan take the empty Jalo and Jarabub. Months Italy, Germany and Japan fall,
// with it and without: 49/49, 54/54, 63/63; 47/48, 48/47, 59/56; 54/54, 61/60, 62/67; 60/58, 59/62, 62/69 (the dice
// differ from the first month it acts, so these are no measure, only no harm seen). No fault thrown in any.
//
// Nothing here is read with the switch off, and nothing is written.

import data from '../../data/campaign/seams.json';
import { allied, atWar } from './game';
import { fieldCtrl } from './siege';
import type { Corps, Game, Region } from './types';

export const SEAMS = data as unknown as { more: number; least: number };

/** The rule is in play in this campaign. */
export const seamsOn = (g: Game): boolean => g.flags.open === 1 && g.flags.seams === 1;

const NONE: ReadonlySet<number> = new Set();
const field = (c: Corps): boolean => !c.dead && c.kind !== 'fort' && c.kind !== 'eng';

/** One piece of friendly ground where a theatre's line is gone this month: for whoever measures. */
export interface SeamPiece {
  theatre: number;
  /** The country's field divisions on the theatre's ground of the piece, at their present strength. */
  army: number;
  /** Its free field divisions on the piece's other ground that touches the theatre's. */
  edge: number;
  /** The theatre's ground on the piece. */
  ground: number[];
  /** The enemy's ground of the theatre that touches the piece. */
  foe: number[];
}

/** For measuring (the tests, whole-war tools): told of the pieces found as a country's month opens. Nothing in the game listens. */
export const seamsWatch: { tell: ((e: { turn: number; nat: string; pieces: SeamPiece[] }) => void) | null } = { tell: null };

/** The pieces of friendly ground where a theatre's line is gone for this country this month. `theatreOf`: the theatre whose army apart a province is the business of, or -1. */
export function seamPieces(g: Game, nat: string, theatreOf: (r: Region) => number): SeamPiece[] {
  if (!seamsOn(g) || nat === g.human) return [];
  const n = g.nations[nat];
  if (!n?.alive || n.dormant || !n.atWar.length) return [];
  const N = g.regions.length;
  const th = new Int8Array(N).fill(-1);
  let any = false;
  for (const r of g.regions) { const k = theatreOf(r); if (k >= 0) { th[r.id] = k; any = true; } }
  if (!any) return [];
  const lord = g.regions.map((r) => fieldCtrl(g, r));
  const ours = (id: number): boolean => allied(g, nat, lord[id]);
  const seen = new Uint8Array(N);
  const out: SeamPiece[] = [];
  for (let s = 0; s < N; s++) {
    if (seen[s] || !ours(s)) continue;
    const ids = [s];
    seen[s] = 1;
    const ks = new Set<number>();
    for (let i = 0; i < ids.length; i++) {
      const r = g.regions[ids[i]];
      if (th[r.id] >= 0) ks.add(th[r.id]);
      for (const j of r.nb) {
        if (th[j] >= 0) ks.add(th[j]);
        if (!seen[j] && ours(j)) { seen[j] = 1; ids.push(j); }
      }
    }
    for (const k of [...ks].sort((a, b) => a - b)) {
      let army = 0, edge = 0;
      for (const id of ids) {
        const r = g.regions[id];
        if (th[id] === k) { for (const c of r.units) if (c.nat === nat && field(c)) army += c.divs * c.str; }
        else if (r.nb.some((j) => th[j] === k)) { for (const c of r.units) if (c.nat === nat && field(c) && !c.hold) edge += c.divs * c.str; }
      }
      if (edge < SEAMS.least || !(edge > SEAMS.more * army)) continue;
      const ground = ids.filter((id) => th[id] === k).sort((a, b) => a - b);
      const foe = new Set<number>();
      for (const id of ids) for (const j of g.regions[id].nb) if (th[j] === k && atWar(g, nat, lord[j])) foe.add(j);
      if (!ground.length && !foe.size) continue;
      out.push({ theatre: k, army, edge, ground, foe: [...foe].sort((a, b) => a - b) });
    }
  }
  return out;
}

/** The ground of the side theatres that is no army apart's this month, as this country's month opens: its own and the enemy's. Empty with the rule off. */
export function seamsOpen(g: Game, nat: string, theatreOf: (r: Region) => number): ReadonlySet<number> {
  const pieces = seamPieces(g, nat, theatreOf);
  if (!pieces.length) return NONE;
  seamsWatch.tell?.({ turn: g.turn, nat, pieces });
  const open = new Set<number>();
  for (const p of pieces) { for (const id of p.ground) open.add(id); for (const id of p.foe) open.add(id); }
  return open;
}

/** The Options switch. */
export function setSeams(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.seams = 1;
  else delete g.flags.seams;
  return seamsOn(g) === on;
}

/** The line the Options screen shows when the switch is thrown. */
export function seamsHelp(g: Game): string {
  return seamsOn(g)
    ? 'No walls between armies: a computer country\'s army that reaches North Africa or Egypt from outside fights there too, where it is stronger than that country\'s desert army on the spot. An army landed in Palestine takes an undefended Suez.'
    : 'Only a computer country\'s desert army fights for North Africa and Egypt. Its other armies stop at the edge of that ground, even beside an empty town.';
}
