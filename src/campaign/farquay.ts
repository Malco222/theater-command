// Taken harbours (release 2, behind g.flags.farquay; on in the ship list since 26 December 2026 by the coordinator's choice on Brian's word that night, his to drop).
//
// The find (the computer opponent thread, 26 December 2026, from late wars played to 1947 and beyond): a computer
// staff's home army gathers its landing force only at a home port of its own country (staff.ts seaFoe, quayPick),
// and its army abroad only on ground that is NOT in one piece with its capital (staff.ts abroad). So the harbours a
// country has conquered on its own landmass serve neither. In a World Domination war a Soviet Union that held every
// harbour from Brest to Shanghai and Douala stood at 60 in a hundred of the world for years, with 494 divisions and
// one troopship: its landing force was named month after month for a quay in Kamchatka that no corps could reach,
// while Brazil lay a crossing from West Africa and Japan a crossing from China. A player sails from any harbour he
// holds and buys troopships; no computer staff ordered one.
//
// With this on, for a computer country (never the player's, never one named in FARQUAY.leave):
//   - once its war by land is done (no field corps of an enemy, and none of a great power that is not its ally,
//     stands on or beside the ground in one piece with its capital), its army abroad's staff may name one of the harbours it has conquered there for its quay, beside
//     those of the quiet shores across the sea: for corps that stand free within three marches (a garrison on hold
//     is no part of a force), and only where a crossing from it could reach a beach of the enemy today at the
//     staff's own risk, under a sky his fighters do not hold. Where none could, nothing is named and nobody
//     gathers. (Computer Germany of 1940, France beaten and the Red Army at peace beyond the Bug, is not served: in
//     test wars it named Brittany for Britain and sent 16 divisions to a crossing every month's risk refused, then
//     Zealand for Norway, six divisions for eight months the dice refused, and met Russia in another order.)
//   - the month an enemy army stands on that ground again, the quay is given up and its force is the army's;
//   - a quay so named where the force stands ready is kept for FARQUAY.keep months, while its ships are built or
//     the dice say no;
//   - and while such a quay is named its programme orders a troopship when its ships cannot lift the landing force,
//     then one more whenever every ship it has was used in each of the last FARQUAY.busy months: at the arsenal's
//     price, in its yards, under its limit, as for a player.
// Every test of a landing stands as it was: the crossing's risk, the odds on the beach, the test of strength, the
// forecast of the sea behind the beach. Nothing in it follows the calendar.
//
// With the switch off nothing here is read or written; its one mark a country ('st:quayTaken:') goes with the switch.
//
// Conquerors keep sailing (the second switch, g.flags.farsail; the same thread, the same night; on in the ship list
// since then by this thread's choice for Brian on his word that night, his to drop). The find: with the
// rule above a giant sails, and then stands again. In a second late war a Soviet Union with 508 divisions and 59 in
// a hundred of the world had 106 enemy harbours a crossing away at the staff's own risk, nearly all of them empty
// (Japan's home islands, Java, western Australia, Brazil), and landed on none for two and a half years: two British
// garrisons beside its landmass (Hong Kong, room for one division, and Gibraltar) kept the rule asleep for fifteen
// months; its whole free army had closed up to the last front in Siam, so no force stood within three marches of
// any harbour facing Japan or Australia; the programme ordered one troopship at a time, six months each, up to
// three; after a landing the staff rested three months and then threw the monthly dice; it looked at one enemy's
// shores only; a quay with nothing left in reach was named again and again; and a landing that met an army was fed
// from wherever the quay happened to be named next.
// With both switches on, for a country the rule above serves:
//   - its war by land is done too while the enemy's corps on or beside its landmass are few (FARQUAY.sail.few of
//     its own corps in the field), not counting those beside it on a province its stores would not reach (game.ts
//     pastStores): a garrison does not keep an army at home. A rival great power's army at peace still does, and
//     so does a war by land across the sea (`foesAbroad`: more than as few enemy corps on or beside ground it
//     holds there). The first form read the home landmass only, and in two ordinary wars of eleven computer
//     Italy, whose army fights in Libya, played its desert war differently: that is not this rule's business.
//   - while it is so done everywhere (`landWarDone`, staff.ts sailsNow), and only then: its army abroad's staff
//     lands on any enemy's harbour, not only its chosen enemy's, the month a force stands ready (no rest of
//     three months, no monthly dice);
//   - a harbour taken on its landmass is named for corps within FARQUAY.sail.marches and they are called from as
//     far (ai.ts callToQuay), and held FARQUAY.keep months while they march;
//   - the quay that has just sent its force is passed over for FARQUAY.sail.rest months, so the next harbour where
//     a force stands sends the next; unless its men ashore face an army and are short, for then it feeds them; and
//     where a force stood ready and nobody more could be fed in, the staff turns to other beaches;
//   - a quay with no beach in reach, or one that built up FARQUAY.keep months for a strength it never had, is
//     passed over for FARQUAY.sail.barren months;
//   - its programme builds up to FARQUAY.sail.slips troopships at once until they lift FARQUAY.sail.lift corps,
//     or FARQUAY.sail.share of its corps in the field where that is fewer: a giant's programme, not a small
//     country's, which keeps the one ship at a time of the rule above.
// Every test of a landing stands as it was here too. With this switch off none of it is read; its notes
// ('st:sails:', 'st:barren:') go with the switch.
//
// Conquerors bring up their armies (the third switch, g.flags.farrail; the same thread, later the same night). The
// find: with both rules above a giant sails on, and stands a third time. Four late wars played three years more
// ended at 62 to 66 in a hundred of its provinces (66 to 73 of its worth, which is what the world is won by; 75
// wins). In two of them 80 enemy harbours still lay a crossing away at the staff's own risk, twenty of them the
// empty harbours of Japan's home islands; no free corps stood within eight marches of any harbour facing them,
// while 98 free foot corps stood a train ride from Hamhung, Pusan and Dairen: a quay is named for corps within its
// marches, and those quays read "0 corps within three marches" for six years. And where a quay was named, the
// staff built up FARQUAY.keep months for beaches where its biggest wave had a third of a chance or less (South
// America: ashore.ts sets against a landing a fifth of the enemy's corps on foreign ground of the same landmass,
// and America keeps some fifty there): seven months at the Falkland Islands, seven at Pointe-Noire, six at Matadi,
// one harbour after another.
// With all three switches on, while a country's war by land is done everywhere (staff.ts sailsNow):
//   - a harbour it has taken on its landmass is named a quay also for the free foot corps the trains could carry
//     the whole way there from beyond the marches (staff.ts abroad, `riders`; game.ts railReach), and its force is
//     sent for by rail when the marches do not fill it (ai.ts callToQuay): the nearest first, nobody from a place
//     he would leave with fewer than FARQUAY.rail.stay, nobody with an enemy beside him. Such a harbour is weighed
//     only when no harbour with a force near it has a beach: weighed with them all from the first month of a late
//     war, the trains took the giant to Japan's islands, which America came back for, before the open shores its
//     armies stood beside, and two wars of four ended lower;
//   - a quay so named (its mark 'st:quayRail:') gathers from the first month the biggest wave the test of strength
//     allows and the ships lift (staff.ts, the staging of the quay), so that the test is made once, on all the
//     staff could send. Only such a quay: until the harbours with a force near them have no beach left, nothing
//     in a country's play is other than with this switch off;
//   - with that whole wave standing ready, a beach where even it, with all the ships could bring in after it, has
//     less than FARQUAY.rail.hopeless of a chance by the staff's own reckoning (staff.ts chanceAshore) is noted
//     ('st:strong:') and left alone by every quay for FARQUAY.sail.barren months (ai.ts crossSea, staff.ts abroad);
//     where every beach refused for strength is such a one the quay is given up that month. A beach refused by
//     less is waited for as before: next month's force, ships or enemy may turn it.
// Every test of a landing stands as it was here too, the test of strength above all: this rule only stops the
// staff asking it of a hopeless beach every month. With this switch off none of it is read; its notes go with it.
//
// Conquerors build their ships in time (the fourth switch, g.flags.farships; the same thread, 26 December 2026). The
// find: in sixteen whole wars from 1939 to August 1945 Japan still stood at the end of seven, with some forty fit
// divisions against six hundred, and nobody landed on its main islands more than four times, mostly with one
// corps. The Soviet Union, which by the end of 1944 held all Korea with four hundred divisions across a strait
// from empty harbours, owned no troopship in any of them until its research reached landing craft in 1945: a
// staff that has no ship names no enemy across the sea (staff.ts seaFoe), so no army abroad's staff ever stood
// (staff.ts abroad), no month was read as 'its war by land is done' (staff.ts sailsNow), and the programme of the
// rules above, which waits for that reading, never laid down the first ship. A ship is six months on the slips.
// With this switch and the two first on, a country 'Conquerors keep sailing' gives a giant's programme (corps
// enough in the field for a lift greater than a landing's force) lays those ships down, two at a time up to that
// lift, while `shipsAhead` holds:
//   - it is at war with a country it cannot march to (no chain of land neighbours joins that capital to the ground
//     in one piece with its own);
//   - of the enemies it can march to, no more than FARQUAY.sail.few of its own corps in the field stand on or
//     beside that ground (the second rule's own reading, corps beyond its stores left out as there), counted
//     with every enemy corps on or beside what it holds across the sea;
//   - of the enemies it cannot march to, no more than FARQUAY.ships.ahead of its own corps in the field stand on
//     or beside that ground: an army of theirs that is a handful to its own (Japan's in Manchuria before the
//     Soviet Union's, a twentieth to a tenth of it in the saved wars) will be gone before the ships are built,
//     which is the whole of 'in time'; one that is half its own (Japan's in China before China's) is a war by
//     land, and ships are no answer to it;
//   - no great power that is not its ally stands at peace on or beside that ground (the first rule's own bar).
// It orders ships and nothing else: who sails in them, from where and against what odds is the rules' above and
// the staff's, as it was. With this switch off, or on without the two first, none of it is read; it notes nothing.

import data from '../../data/campaign/farquay.json';
import open from '../../data/campaign/open.json';
import { majorsOf } from './diplomacy';
import { allied, atWar, pastStores } from './game';
import type { Game, Region } from './types';

export const FARQUAY = data as unknown as {
  busy: number; keep: number; leave: string[];
  sail: { beyond: boolean; few: number; every: number; sure: boolean; slips: number; lift: number; share: number; marches: number; barren: number; rest: number };
  rail: { stay: number; hopeless: number };
  ships: { ahead: number };
};

/** The rule is in play in this campaign. */
export const farQuayOn = (g: Game): boolean => g.flags.open === 1 && g.flags.farquay === 1;

/** The Options switch. */
export function setFarQuay(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.farquay = 1;
  else {
    delete g.flags.farquay;
    // (The quay a staff named under the rule goes with it: its army abroad chooses afresh, by the old reading.)
    for (const k of Object.keys(g.flags)) {
      if (!k.startsWith('st:quayTaken:')) continue;
      const nat = k.slice('st:quayTaken:'.length);
      for (const x of [k, `st:foe:${nat}:o`, `st:quay:${nat}:o`, `st:quayAt:${nat}:o`]) delete g.flags[x];
    }
  }
  return farQuayOn(g) === on;
}

/** True for a country whose landing staff the rule serves: a computer's, alive, not one whose crossings are the Pacific's own. */
export const farQuayFor = (g: Game, nat: string): boolean => farQuayOn(g) && nat !== g.human && !FARQUAY.leave.includes(nat) && !!g.nations[nat]?.alive;

/** 'Conquerors keep sailing' is switched on in this campaign (it acts only where the rule above is on too). */
export const farSailSet = (g: Game): boolean => g.flags.open === 1 && g.flags.farsail === 1;

/** Its Options switch. */
export function setFarSail(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.farsail = 1;
  else {
    delete g.flags.farsail;
    // (Its notes go with it: the month's reading of each country's war by land, and the quays passed over.)
    for (const k of Object.keys(g.flags)) if (k.startsWith('st:sails:') || k.startsWith('st:barren:')) delete g.flags[k];
  }
  return farSailSet(g) === on;
}

/** True for a country 'Conquerors keep sailing' serves: one the rule above serves, with both switches on. */
export const farSailFor = (g: Game, nat: string): boolean => g.flags.farsail === 1 && farQuayFor(g, nat);

/** 'Conquerors bring up their armies' is switched on in this campaign (it acts only where both rules above are on too). */
export const farRailSet = (g: Game): boolean => g.flags.open === 1 && g.flags.farrail === 1;

/** Its Options switch. */
export function setFarRail(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.farrail = 1;
  else {
    delete g.flags.farrail;
    // (Its notes go with it: the beaches found hopeless, and the mark of a quay the trains named.)
    for (const k of Object.keys(g.flags)) if (k.startsWith('st:strong:') || k.startsWith('st:quayRail:')) delete g.flags[k];
  }
  return farRailSet(g) === on;
}

/** True for a country 'Conquerors bring up their armies' serves: one 'Conquerors keep sailing' serves, with all three switches on. */
export const farRailFor = (g: Game, nat: string): boolean => g.flags.farrail === 1 && farSailFor(g, nat);

/** 'Conquerors build their ships in time' is switched on in this campaign (it acts only where the two first rules are on too). */
export const farShipsSet = (g: Game): boolean => g.flags.open === 1 && g.flags.farships === 1;

/** Its Options switch. (It keeps no notes of its own.) */
export function setFarShips(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.farships = 1;
  else delete g.flags.farships;
  return farShipsSet(g) === on;
}

/** True for a country 'Conquerors build their ships in time' serves: one 'Conquerors keep sailing' serves, with this switch on too. */
export const farShipsFor = (g: Game, nat: string): boolean => g.flags.farships === 1 && farSailFor(g, nat);

/** This country's corps in the field. */
const fieldCorps = (g: Game, nat: string): number => {
  let n = 0;
  for (const c of g.corps) if (c.nat === nat && !c.dead && c.kind !== 'fort' && c.town === undefined) n++;
  return n;
};

/**
 * (Conquerors keep sailing.) Its war by land across the sea: the enemy's corps in the field on or beside ground this
 * country holds that is not joined to its capital ('home' is that joined ground, staff.ts `homeGround`).
 */
export function foesAbroad(g: Game, nat: string, home: { on: Uint8Array }): number {
  const seen = new Uint8Array(g.regions.length);
  let n = 0;
  const count = (r: Region): void => {
    if (seen[r.id]) return;
    seen[r.id] = 1;
    for (const u of r.units) if (!u.dead && u.kind !== 'fort' && u.town === undefined && u.nat !== nat && atWar(g, nat, u.nat)) n++;
  };
  for (const r of g.regions) {
    if (r.ctrl !== nat || home.on[r.id]) continue;
    count(r);
    for (const j of r.nb) if (!home.on[j]) count(g.regions[j]);
  }
  return n;
}

/**
 * (Conquerors keep sailing.) True while this country's war by land is done everywhere: on its own landmass by
 * `conqueredShore`, and across the sea the enemy's corps on or beside its ground are no more than 'sail.few' of its
 * own corps in the field. A landing that meets a garrison does not end it; a desert war does.
 */
export function landWarDone(g: Game, nat: string, home: { list: number[]; on: Uint8Array }): boolean {
  if (!farSailFor(g, nat) || !conqueredShore(g, nat, home)) return false;
  return foesAbroad(g, nat, home) <= FARQUAY.sail.few * fieldCorps(g, nat);
}

/**
 * For a country the rule serves whose war by land is done (no field corps of an enemy, nor of a great power that is
 * not its ally, stands on or beside the ground in one piece with its capital, `home`): that ground with only its own country's soil marked, so that the rest of it
 * is the ground it has conquered there, whose harbours its army abroad's staff may weigh as quays (staff.ts
 * `abroad`). Null for anyone else, and while an enemy army is still to be fought by land.
 */
export function conqueredShore(g: Game, nat: string, home: { list: number[]; on: Uint8Array }): Uint8Array | null {
  if (!farQuayFor(g, nat)) return null;
  // (Conquerors keep sailing, the second switch: the enemy's corps on or beside that ground are counted. Those on a
  // province beside it that the country's stores would not reach are out of its army's reach by land, and a few
  // garrisons, 'sail.few' of its own corps in the field, do not keep an army at home. With that switch off the
  // first enemy corps found ends the reading, as it always did.)
  const sail = farSailFor(g, nat), beyond = sail && FARQUAY.sail.beyond;
  // (Read on the supply picture as it was last drawn: a look that drew it afresh here would move the moment supply
  // is drawn, and with it wars this rule has no business in.)
  const great = majorsOf(g);
  let near = 0, taken = false;
  const count = (r: Region, beside: boolean): boolean => {
    let foes = 0;
    for (const u of r.units) {
      if (u.dead || u.kind === 'fort' || u.town !== undefined || u.nat === nat) continue;
      if (atWar(g, nat, u.nat)) foes++;
      // A rival great power's army at peace counts wherever it stands.
      else if (great.includes(u.nat) && !allied(g, nat, u.nat)) return false;
    }
    if (!foes) return true;
    if (!sail) return false;
    if (!(beside && beyond && pastStores(g, nat, r))) near += foes;
    return true;
  };
  const seen = sail ? new Uint8Array(g.regions.length) : null;
  for (const id of home.list) {
    const r = g.regions[id];
    if (r.owner !== nat || r.overseas) taken = true;
    if (!count(r, false)) return null;
    for (const j of r.nb) {
      if (home.on[j] || seen?.[j]) continue;
      if (seen) seen[j] = 1;
      if (!count(g.regions[j], true)) return null;
    }
  }
  if (!taken) return null;
  // (A few garrisons are forgiven only to a country with no war by land across the sea either: an army still
  // fighting there, as Italy's in Libya, keeps the old reading.)
  if (near > 0 && near + foesAbroad(g, nat, home) > FARQUAY.sail.few * fieldCorps(g, nat)) return null;
  const own = new Uint8Array(g.regions.length);
  for (const id of home.list) { const r = g.regions[id]; if (r.owner === nat && !r.overseas) own[id] = 1; }
  return own;
}

/**
 * (Conquerors build their ships in time.) True while this country, at war with a country it cannot march to, has no
 * war by land left that ships would not outlast: see the file's notes for the four tests. It reads the map and
 * nothing a staff has noted, so it answers for a country that owns no ship and so has no staff abroad.
 */
export function shipsAhead(g: Game, nat: string): boolean {
  const n = g.nations[nat];
  if (!farShipsFor(g, nat) || n.capital < 0) return false;
  const N = g.regions.length;
  // (The ground in one piece with its capital, as staff.ts `homeGround` reads it, and all a march could ever reach from it.)
  const on = new Uint8Array(N), list = [n.capital];
  on[n.capital] = 1;
  for (let i = 0; i < list.length; i++) for (const j of g.regions[list[i]].nb) if (!on[j] && g.regions[j].ctrl === nat) { on[j] = 1; list.push(j); }
  const reach = Uint8Array.from(on), far = [...list];
  for (let i = 0; i < far.length; i++) for (const j of g.regions[far[i]].nb) if (!reach[j]) { reach[j] = 1; far.push(j); }
  const over = new Set<string>();
  for (const e of n.atWar) {
    const x = g.nations[e];
    if (x?.alive && x.capital >= 0 && !reach[x.capital]) over.add(e);
  }
  if (!over.size) return false;
  const great = majorsOf(g);
  let near = 0, theirs = 0;
  /** Counts the corps in the field on a province; false where a great power that is no ally stands there at peace. */
  const count = (r: Region, beside: boolean): boolean => {
    for (const u of r.units) {
      if (u.dead || u.kind === 'fort' || u.town !== undefined || u.nat === nat) continue;
      if (atWar(g, nat, u.nat)) {
        if (over.has(u.nat)) theirs++;
        else if (!(beside && FARQUAY.sail.beyond && pastStores(g, nat, r))) near++;
      } else if (great.includes(u.nat) && !allied(g, nat, u.nat)) return false;
    }
    return true;
  };
  const seen = new Uint8Array(N);
  for (const id of list) {
    const r = g.regions[id];
    if (!count(r, false)) return false;
    for (const j of r.nb) {
      if (on[j] || seen[j]) continue;
      seen[j] = 1;
      if (!count(g.regions[j], true)) return false;
    }
  }
  const field = fieldCorps(g, nat);
  return theirs <= FARQUAY.ships.ahead * field && near + foesAbroad(g, nat, { on }) <= FARQUAY.sail.few * field;
}

/**
 * True where this country's programme should order a troopship: its army abroad's staff has named a crossing from a
 * harbour it took on its own landmass (staff.ts `abroad` marks it), none is on the slips, and either its ships
 * cannot lift the landing force (open.json 'descent.force'), or every ship it has carried a corps in each of the
 * last FARQUAY.busy months. Reads the staff's mark and the months' lift notes only: it chooses nothing.
 * (Conquerors keep sailing, the second switch: and while its war by land is done, by the staff's note of this month
 * or the last (staff.ts `sailsNow`), up to 'sail.slips' at once until its ships lift 'sail.lift' corps, or
 * 'sail.share' of its corps in the field where that is fewer; a country too small for that keeps the reading above.)
 * (Conquerors build their ships in time, the fourth switch: and, for a country of that size no staff has so read,
 * while `shipsAhead` holds.)
 */
export function wantsTroopship(g: Game, nat: string): boolean {
  if (!farQuayFor(g, nat)) return false;
  const force = (open as unknown as { descent?: { force?: number } }).descent?.force ?? 3;
  const n = g.nations[nat];
  const slips = n.queue.filter((b) => b.what === 'ship' && b.item === 'tp').length;
  if (farSailFor(g, nat)) {
    const v = g.flags[`st:sails:${nat}`] ?? 0;
    // (Ships for no more than 'sail.share' of its corps in the field: a small country that has cleared its own
    // corner keeps the first rule's one ship at a time for a force of three. The first form let computer Greece,
    // ten corps strong, buy four troopships in place of its town halls and camps.)
    const lift = Math.min(FARQUAY.sail.lift, Math.floor(FARQUAY.sail.share * fieldCorps(g, nat)));
    if (lift > force && (v & 1) === 1 && (v >> 1) >= g.turn - 1) {
      if (slips >= FARQUAY.sail.slips) return false;
      if (n.sealift + slips < lift) return true;
    }
    // (Conquerors build their ships in time, the fourth switch: the same programme for a giant no staff has read
    // that month, a country without a ship has no staff abroad to read it, while `shipsAhead` holds. Asked only
    // where a ship would be ordered on its answer.)
    else if (lift > force && slips < FARQUAY.sail.slips && n.sealift + slips < lift && shipsAhead(g, nat)) return true;
  }
  if (g.flags[`st:quayTaken:${nat}`] !== 1 || slips > 0) return false;
  if (n.sealift < force) return true;
  for (let k = 1; k <= FARQUAY.busy; k++) if ((g.flags[`lift:${nat}:${g.turn - k}`] ?? 0) < n.sealift) return false;
  return true;
}

/** The line the Options screen shows when the switch is thrown. */
export function farQuayHelp(g: Game): string {
  return farQuayOn(g)
    ? 'Conquerors take to the sea: a computer country with no enemy army left on its own continent sails from the harbours it has taken and builds the troopships it needs.'
    : 'A computer country sails only from its own country\'s harbours and builds no troopships, so one that has conquered its continent stays there.';
}

/** The line the Options screen shows when the second switch is thrown. */
export function farSailHelp(g: Game): string {
  if (!farSailSet(g)) return 'A computer country that has conquered its continent lands every few months on one enemy\'s shores, and stops when the nearest are taken.';
  return farQuayOn(g)
    ? 'Conquerors keep sailing: a computer country that has conquered its continent builds two troopships at a time, brings idle armies to its harbours and lands on a new shore each month.'
    : 'Conquerors keep sailing is on, and does nothing until "Conquerors take to the sea" is switched on too.';
}

/** The line the Options screen shows when the third switch is thrown. */
export function farRailHelp(g: Game): string {
  if (!farRailSet(g)) return 'A computer country that keeps sailing gathers its landing forces from the armies near its harbours, and waits half a year at a harbour for a beach that is too strong for it.';
  return farQuayOn(g) && farSailSet(g)
    ? 'Conquerors bring up their armies: once a computer country that keeps sailing has no beach left near its armies, it brings idle armies to its harbours by train. It also stops waiting at a harbour for a beach that is hopeless for the biggest force its ships carry.'
    : 'Conquerors bring up their armies is on, and does nothing until "Conquerors take to the sea" and "Conquerors keep sailing" are switched on too.';
}

/** The line the Options screen shows when the fourth switch is thrown. */
export function farShipsHelp(g: Game): string {
  if (!farShipsSet(g)) return 'A computer country orders troopships only when it already plans a landing, and it plans none while it owns no troopship: a land power that has won its continent can wait years for its first ship.';
  return farQuayOn(g) && farSailSet(g)
    ? 'Conquerors build their ships in time: a big computer country whose only enemies left are across the sea starts building troopships at once, two at a time, though it owns none yet.'
    : 'Conquerors build their ships in time is on, and does nothing until "Conquerors take to the sea" and "Conquerors keep sailing" are switched on too.';
}
