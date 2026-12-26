// A convoy's night in the 3D game (release 2; Brian, 26 December 2026: "Is there a submarine battles and views of
// submarines underwater attacking as well as deaf charges? I feel like we have totally skipped the submarine aspect and
// I want that added to the game"; and of every side, the same morning: "I want them to all play our smart and logically").
//
// Nothing here decides a night. The wolf pack and convoy field (src/battle/convoy, ruling 241 D2) fights it; this opens
// it on the battle bridge's shared clock, as custom-bridge.ts opens a sea battle of his own, and hands the 3D game what
// its sea scene and its order desk read (src/battle/convoy/desk.ts). Who draws what: the scene, its cameras and the door
// to the battle are the underwater views thread's (Battle/SeaUnder*, ConvoyLooks*); the night's rules, both sides'
// thinking, the orders and the order desk (Battle/ConvoyDesk*) are this file's side.
//
// The calls, on the global object TC (wired in campaign-bridge.ts):
//   TC.convoyOffer()            -> what can be picked for a night of his own: the five set nights, the navies, the seas,
//                                  and how many boats, escorts and merchant ships a night can hold.
//   TC.convoyNightStart(spec)   -> a night of his own, opened: { field, head, look, view }, as TC.customSeaStart answers
//                                  a sea battle. null where it cannot be fought, with TC.convoyWhy() saying why.
//   TC.convoyAhead()            -> a campaign's nights that closing this month will bring and he can fight (campaigns
//                                  with the flag convoyBattle only): { nights: [{ key, title, head, fought? }] }.
//                                  'fought' marks one he fought already this month.
//   TC.convoyMeetingStart(key)  -> one of those, opened the same way. Fought, it is booked when the month closes, in
//                                  the dice's own runs (calibrate.ts), once: it cannot be opened again. Left alone,
//                                  or handed to his staff before anything was fought, the staff's dice settle it as
//                                  ever. (A war saved and opened again before its month closed has lost the night he
//                                  fought: it is offered again.)
//   TC.convoyOrder(c)           -> an order to his pieces or his side's plan, its place given on the scene's field:
//                                  { ok }. What came of it is told on his page (the view's events, 'sea:order').
//                                  (battle-bridge.ts; TC.battleOrder takes the same order the same way.)
//   TC.convoyPace(to?)          -> the night's clock: battle seconds to a real one for each tempo
//                                  ({ quiet, tense, run, scene }); 'to' changes them for this night. (battle-bridge.ts)
//   TC.convoyCount(ms?)         -> the staff's own nights worked for up to 'ms' milliseconds (2 where none is said,
//                                  12 at the most) and nothing of the night moved: { share, done }; null where no
//                                  night is open. For a scene that does not ask battleTick every picture (a view of
//                                  sixty pieces is dear to read): it calls this on the others. (battle-bridge.ts)
//   TC.battleTick(seconds), TC.battleSpeed(speed), TC.battleView(), TC.battleEnd() -> the shared clock's own, as for
//                                  every battle. battleEnd answers { after, counts, level, lines, booked }, and closes
//                                  the night: the clock's calls throw after it.
//                                  One battleTick stands for up to a real second and steps for 5 ms at the most
//                                  (desk.ts, nightTick). The view's 'over' comes once the after card can be made: at
//                                  the night's end and the staff's own nights counted (view.convoy.end says 'count'
//                                  meanwhile, and battleEnd answers null). Keep calling battleTick or convoyCount:
//                                  the count is worked there.
//   { do: 'dice' } as an order  -> the rest of the night handed to his staff (look.desk.hand is its button): taken at
//                                  once, over when the staff's count is whole (view.convoy.end 'hand' meanwhile).
//
// A spec: { role: 'att' (the wolf pack) | 'def' (the escorts), night?: one of the set nights' keys, seed?,
//           boats?, escorts?, ships?, radar?, hedgehog?, groups?, pack?: the boats' navy, guard?: the escorts' navy,
//           sea?, year?, month? (1 to 12), smart?: false for the night as it was before both sides were taught to think }
// A set night named, the other fields change it; none named, they are the whole night (six boats against four escorts
// where he says nothing). Under Units decide nothing is keyed to a year: the year and month only set how long the dark
// lasts and where the moon stands, and each navy's kit is what the spec gives it.

import type { FieldResult, Side } from '../../../src/battle/core/types';
import { NIGHT_UNFOUGHT, nightAfter, nightFought, nightHead, type NightDesk } from '../../../src/battle/convoy/desk';
import { convoyNightsAhead, type ConvoyNightAhead } from '../../../src/battle/convoy/handoff';
import { CONVOY } from '../../../src/battle/convoy/numbers';
import { CONVOY_PRACTICE } from '../../../src/battle/convoy/practice';
import type { ConvoySim } from '../../../src/battle/convoy/sim';
import { plainConvoyTicket, type PlainConvoy } from '../../../src/battle/convoy/ticket';
import type { ConvoyKit, ConvoyTicket } from '../../../src/battle/convoy/types';
import { convoyPlayedHook, type ConvoyPlayed } from '../../../src/campaign/convoyhand';
import { convoyField } from '../../../src/campaign/navy';
import type { Game } from '../../../src/campaign/types';
import nationsData from '../../../data/campaign/nations.json';
import seasData from '../../../data/campaign/seas.json';

const NATIONS = nationsData as unknown as Record<string, { name?: string; adj?: string; color?: string }>;
const SEAS = (seasData as unknown as { zones: { id: string; name: string }[] }).zones;

/** The navies a night of his own can be fought between, and their names where the campaign's book has none. */
const NAVIES: { id: string; name: string; adj: string; color: string }[] = [
  ['GER', 'Germany', 'German', '#59616b'], ['UK', 'United Kingdom', 'British', '#b5574a'], ['USA', 'United States', 'American', '#76703a'],
  ['ITA', 'Italy', 'Italian', '#5f8f63'], ['JAP', 'Japan', 'Japanese', '#c9c2b0'], ['FRA', 'France', 'French', '#4f76b8'], ['SOV', 'Soviet Union', 'Soviet', '#a3483c'],
].map(([id, name, adj, color]) => ({ id, name: NATIONS[id]?.name ?? name, adj: NATIONS[id]?.adj ?? adj, color: NATIONS[id]?.color ?? color }));
const navy = (id: string) => NAVIES.find((n) => n.id === id);

/** The set nights' keys, in the practice page's order (practice.ts). */
const NIGHT_KEYS = ['first-pack', 'radar', 'winter', 'trained', 'hunted'];
/** The seas a night of his own is fought in: open water a convoy crosses. */
const NIGHT_SEAS = ['natl', 'wapp', 'biscay', 'norw', 'barents', 'wmed', 'central'];
/** How many a night holds: boats (one a piece), escorts (one a piece), merchant ships. */
const LIMITS = { boats: [1, 20], escorts: [1, 16], ships: [10, CONVOY.convoy.most] } as const;

export interface ConvoyNightSpec {
  role: Side;
  night?: string; seed?: number;
  boats?: number; escorts?: number; ships?: number;
  radar?: boolean; hedgehog?: boolean; groups?: boolean;
  pack?: string; guard?: string;
  sea?: string; year?: number; month?: number;
  smart?: boolean;
}

let lastWhy = '';
/** Why the last night could not be opened. */
export const convoyWhy = (): string => lastWhy;

/** What can be picked for a night of his own. Static. */
export function convoyOffer() {
  return {
    nights: CONVOY_PRACTICE.map((p, i) => {
      const k = p.kit[p.escorts[0].nat];
      return { key: NIGHT_KEYS[i], title: p.title, about: p.about, boats: p.boats.reduce((s, b) => s + b.n, 0), escorts: p.escorts.reduce((s, e) => s + e.n, 0), radar: k.radar, hedgehog: k.hedgehog, groups: k.groups, sea: p.sea, year: p.year, month: p.month };
    }),
    roles: [
      { key: 'att', label: 'THE WOLF PACK', about: 'You command the submarines: find the convoy, get past its escorts and sink its ships.' },
      { key: 'def', label: 'THE ESCORTS', about: 'You command the convoy\'s escorts: keep the submarines off it, hunt them and bring the ships through.' },
    ],
    navies: NAVIES.map(({ id, name, adj }) => ({ id, name, adj })),
    seas: NIGHT_SEAS.map((id) => ({ key: id, name: SEAS.find((z) => z.id === id)?.name ?? id })),
    kit: [
      { key: 'radar', label: 'RADAR', about: 'The escorts find a boat on the surface in the dark, from beyond any lookout\'s sight.' },
      { key: 'hedgehog', label: 'AHEAD-THROWERS', about: 'The escorts fire their charges ahead, while sonar still holds the boat.' },
      { key: 'groups', label: 'TRAINED TO HUNT IN PAIRS', about: 'Two escorts work one boat: one holds her on sonar while the other attacks.' },
    ],
    limits: LIMITS,
  };
}

const whole = (v: unknown, lo: number, hi: number, or: number): number => { const n = Math.floor(Number(v)); return Number.isFinite(n) ? Math.max(lo, Math.min(hi, n)) : or; };

/**
 * A night of his own as the field takes it: its ticket, or null with convoyWhy. Each side one fleet, the boats' navy
 * with its own staff habits (convoy.json doctrine) and no anti-submarine kit, the escorts' with the kit the spec gives.
 */
export function convoyNightTicket(spec: ConvoyNightSpec): ConvoyTicket | null {
  lastWhy = '';
  if (!spec || (spec.role !== 'att' && spec.role !== 'def')) { lastWhy = 'Pick a side: the wolf pack or the escorts.'; return null; }
  const at = spec.night === undefined ? -1 : NIGHT_KEYS.indexOf(String(spec.night));
  if (spec.night !== undefined && at < 0) { lastWhy = 'There is no such night.'; return null; }
  const base = at >= 0 ? CONVOY_PRACTICE[at] : null;
  const pack = spec.pack ?? base?.boats[0].nat ?? 'GER', guard = spec.guard ?? base?.escorts[0].nat ?? 'UK';
  if (!navy(pack) || !navy(guard)) { lastWhy = 'That navy cannot fight a convoy\'s night.'; return null; }
  if (pack === guard) { lastWhy = 'The pack and the escorts must be of two navies.'; return null; }
  const sea = spec.sea ?? base?.sea ?? 'natl';
  if (!SEAS.some((z) => z.id === sea)) { lastWhy = 'There is no such sea.'; return null; }
  const was = base ? base.kit[base.escorts[0].nat] : { asdic: true, radar: false, hedgehog: false, groups: false };
  const kit: ConvoyKit = { asdic: true, radar: spec.radar ?? was.radar, hedgehog: spec.hedgehog ?? was.hedgehog, groups: spec.groups ?? was.groups };
  const boats = whole(spec.boats, LIMITS.boats[0], LIMITS.boats[1], base ? base.boats.reduce((s, b) => s + b.n, 0) : 6);
  const escorts = whole(spec.escorts, LIMITS.escorts[0], LIMITS.escorts[1], base ? base.escorts.reduce((s, e) => s + e.n, 0) : 4);
  const p: PlainConvoy = {
    title: base && spec.boats === undefined && spec.escorts === undefined ? base.title : 'A convoy night of your own',
    sea, year: whole(spec.year, 1939, 1945, base?.year ?? 1941), month: whole(spec.month, 1, 12, base?.month ?? 10),
    ...(spec.ships !== undefined ? { ships: whole(spec.ships, LIMITS.ships[0], LIMITS.ships[1], 44) } : {}),
    boats: [{ name: 'Pack', nat: pack, n: boats }], escorts: [{ name: 'Escort group', nat: guard, n: escorts }],
    kit: { [guard]: kit, [pack]: { asdic: true, radar: false, hedgehog: false, groups: false } },
  };
  const t = plainConvoyTicket(p, (spec.seed ?? 1941) >>> 0, spec.role);
  const named = (s: Side, id: string) => ({ ...t[s], adj: navy(id)!.adj, color: navy(id)!.color });
  return { ...t, date: 'A night of your own', att: named('att', pack), def: named('def', guard), place: { ...t.place, ...(spec.smart === false ? {} : { smart: true as const }) } };
}

export interface ConvoyHooks {
  game: () => Game | null;
  /** The battle bridge's side (battle-bridge.ts convoyStartOn): the night opened on the shared clock. */
  startOn: (ticket: ConvoyTicket, o: { inCampaign?: boolean; open?: boolean }, settle: (sim: ConvoySim, night: NightDesk, me: Side) => object) => unknown;
}

/** A campaign's night with both sides taught to think (the 3D game's nights are; the rules' own dice are not asked). */
const smartOn = (t: ConvoyTicket): ConvoyTicket => ({ ...t, place: { ...t.place, smart: true as const } });

/** What battleEnd answers of a night beside its after card. */
const booked = (sim: ConvoySim, r: FieldResult) => ({ R: r.R, level: r.level, lines: r.lines, counts: sim.counts });

export function convoyCalls(h: ConvoyHooks) {
  // A campaign's nights as the last look-ahead found them, and what he fought of them, kept by the war they are of
  // (a load or a new campaign is another game, and starts with none).
  let ahead: ConvoyNightAhead[] = [], aheadOf: Game | null = null;
  const played = new WeakMap<Game, ConvoyPlayed>();
  // The seam's answer for the month's real close: the nights he fought in the war that is open, each booked once.
  const hook = (m: Parameters<NonNullable<typeof convoyField.fought>>[0]) => {
    const g = h.game(), p = g ? played.get(g) : undefined;
    return p && p.size ? convoyPlayedHook(p)(m) : undefined;
  };
  return {
    convoyOffer,
    convoyWhy,
    convoyNightStart(spec: ConvoyNightSpec) {
      const ticket = convoyNightTicket(spec);
      return ticket ? h.startOn(ticket, { open: true }, (sim, night, me) => ({ ...booked(sim, sim.over!), booked: false, after: nightAfter(sim, me, night.staff.finish(), false) })) : null;
    },
    convoyAhead() {
      const g = h.game();
      ahead = g ? convoyNightsAhead(g) : [];
      aheadOf = g;
      const done = g ? played.get(g) : undefined;
      // (a night he fought already this month stands in the list, marked: it is booked as the month closes, once)
      return { nights: ahead.map((a) => ({ key: a.key, title: a.ticket.title, head: nightHead(smartOn(a.ticket), a.ticket.att.human ? 'att' : 'def'), ...(done?.has(a.key) ? { fought: true as const } : {}) })) };
    },
    convoyMeetingStart(key: string, o?: { smart?: boolean }) {
      lastWhy = '';
      const g = h.game(), a = g && g === aheadOf ? ahead.find((x) => x.key === String(key)) : undefined;
      if (!g || !a) { lastWhy = 'That night is not one this month brings.'; return null; }
      if (played.get(g)?.has(a.key)) { lastWhy = 'You fought that night already: its result is booked when the month closes.'; return null; }
      const ticket: ConvoyTicket = o?.smart === false ? a.ticket : smartOn(a.ticket);
      return h.startOn(ticket, { inCampaign: true }, (sim, night, me) => {
        const fought = nightFought(night, sim);
        // (another war opened meanwhile is left alone; a night handed to the staff before anything was fought is the dice's)
        if (fought && h.game() === g) {
          let p = played.get(g);
          if (!p) played.set(g, (p = new Map()));
          p.set(a.key, { meeting: a.meeting, fought });
          if (!convoyField.fought) convoyField.fought = hook;
        }
        const after = nightAfter(sim, me, night.staff.finish(), true);
        return { key: a.key, ...booked(sim, sim.over!), booked: !!fought, after: fought ? after : { ...after, staff: NIGHT_UNFOUGHT } };
      });
    },
  };
}
