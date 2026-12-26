// The month that stops at sea (release 2, the 3D game's row `seacommand`; Battle/SEA-LIVE.md): where a fleet of the
// player's meets the enemy as his month closes, the month waits while he takes the fleet himself or leaves the action to
// his staff.
//
// Looking ahead (TC.seaLook) plays the whole month on a copy before the month itself, so every month would cost him
// two. Here the month is played once. TC.endMonth plays it as ever, the staff's dice standing in for every action,
// and notes the actions of his that the field can fight. With none, which is nearly every month, that was the month: its
// answer goes out, and all it cost was a copy of the war as text. With one, the month as played is put by, the war goes
// back to the moment he ended it, and the answer is the card in place of the month:
//
//   TC.seaMode('ask' | 'never'[, again]) -> { mode, rest }: whether his months stop at sea at all. The 3D game tells it
//                               before each month's end; it starts at 'never' and is kept outside the save, so the rules
//                               stop no month they were not told they may. rest: he has said "don't ask again in this
//                               war" (kept in the war); again: true forgets that, for the switch turned on by hand, and
//                               false says it, for the tick on a card whose battle he then commanded
//   TC.endMonth()            -> the month's answer; or, where it stops, { steps: [], ..., month: null, sea: the offer below }
//                               with no 'view': the table stands as he left it
//   TC.seaLeave(key[, { rest }]) -> he leaves it to the staff: the month put by, at once, as the staff fought it; or the
//                               month's next action of his, if it has another. rest: true: don't ask again in this war.
//                               null where no month waits (then TC.endMonth ends it, and never stops at that action again)
//   TC.seaStart(key), ... TC.battleEnd() -> he takes it: the action opens as battle-bridge.ts has it. Then TC.endMonth
//                               once more: the month is played from the same moment with his result in place of the
//                               dice, and may stop at a later action
//
// A month stops at most MOST times, never twice at one action, and never where anything here fails: the month as the
// staff fought it stands. With the mode at 'never' TC.endMonth is the month's end and nothing else runs.

import { chanceFor } from '../../../src/battle/sea/desk';
import { meetingKey, seaMaybe, type SeaAhead, type SeaPlayed } from '../../../src/battle/sea/handoff';
import { fieldFights, nightWords, seaTicket } from '../../../src/battle/sea/ticket';
import { SEA_CLASSES, type SeaShips, type SeaTicket } from '../../../src/battle/sea/types';
import { andList, kindsOf, theFleet } from '../../../src/battle/sea/words';
import type { Side } from '../../../src/battle/core/types';
import { seaField, type SeaFought, type SeaMeeting } from '../../../src/campaign/navy';
import { seaWhere } from '../../../src/campaign/sea-words';
import type { Game } from '../../../src/campaign/types';

/** The most a month stops for him. */
export const MOST = 3;

export interface SeaOfferHooks {
  game: () => Game;
  /** The month's end itself (campaign-bridge.ts endMonthWithLessons). */
  endMonth: () => object;
  /** The war and the table as they stand, remembered: the answer puts them back, and says whether it could. */
  before: () => () => boolean;
  /** The war and the table as the month left them, put by: the answer lays them down again. */
  after: () => () => void;
  /** The battle bridge's side: the actions TC.seaStart opens, and the results it keeps for the month. */
  door: { met: (list: SeaAhead[]) => void; played: SeaPlayed };
}

/** One side of the card: its fleets, and its ships in a line. */
export interface OfferSide { nat: string; adj: string; fleets: string[]; name: string; line: string; ships: SeaShips }
/** The card's own words and figures. */
export interface SeaOffer {
  key: string;
  title: string;
  date: string;
  zone: number;
  zoneName: string;
  /** Who met whom, and where: "The Home Fleet has met the German Battle Fleet in the Norwegian Sea." */
  words: string;
  mine: OfferSide;
  theirs: OfferSide;
  /** By night only: "A night action, with a half moon." and whose radar finds the range. */
  light?: string;
  /** His staff's chance, 0 to 1, and what they say of it. */
  chance: number;
  staff: string;
}

const cap1 = (s: string): string => s.charAt(0).toUpperCase() + s.slice(1);

/** The staff's word on a chance: the attack card's verdicts, as a fleet's staff would say them. */
export function staffSays(p: number): string {
  const n = Math.min(99, Math.max(1, Math.round(p * 100)));
  const about = `your staff would win it about ${n} time${n === 1 ? '' : 's'} in 100.`;
  if (p >= 0.95) return 'Your staff is all but certain of winning it.';
  if (p >= 0.6) return `The odds favour you: ${about}`;
  if (p >= 0.3) return `It could go either way: ${about}`;
  return p >= 0.005 ? `A long shot: ${about}` : 'Your staff sees no way to win it.';
}

/** The card for an action, from its ticket. */
export function offerOf(a: SeaAhead): SeaOffer {
  const t: SeaTicket = a.ticket, me: Side = t.att.human ? 'att' : 'def', them: Side = me === 'att' ? 'def' : 'att';
  const side = (s: Side): OfferSide => {
    const fleets = t.place.fleets.filter((f) => f.side === s), ships: SeaShips = { bb: 0, cv: 0, ca: 0, dd: 0 };
    for (const f of fleets) for (const c of SEA_CLASSES) ships[c] += Math.floor(f.ships[c] + 1e-9);
    // A fleet that is not his country's own says whose it is, unless its name does ("the Royal Canadian Navy").
    const said = (f: { name: string; nat: string }): string => {
      const adj = f.nat === t[s].nat ? t[s].adj : '';
      return f.nat === t[me].nat || !adj || f.name.includes(adj) ? theFleet(f.name) : `the ${adj} ${f.name}`;
    };
    return { nat: t[s].nat, adj: t[s].adj, fleets: fleets.map((f) => f.name), name: andList(fleets.map(said)), line: cap1(andList(kindsOf(ships)) || 'no ships'), ships };
  };
  const mine = side(me), theirs = side(them), one = (x: OfferSide): boolean => x.fleets.length === 1;
  const where = seaWhere(t.place.zoneName);
  const words = me === 'att' ? `${cap1(mine.name)} ${one(mine) ? 'has' : 'have'} met ${theirs.name} ${where}.`
    : `${cap1(theirs.name)} ${one(theirs) ? 'has' : 'have'} found ${mine.name} ${where}.`;
  const chance = chanceFor(t, me);
  return { key: a.key, title: t.title, date: t.date, zone: t.place.zone, zoneName: t.place.zoneName, words, mine, theirs, ...(t.place.night ? { light: nightWords(t.place.night, { att: t.att.adj, def: t.def.adj }) } : {}), chance: Math.round(chance * 1000) / 1000, staff: staffSays(chance) };
}

/** A month under way that has stopped for him: from which war and turn, what it has asked, and what he has fought. */
interface Stop {
  g: Game;
  turn: number;
  asked: Set<string>;
  fought: SeaPlayed;
  stops: number;
  /** The month as the staff fought it: its later actions of his, its war and table, and its answer. */
  kept: { met: SeaAhead[]; put: () => void; out: object } | null;
}

export function seaOfferCalls(h: SeaOfferHooks) {
  let mode: 'ask' | 'never' = 'never';
  let stop: Stop | null = null;

  /** The month played once, noting each action of his that the field can fight and he has not been asked about. */
  function watched(asked: Set<string>): { out: object; met: SeaAhead[] } {
    const met: SeaAhead[] = [], me = h.game().human, was = seaField.fought;
    seaField.fought = (m: SeaMeeting): SeaFought | undefined => {
      const fought = was?.(m);
      if (fought) return fought;
      try {
        const g = h.game(), key = meetingKey(m);
        if (asked.has(key) || !g.fleets.some((f) => f.nat === me && (m.mine.includes(f.id) || m.met.includes(f.id)))) return undefined;
        const ticket = seaTicket(g, m);
        if (fieldFights(ticket)) met.push({ key, meeting: { ...m, mine: [...m.mine], met: [...m.met] }, ticket });
      } catch { /* (the staff settles what cannot be told) */ }
      return undefined;
    };
    try { return { out: h.endMonth(), met }; } finally { seaField.fought = was; }
  }

  /** The card in the month's place. */
  const answer = (sea: SeaOffer) => ({ steps: [], headlines: [], events: [], fallen: null, announce: [], newsreel: null, year: null, month: null, ready: [], sea });

  /** quiet: the same month once more for a raid he has fought since (scramble-offer.ts): what he fought at sea stands, and nothing there is asked again. */
  function endMonth(quiet = false): object {
    const s = h.game();
    if (stop && (stop.g !== s || stop.turn !== s.turn)) stop = null; // (another war has been opened since)
    const st = stop;
    stop = null;
    // What he has fought this month stands in for the dice, however often the month is played.
    const fought: SeaPlayed = new Map([...(st?.fought ?? []), ...h.door.played]);
    for (const [key, p] of fought) h.door.played.set(key, p);
    const asks = !quiet && mode === 'ask' && !!s.human && s.flags.seaStaff !== 1 && (st?.stops ?? 0) < MOST && seaMaybe(s);
    let back: (() => boolean) | null = null;
    if (asks) { try { back = h.before(); } catch { back = null; } }
    if (!back) return h.endMonth();
    const { out, met } = watched(st?.asked ?? new Set());
    if (!met.length) return out;
    const put = h.after();
    try {
      const first = met.shift()!, sea = offerOf(first);
      if (!back()) { put(); return out; }
      const g = h.game();
      stop = { g, turn: g.turn, asked: new Set([...(st?.asked ?? []), first.key]), fought, stops: (st?.stops ?? 0) + 1, kept: { met, put, out } };
      h.door.met([first]);
      return answer(sea);
    } catch { put(); stop = null; return out; }
  }

  return {
    endMonth,
    /** For the bridge, not the table: whether the 3D game lets him command his fleets, and what he has fought by hand
     *  that the month's end has not booked yet, which a save carries (or a war closed on the result's card forgets it). */
    seaDesk: {
      commands: (): boolean => mode === 'ask',
      fought: (): SeaPlayed => {
        const s = h.game(), st = stop && stop.g === s && stop.turn === s.turn ? stop.fought : [];
        return new Map([...st, ...h.door.played].filter(([, p]) => p.meeting.turn === s.turn));
      },
      /** Another war is on the table, with what its save carried. */
      opened: (played: SeaPlayed): void => {
        stop = null;
        h.door.played.clear();
        for (const [key, p] of played) h.door.played.set(key, p);
      },
    },
    seaMode(to: string, again?: boolean) {
      mode = to === 'ask' ? 'ask' : 'never';
      let rest = false;
      try {
        const s = h.game();
        if (again === true) delete s.flags.seaStaff;
        else if (again === false) s.flags.seaStaff = 1;
        rest = s.flags.seaStaff === 1;
      } catch { /* (no war is open) */ }
      return { mode, rest };
    },
    seaLeave(key: string, o?: { rest?: boolean }) {
      const st = stop, kept = st?.kept;
      if (!st || !kept || st.g !== h.game() || st.turn !== st.g.turn || !st.asked.has(String(key))) return null;
      const next = o?.rest || st.stops >= MOST ? undefined : kept.met.shift();
      if (next) {
        try {
          const sea = offerOf(next);
          st.asked.add(next.key);
          st.stops++;
          h.door.met([next]);
          return answer(sea);
        } catch { /* (the month as the staff fought it, then) */ }
      }
      stop = null;
      h.door.met([]);
      kept.put();
      if (o?.rest) h.game().flags.seaStaff = 1;
      return kept.out;
    },
  };
}
