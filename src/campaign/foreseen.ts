// He has read your book (release 2, behind g.flags.foreseen, off as shipped; Brian, 23 December 2026 02:52Z, "keep
// going" on the idea as it was put to him: "attack three times by the same road and the enemy waits there").
//
// Whoever holds a province learns from what he has himself been through there: the attacks he threw back. Where one
// side has attacked the same province in `times` different months of the last `window`, and been thrown back each
// time, the holder expects the next attack there, for as long as that stays true:
//   - His troops in the place defend `defence` stronger against that side (game.ts assess; the battle's ticket says
//     "Expected"): the guns are laid on the approaches the attacker has used before. The player's troops too, where
//     an enemy makes such a habit of one of his provinces.
//   - A computer staff also keeps the corps that stand there in the place, and `corps` more where there is room (a
//     force kept at a place: PlanPhase.staging, which ai.ts holds and fills as it does the capital's guard), unless
//     its own offensive goes out from there that month. The player decides his own reserve.
// When the months go by without that many attacks, the lesson lapses and the reserve is let go.
//
// It is no reading of anybody's mind or orders. Only battles fought for the ground count, and both sides were at
// those: the same fog for everyone. What the player is told:
//   - the month he has made such a habit of a place, a titled line of news that the enemy waits for him there;
//   - the month an enemy has made one of a province of his, a titled line that his staff expects him there again;
//   - one failed attack ahead, a line on his attack card that the next will make it a habit.
//
// Nothing here is read with the switch off, and nothing is written.

import data from '../../data/campaign/foreseen.json';
import { turnToDate, type TicketLine } from '../core/ticket';
import { allied, atWar, headline, placed } from './game';
import { roomLeft } from './islands';
import { fieldCtrl } from './siege';
import { inOrAt } from './towns';
import type { BattleReport, Game, PlanPhase, Region } from './types';

export const FORESEEN = data as unknown as { window: number; times: number; defence: number; corps: number; against: 'all' | 'player' };

// ---- The switch -------------------------------------------------------------------------------------------

/** The rule is in play in this campaign. */
export const foreseenOn = (g: Game): boolean => g.flags.open === 1 && g.flags.foreseen === 1;

/** The Options switch. Off, every lesson drawn is forgotten and every reserve kept for one is let go. */
export function setForeseen(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1) return false;
  if (on) g.flags.foreseen = 1;
  else { delete g.flags.foreseen; delete g.intel.foreseen; }
  return foreseenOn(g) === on;
}

/** For measuring (the tests, whole-war tools): told of each lesson drawn ('waits': against the player; 'habit': by the player's own staff; 'lesson': between two staffs), and each reserve kept or let go. Null in play. */
export const foreseenWatch: { tell: ((e: { what: 'lesson' | 'waits' | 'habit' | 'kept' | 'let go'; nat: string; reg: number; want?: number }) => void) | null } = { tell: null };

// ---- The record: attacks thrown back -------------------------------------------------------------------------

const monthOf = (turn: number): string => turnToDate(turn).label.replace(/ \d+$/, '');
const TIMES = ['No', 'One', 'Two', 'Three', 'Four', 'Five', 'Six', 'Seven', 'Eight', 'Nine', 'Ten', 'Eleven', 'Twelve'];
const timesWord = (n: number): string => (n === 1 ? 'Once' : n === 2 ? 'Twice' : `${TIMES[n] ?? n} times`);
const own = (r: Region, nat: string): number => r.units.filter((u) => u.nat === nat && !u.dead && u.kind !== 'fort').length;

/** Whether an attacker's battles are ones the rule reads: anybody's, or only the player's (data, `against`). */
const read = (g: Game, by: string): boolean => FORESEEN.against === 'all' || by === g.human;

/**
 * The months, of the last `window`, in which the province's holder `nat` threw back an attack there by `att` or a
 * country on its side that he is still at war with, oldest first.
 */
function monthsAt(g: Game, nat: string, id: number, att: string): number[] {
  const seen = new Set<number>();
  for (const h of g.intel.foreseen?.hits[id] ?? []) {
    if (h.t <= g.turn - FORESEEN.window || h.t > g.turn || h.def !== nat || !read(g, h.by) || !atWar(g, nat, h.by)) continue;
    if (h.by === att || allied(g, h.by, att)) seen.add(h.t);
  }
  return [...seen].sort((a, b) => a - b);
}

/** The holder of this ground expects an attack by this country here: it has thrown back enough of them (above). */
export function expectedAt(g: Game, r: Region, att: string): boolean {
  if (!foreseenOn(g) || !g.intel.foreseen?.hits[r.id]) return false;
  return monthsAt(g, r.ctrl, r.id, att).length >= FORESEEN.times;
}

/**
 * What the defence of this ground is multiplied by against this attacker (game.ts assess, the field fight): more
 * than 1 where the holder expects him here. Asked for every attack weighed: 1 at once where nothing is recorded.
 */
export function foreseenMul(g: Game, att: string, r: Region): number {
  if (g.flags.foreseen !== 1 || !g.intel.foreseen?.hits[r.id]) return 1;
  return expectedAt(g, r, att) ? 1 + FORESEEN.defence : 1;
}

/**
 * A battle has been booked (game.ts): an attack thrown back is noted for the ground's holder, and ground that changed
 * hands forgets what its last holder had learned there. The player's own staff reads an enemy's habit the same way,
 * and says so the month it is one. Nothing with the switch off.
 */
export function attackNoted(g: Game, rep: BattleReport): void {
  if (!foreseenOn(g)) return;
  const F = FORESEEN, r = g.regions[rep.region];
  if (!r) return;
  const b = (g.intel.foreseen ??= { hits: {} });
  if (rep.taken) {
    delete b.hits[r.id];
    for (const k of Object.keys(b.kept ?? {})) if (+k.split(':')[1] === r.id) delete b.kept![k];
    return;
  }
  // (A field lost with the town holding, ground given up as ordered, a pocket's breakout and a storm of the town's
  // own walls are no attack thrown back from the province.)
  if (rep.siege || rep.yielded || rep.breakout || rep.town) return;
  const holder = r.ctrl;
  if (!g.nations[holder]?.alive || !atWar(g, holder, rep.attNat)) return;
  // (Once a month, what is past its use is dropped from every province's list.)
  if (b.swept !== g.turn) {
    for (const k of Object.keys(b.hits)) { const left = b.hits[+k].filter((h) => h.t > g.turn - F.window); if (left.length) b.hits[+k] = left; else delete b.hits[+k]; }
    b.swept = g.turn;
  }
  const was = monthsAt(g, holder, r.id, rep.attNat).length;
  const list = (b.hits[r.id] ??= []);
  if (!list.some((h) => h.t === g.turn && h.by === rep.attNat && h.def === holder)) list.push({ t: g.turn, by: rep.attNat, def: holder });
  const months = monthsAt(g, holder, r.id, rep.attNat);
  if (was >= F.times || months.length < F.times) return;
  // The lesson is drawn this month. Whoever of the two is the player is told.
  const me = g.human, place = inOrAt(r), name = place.replace(/^(in|at) /, ''), up = Math.round(F.defence * 100);
  const count = `${timesWord(months.length)} since ${monthOf(months[0])}`;
  if (me && (rep.attNat === me || allied(g, rep.attNat, me)) && holder !== me) {
    const adj = g.nations[holder]?.adj ?? holder;
    headline(g, 'event', `${count} ${rep.attNat === me ? 'your attacks' : 'your side\'s attacks'} ${place} have been thrown back. The ${adj} staff has read your book: it expects you there again, and its troops will defend the place ${up}% stronger for as long as you keep coming. Another road would find it less ready.`, holder, r.id, { arm: 'land', head: `The enemy waits for you ${place}` });
    foreseenWatch.tell?.({ what: 'waits', nat: holder, reg: r.id });
  } else if (me && holder === me) {
    headline(g, 'event', `${count} the enemy has attacked ${name} and been thrown back. Your staff has read his book: it expects him there again, and your troops will defend the place ${up}% stronger for as long as he keeps coming.`, rep.attNat, r.id, { arm: 'land', head: `The enemy keeps coming ${place.replace(/^in /, 'at ')}` });
    foreseenWatch.tell?.({ what: 'habit', nat: rep.attNat, reg: r.id });
  } else foreseenWatch.tell?.({ what: 'lesson', nat: holder, reg: r.id });
}

// ---- The staff's lesson ---------------------------------------------------------------------------------------

/**
 * The forces a computer staff keeps where it expects to be attacked again (staff.ts, as the month's plan is made): by
 * province name, the corps to stand there. The number is fixed the day the lesson is drawn and kept while it lasts,
 * so the place is not filled deeper every month. A province its own blow goes out from is left to the blow.
 */
export function foreseenStaging(g: Game, nat: string, ph: PlanPhase): Record<string, number> {
  const out: Record<string, number> = {};
  const b = g.intel.foreseen, F = FORESEEN;
  if (!foreseenOn(g) || !b || nat === g.human || (F.against === 'player' && !g.human)) return out;
  // (The lesson holds against whichever enemy has made the habit.)
  const learned = (id: number): boolean => [...new Set((b.hits[id] ?? []).map((h) => h.by))].some((by) => monthsAt(g, nat, id, by).length >= F.times);
  const strikes = new Set([...(ph.targets ?? []), ...(ph.main ?? []), ...(ph.axis ?? [])]);
  const foes = ph.posture === 'attack' ? new Set(ph.enemies ?? []) : null;
  const ids = new Set([...Object.keys(b.hits).map(Number), ...Object.keys(b.kept ?? {}).filter((k) => k.startsWith(`${nat}:`)).map((k) => +k.split(':')[1])]);
  for (const id of [...ids].sort((x, y) => x - y)) {
    const r = g.regions[id], k = `${nat}:${id}`;
    const letGo = (): void => { if (b.kept?.[k]) { delete b.kept[k]; foreseenWatch.tell?.({ what: 'let go', nat, reg: id }); } };
    if (!r || r.ctrl !== nat || fieldCtrl(g, r) !== nat || !learned(id)) { letGo(); continue; }
    const next = r.nb.map((j) => g.regions[j]);
    if (!next.some((x) => atWar(g, nat, fieldCtrl(g, x)))) { letGo(); continue; }
    // (Its own offensive goes out from here this month: the corps in the place are the blow's. The lesson is not forgotten.)
    if (next.some((x) => strikes.has(x.name) || (foes !== null && foes.has(fieldCtrl(g, x))))) continue;
    let kept = b.kept?.[k];
    if (!kept) {
      const had = own(r, nat), free = Math.max(0, Math.floor(roomLeft(g, r, nat, placed(g, r, nat).length)));
      kept = (b.kept ??= {})[k] = { want: had + Math.min(F.corps, free), had, since: g.turn };
      foreseenWatch.tell?.({ what: 'kept', nat, reg: id, want: kept.want });
    }
    if (kept.want > 0) out[r.name] = kept.want;
  }
  return out;
}

// ---- What the player is shown --------------------------------------------------------------------------------

/**
 * The line his attack card carries about his own habit, from his own attacks there in the months the rule looks
 * over: one failed attack short of a habit, the warning; once it is one and the card's ticket does not already say
 * "Expected" (`said`: the defence is only reckoned, under fog, and the ticket is not the battle's own), that the
 * enemy expects him. Null where there is nothing to say.
 */
export function foreseenLine(g: Game, to: number, said = false): TicketLine | null {
  const me = g.human, r = g.regions[to], F = FORESEEN;
  if (!foreseenOn(g) || !me || !r || allied(g, me, r.ctrl)) return null;
  const n = monthsAt(g, r.ctrl, to, me).length, up = Math.round(F.defence * 100);
  if (n >= F.times) return said ? null : expectedLine(g, me, r);
  if (n !== F.times - 1) return null;
  return { label: 'Your habit', value: `Attacks here were thrown back in ${n} of the last ${F.window} months`, effect: `Thrown back here once more and the enemy will expect you at this place: its defence up ${up}% while you keep coming` };
}

/** The battle ticket's line where the defence expects the attack (game.ts assess). */
export function expectedLine(g: Game, att: string, r: Region): TicketLine {
  const n = monthsAt(g, r.ctrl, r.id, att).length;
  return { label: 'Expected', value: `Attacks here were thrown back in ${n} of the last ${FORESEEN.window} months: the defenders expect the next one`, effect: `Defence up ${Math.round(FORESEEN.defence * 100)}%` };
}

/** The words of the switch's note. */
export function foreseenHelp(g: Game): string {
  const F = FORESEEN;
  return foreseenOn(g)
    ? `He has read your book is on: whoever throws back attacks on one province in ${TIMES[F.times].toLowerCase()} of ${TIMES[F.window].toLowerCase()} months expects the next one there, and his troops defend the place ${Math.round(F.defence * 100)}% stronger against that enemy while it lasts. A computer-led staff also keeps a reserve there. It works for you too, where an enemy keeps coming at a province of yours.`
    : 'He has read your book is off: a staff draws no lesson from where it has been attacked before.';
}
