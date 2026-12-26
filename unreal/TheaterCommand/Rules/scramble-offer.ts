// The month that stops for an enemy raid (release 2, the 3D game's row `flyDefend`, on by Brian's pick of 26 December 2026): where the
// enemy comes for the player's ground by day and his fighters go up to meet the raid, the month waits while he takes them
// himself or leaves the raid to his staff. The card is the 3D game's SCRAMBLE card (CampaignPlayerController.cpp
// OfferScramble; the contract, /mnt/project-files/air-battles/every-kind/CONTRACT.md section 7).
//
// As at sea (Rules/sea-offer.ts, whose way of stopping a month this is), the month is played once. TC.endMonth plays it
// as ever, the staff's dice standing in for every raid, and keeps the war as it stood when a raid worth flying was about
// to be met. With none, which is most months, that was the month: its answer goes out. With one, the month as played is
// put by, the war goes back to the moment he ended it, and the answer is the card in place of the month:
//
//   TC.scrambleMode(mode)    -> { mode }: 'big' (the 3D game's OPTIONS default), 'every' or 'never', told before every
//                               TC.endMonth. It starts at 'never' and is kept outside the save: with the 3D game's switch
//                               off no month stops, nothing below runs, and the war is the war without this file.
//   TC.endMonth()            -> the month's answer; or, where it stops, { steps: [], ..., month: null, scramble: the offer
//                               below } with no 'view': the table stands as he left it
//   TC.scrambleLeave(id, { rest }) -> he leaves it to the staff: the month put by, at once, as the staff fought it; or the
//                               month's next raid ('every' alone). rest: true, the card's tick: the staff has every raid
//                               left this month. null where no month waits on that id (then TC.endMonth ends it).
//   TC.scrambleStart(id)     -> { sky, view } as TC.airStart: his side the defender, against the raid as it came. Then
//                               TC.battleTick and the rest, and TC.battleEnd() -> { ok, note, after, again: true }: his
//                               result is kept, and TC.endMonth once more plays the month from the same moment with it in
//                               place of the dice. The after card is made on the war as it stood at the raid.
//
// Which raids stop a month. Under 'big' at most one in a month, and after it none for DAY_RAID.apart months: the great
// raid by day, which a computer staff makes only while his months may stop for it (src/campaign/dayraid.ts: without it
// next to no raid of theirs by day comes where his fighters can rise), or else a raid by day or a fight for the sky over
// his ground that is open and big enough. (Those raids come late in the war, American bombers with no escort over the
// Ruhr and Hamburg: the air battle tester's wars of 26 December 2026 had 14 of them in 29 months of Germany's, met by 50
// to 220 of his fighters, and his staff fought every one without a word to him.) Under 'every', up to MOST a month: any
// raid by day on his ground that 'few' of his fighters or more go up to meet. By night next to none of them do, so a
// night raid stays with the staff.
//
// His ships (the row `flyDefendShips`, TC.scrambleMode(mode, { ships: true })): a strike on a fleet of his at sea, or on his
// ships in a harbor of his own, that his fighters go up to meet, stops the month too, inside the same allowance (Brian, 24
// November 2026: "i want every air battle playable"). His carriers' own fighters over his carriers, against dive bombers and
// torpedo planes. Told nothing of ships, no month stops for one, and the staff meets them all as before.
//
// Whatever fails here, the month as the staff fought it stands.

import { afterCard, type FoughtAir } from '../../../src/campaign/airfought';
import { fly, forecastAir, raidField, type RaidMeeting } from '../../../src/campaign/air';
import { GREAT, dayRaid, nextGreatRaid, noteGreatRaid } from '../../../src/campaign/dayraid';
import { shipList } from '../../../src/campaign/navy';
import { seaWhere } from '../../../src/campaign/sea-words';
import { SHIP_KINDS, airTicket, flyKinds } from '../../../src/battle/air/ticket';
import type { SeaPlayed } from '../../../src/battle/sea/handoff';
import { placeName } from '../../../src/campaign/game';
import { loadGame, saveGame } from '../../../src/campaign/save';
import type { AirFleet, AirMission, Game, ShipClass, Ships } from '../../../src/campaign/types';
import { raidWords, scrambleCalls, type ScrambleMode, type ScrambleOffer } from './scramble-demo';

/** The most a month stops for him under 'every'. */
export const MOST = 3;
/** The fighters of his that must go up under 'every'; and under 'big' a fight's size, each side, and how open it must be (the raider's chance): a fight for the sky, and a raid of bombers, which he may be likelier to turn back. */
const FEW = 20, BIG = { size: 40, high: 0.8, low: { superiority: 0.2, bomb: 0.1 } };
/** A strike on his ships under 'big': a carrier or a battleship among them; fewer aircraft make one (a carrier has 30 to 40 fighters). It may be a little less open than a raid on a city: what he stands to lose is his to fight for, and his fighters sent high turn back about one strike in four that the staff's own way loses (30 staged strikes, four throws each, 26 December 2026). */
const STRIKE = { size: 20, high: 0.9, low: 0.1 };

/** The offer as the month's answer carries it (the contract's scramble object). */
export type MonthScramble = Omit<ScrambleOffer, 'demo'> & {
  /** A strike on a fleet at sea: where on the map it lies ('target' is no province then, and is not told). */
  at?: [number, number];
};

export interface ScrambleHooks {
  game: () => Game;
  /** The month's end as the table has it, which may itself stop at sea (Rules/sea-offer.ts); quiet: nothing at sea is asked again. */
  endMonth: (quiet?: boolean) => object;
  seaLeave: (key: string, o?: { rest?: boolean }) => object | null;
  /** What he has fought at sea this month by hand: the month forgets it once it is played, and it is wanted again where the war goes back. */
  seaDesk: { fought: () => SeaPlayed; opened: (played: SeaPlayed) => void };
  /** The war and the table as they stand, remembered: the answer puts them back, and says whether it could. */
  before: () => () => boolean;
  /** The war and the table as the month left them, put by: the answer lays them down again. */
  after: () => () => void;
  /** The battle bridge's (battle-bridge.ts): a raid's battle on a war of its own, his side the one given. */
  airStartOn: (g: Game, kind: string, target: number, ids: number[], nat: string, me: 'att' | 'def', settle?: (fought?: FoughtAir) => unknown) => unknown;
}

/** A raid met as the month was played: which it was, the war as it stood then, and its card. */
interface Met { key: string; text: string; nat: string; m: AirMission; target: number; ids: number[]; salt: string; offer: MonthScramble }
/** A month under way that has stopped for him. */
interface Stop {
  g: Game;
  turn: number;
  /** The raid the card on the table is for. */
  open: Met;
  met: Met[];
  asked: Set<string>;
  /** His own results, by raid, for the month's end. */
  fought: Map<string, FoughtAir>;
  stops: number;
  /** What he fought at sea in this month before it. */
  sea: SeaPlayed;
  /** The month as the staff fought it. */
  put: () => void;
  out: object;
}

const keyOf = (g: Game, r: Pick<RaidMeeting, 'nat' | 'm' | 'target'>, ids: number[]): string => `raid:${g.turn}:${r.m}:${r.target}:${r.nat}:${ids.join('.')}`;

/** What his staff says of the raid's chance, told from his side. */
export function staffOnRaid(raider: number): string {
  const n = Math.min(95, Math.max(5, Math.round((1 - raider) * 20) * 5));
  return n >= 60 ? `Your staff expects to turn it back: about ${n} times in 100.`
    : n >= 40 ? `It could go either way: your staff would turn it back about ${n} times in 100.`
    : `Your staff fears it gets through: it would turn it back only about ${n} times in 100.`;
}

const sumShips = (all: Ships[]): Ships => all.reduce((s, x) => { for (const k in x) s[k as ShipClass] = (s[k as ShipClass] ?? 0) + x[k as ShipClass]; return s; }, {} as Ships);
/** (as raidWords says it: exact under 50, the nearest ten from there up) */
const about = (n: number): string => (n < 50 ? n : Math.round(n / 10) * 10).toLocaleString('en');

/** A strike on his ships, for the card: whose aircraft, on which ships and where, how many, and what he has to meet them. */
export function strikeWords(r: { adj: string; name: string; sea: string | null; ships: string; bombers: number; escorts: number; fighters: number; groups: string[] }): string {
  const where = r.sea ? `${/^(the|force|task) /i.test(r.name) ? r.name : `the ${r.name}`} ${r.sea}` : `your ships at ${r.name}`;
  return `${r.adj} aircraft are heading for ${where} (${r.ships}): about ${about(r.bombers)} bombers, ${r.escorts > 0 ? `with ${about(r.escorts)} fighters as escort` : 'with no escort'}. `
    + `About ${about(r.fighters)} of your fighters can rise to meet them${r.groups.length ? ` (${r.groups.slice(0, 3).join(', ')}${r.groups.length > 3 ? ' and more' : ''})` : ''}.`;
}

export function scrambleOffers(h: ScrambleHooks) {
  const demo = scrambleCalls(h.game, h.airStartOn);
  let mode: ScrambleMode = 'never';
  /** Strikes on his ships stop a month too. */
  let ships = false;
  let stop: Stop | null = null;
  /** A month that has stopped at sea: the raids met as it was played, which come after his action there. */
  let atSea: { g: Game; turn: number; met: Met[]; back: () => boolean; sea: SeaPlayed } | null = null;

  /** A strike on ships, and whether some of them are his. */
  const strike = (r: { m: AirMission }): boolean => r.m === 'fleet' || r.m === 'harbour';
  /** His carriers and battleships it goes for: what makes a strike worth stopping a month for. */
  const great = (r: RaidMeeting): number => r.a.ships.reduce((n, x) => n + (x.nat === r.g.human ? (x.ships.cv ?? 0) + (x.ships.bb ?? 0) : 0), 0);
  const onHisShips = (r: RaidMeeting, me: string): boolean => ships && strike(r) && r.a.ships.some((x) => x.nat === me);
  /** With the battles over ships open to him, whatever he may fly of his own: a strike is ticketed as FLY IT YOURSELF would. */
  function openShips<T>(on: boolean, f: () => T): T {
    if (!on) return f();
    const was = flyKinds();
    flyKinds([...was, ...SHIP_KINDS]);
    try { return f(); } finally { flyKinds(was); }
  }

  /** Whether a raid is worth his flying it, by the setting. */
  function worth(r: RaidMeeting, his: number): boolean {
    if (r.m !== 'bomb' && r.m !== 'superiority' && !strike(r)) return false;
    if (mode === 'every') return his >= FEW;
    if (r.g.turn < nextGreatRaid(r.g)) return false;
    if (strike(r)) {
      if (his < STRIKE.size || r.a.B < STRIKE.size || !great(r)) return false;
      const open = forecastAir(r.g, r.a, r.m, r.target).success;
      return open >= STRIKE.low && open <= STRIKE.high;
    }
    if (r.salt === GREAT) return true;
    const m = r.m === 'bomb' ? 'bomb' : 'superiority';
    if (his < BIG.size || (m === 'bomb' ? r.a.B : r.a.E) < BIG.size) return false;
    const chance = forecastAir(r.g, r.a, r.m, r.target).success;
    return chance >= BIG.low[m] && chance <= BIG.high;
  }

  /** The card of a raid about to be met, or null where the battle in the air can't be fought for it. */
  function offerFor(r: RaidMeeting, me: string, ids: number[], key: string): MonthScramble | null {
    const { ticket: t } = airTicket(r.g, r.m as 'bomb', r.target, ids, r.nat);
    if (!t || t.def.nat !== me || !t.def.forces.length) return null;
    const sum = (rows: typeof t.att.forces, k: string): number => rows.filter((f) => f.kind === k).reduce((s, f) => s + f.men, 0);
    const bombers = sum(t.att.forces, 'bmr'), escorts = sum(t.att.forces, 'ftr'), fighters = sum(t.def.forces, 'ftr');
    if (fighters <= 0) return null;
    const adj = r.g.nations[r.nat]?.adj ?? r.nat, groups = [...new Set(t.def.forces.map((f) => f.name))];
    if (strike(r)) {
      const his = r.a.ships.filter((x) => x.nat === me), fleet = r.m === 'fleet' ? his[0] : null, zone = fleet ? r.g.seas[fleet.zone] : null;
      const name = fleet ? fleet.name : placeName(r.g.regions[r.target].name);
      const words = `${strikeWords({ adj, name, sea: zone ? seaWhere(zone.name) : null, ships: shipList(sumShips(his.map((x) => x.ships))), bombers, escorts, fighters, groups })} ${staffOnRaid(forecastAir(r.g, r.a, r.m, r.target).success)}`;
      return { id: key, kind: r.m as 'fleet', target: fleet ? -1 : r.target, name, nat: r.nat, adj, words, ticket: true, bombers, escorts, fighters, groups, ...(zone ? { at: [zone.x, zone.y] as [number, number] } : {}) };
    }
    const name = placeName(r.g.regions[r.target].name);
    const words = `${raidWords({ adj, name, bombers, escorts, fighters, groups })} ${staffOnRaid(forecastAir(r.g, r.a, r.m, r.target).success)}`;
    return { id: key, kind: r.m as 'bomb', target: r.target, name, nat: r.nat, adj, words, ticket: true, bombers, escorts, fighters, groups };
  }

  /** The month played once: his own results in place of the dice, and each raid worth flying noted as it comes. */
  function watched(asked: Set<string>, fought: Map<string, FoughtAir>, notes: boolean): { out: object; met: Met[] } {
    const met: Met[] = [], was = raidField.fought, wasOn = dayRaid.on;
    raidField.fought = (r: RaidMeeting): FoughtAir | undefined => {
      const given = was?.(r);
      if (given) return given;
      try {
        const me = r.g.human;
        // (his ground or his ships, and the war on the table: a month looked at on a copy is nobody's raid)
        if (!me || r.g !== h.game()) return undefined;
        if (!onHisShips(r, me) && (r.g.regions[r.target]?.ctrl !== me || (r.m !== 'bomb' && r.m !== 'superiority'))) return undefined;
        const ids = r.fleets.map((f) => f.id), key = keyOf(r.g, r, ids), mine = fought.get(key);
        if (mine) { noteGreatRaid(r.g); return mine; }
        // (under 'big' the month's first, whose place a great raid takes where one comes after it)
        const full = mode === 'big' ? met.length > 0 && (met[0].salt === GREAT || r.salt !== GREAT) : met.length >= MOST;
        if (!notes || full || asked.has(key)) return undefined;
        const his = r.a.def.reduce((s, x) => s + (x.f.nat === me ? x.f.ftr * x.w : 0), 0);
        if (!worth(r, his)) return undefined;
        const offer = openShips(strike(r), () => offerFor(r, me, ids, key));
        if (offer && mode === 'big') met.length = 0;
        if (offer) met.push({ key, text: saveGame(r.g), nat: r.nat, m: r.m, target: r.target, ids, salt: r.salt, offer });
      } catch { /* (the staff settles what cannot be told) */ }
      return undefined;
    };
    dayRaid.on = true;
    try { return { out: h.endMonth(fought.size > 0), met }; } finally { raidField.fought = was; dayRaid.on = wasOn; }
  }

  /** The card in the month's place. */
  const answer = (scramble: MonthScramble) => ({ steps: [], headlines: [], events: [], fallen: null, announce: [], newsreel: null, year: null, month: null, ready: [], scramble });

  /** The month as played put by, the war gone back, and its first raid's card; the month itself where that can't be done. */
  function halt(out: object, met: Met[], back: () => boolean, sea: SeaPlayed, st: Stop | null): object {
    const put = h.after(), first = met.shift()!;
    try {
      if (!back()) { put(); return out; }
      h.seaDesk.opened(sea);
      const g = h.game();
      stop = { g, turn: g.turn, sea, open: first, met, asked: new Set([...(st?.asked ?? []), first.key]), fought: st?.fought ?? new Map(), stops: (st?.stops ?? 0) + 1, put, out };
      return answer(first.offer);
    } catch { put(); stop = null; return out; }
  }

  /** The month as the staff fought it laid down: no such month again for a while ('big'). */
  function lay(st: Stop): object {
    stop = null;
    st.put();
    h.seaDesk.opened(new Map());
    noteGreatRaid(h.game());
    return st.out;
  }

  function endMonth(): object {
    const s = h.game();
    if (stop && (stop.g !== s || stop.turn !== s.turn)) stop = null; // (another war has been opened since)
    const st = stop;
    stop = null; atSea = null;
    const fought = st?.fought ?? new Map<string, FoughtAir>();
    if ((mode === 'never' && !fought.size) || !s.human || !s.nations[s.human]?.atWar.length) return h.endMonth();
    const notes = mode === 'every' ? (st?.stops ?? 0) < MOST : mode === 'big' && !st && s.turn >= nextGreatRaid(s);
    const sea = st?.sea ?? h.seaDesk.fought();
    let back: (() => boolean) | null = null;
    if (notes) { try { back = h.before(); } catch { back = null; } }
    const { out, met } = watched(st?.asked ?? new Set(), fought, !!back);
    if (!back || !met.length) return out;
    // (It stopped at sea first, and the war has gone back already: his raids come after his action there.)
    if ('sea' in out) { const g = h.game(); atSea = { g, turn: g.turn, met, back, sea }; return out; }
    return halt(out, met, back, sea, st);
  }

  const waiting = (id: string): Stop | null => {
    const st = stop, s = h.game();
    return st && st.g === s && st.turn === s.turn && st.open.key === String(id) ? st : null;
  };

  return {
    endMonth,
    seaLeave(key: string, o?: { rest?: boolean }): object | null {
      const at = atSea, s = h.game(), held = at && at.g === s && at.turn === s.turn ? at : null;
      const out = h.seaLeave(key, o);
      if (!held || !out || 'sea' in out) return out;
      atSea = null;
      return halt(out, held.met, held.back, held.sea, null);
    },
    scrambleMode(m: string, o?: { ships?: boolean }) {
      if (m === 'every' || m === 'big' || m === 'never') mode = m;
      ships = o?.ships === true;
      demo.scrambleMode(m);
      return ships ? { mode, ships } : { mode };
    },
    scrambleDemo: demo.scrambleDemo,
    scrambleStart(id: string) {
      if (String(id).startsWith('demo:')) return demo.scrambleStart(id);
      const st = waiting(id);
      if (!st) return null;
      const { key, text, nat, m, target, ids, salt } = st.open;
      const war = loadGame(text);
      if (!war) return null;
      // The end: his result is kept for the month, and its after card is the one the raid has on the war as it stood.
      const settle = (fought?: FoughtAir): unknown => {
        if (!fought || stop !== st) return { ok: false, note: 'Your staff met the raid.' };
        const copy = loadGame(text), fleets = copy ? ids.map((i) => copy.airFleets.find((f) => f.id === i)).filter((f): f is AirFleet => !!f) : [];
        const rep = copy ? fly(copy, nat, m, target, fleets, salt, fought) : null;
        if (!copy || !rep) return { ok: false, note: 'Your staff met the raid.' };
        st.fought.set(key, fought);
        return { ok: true, again: true, note: 'Your fighters have met the raid. The month goes on.', after: afterCard(copy, rep, fought) };
      };
      return openShips(strike(st.open), () => h.airStartOn(war, m, target, ids, nat, 'def', settle));
    },
    scrambleLeave(id: string, o?: { rest?: boolean }): object | null {
      if (String(id).startsWith('demo:')) return demo.scrambleLeave(id, o);
      const st = waiting(id);
      if (!st) return null;
      // (A raid he has fought already this month stands: the month is ended again with it, not laid down without.)
      if (st.fought.size) { if (o?.rest) st.stops = MOST; return endMonth(); }
      const next = o?.rest || mode !== 'every' || st.stops >= MOST ? undefined : st.met.shift();
      if (next) { st.open = next; st.asked.add(next.key); st.stops++; return answer(next.offer); }
      return lay(st);
    },
  };
}
