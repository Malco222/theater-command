// The convoy night as the 3D game plays it live (release 2; Brian, 26 December 2026: "Is there a submarine battles and
// views of submarines underwater attacking as well as deaf charges? ... I want that added to the game", and of every
// side: "I want them to all play our smart and logically").
//
// Nothing here decides anything: the night is ConvoySim's. This is what stands between it and the 3D game's screens,
// as src/battle/sea/desk.ts stands between a fleet action and its admiral's desk:
//   - the field as the sea scene reads it, in the very names a recorded night has (tools/sea-record/convoy-record.ts),
//     so a live night and a recording are dressed alike;
//   - each view in the recording's shape, with 'convoy' beside it: all the order desk shows that is not a piece (the
//     standing plan and its buttons, each of his pieces in a sentence, the score, the hours of dark left, the pace);
//   - the night's own clock. A night is nine to eighteen hours and most of it is waiting, so the hours pass in seconds
//     and the clock drops to real time for what he would watch (ConvoySim.tempo);
//   - the staff's own nights for the same card (calibrate.ts), fought a little each picture while his night runs,
//     for the after card's comparison, a hand-over to the staff, and what a campaign books;
//   - the after card.
//
// Places: a recording's pieces stand on a field of 30 km with the convoy at its middle as it opens, moved there and
// never scaled. A live night's are moved by the same constant (field.window.shift), and orders come back in the same
// places (nightOrder). The convoy steams on at seven knots all night: 'convoy.at' says where its middle is now, for
// the camera and the sea to keep with it; nothing is held to the field's edges.

import { CONVOY_BATTLE } from '../../campaign/navy';
import { DT, type Command, type FieldEvent, type FieldResult, type Side, type Zone } from '../core/types';
import { seaLoop } from '../sea/cues';
import { campaignWords, andOf, nof } from '../ui/convoy-words';
import { StaffRun, foughtOf, ranksOf, restFrom, type StaffNights } from './calibrate';
import { CONVOY } from './numbers';
import { ConvoySim, DEPTH_WORDS, PACK_WORDS, SCREEN_WORDS, capital, countWords, mix } from './sim';
import type { ConvoyCommand, ConvoyOverExtra, ConvoyPlanView, ConvoyTempo, ConvoyTicket, ConvoyUnit, ConvoyView } from './types';
import type { ConvoyFought } from '../../campaign/navy';

const B = CONVOY.boat, E = CONVOY.escort;

/** The field a night is laid on for the scene: a recording's own (convoy-record.ts FIELD). */
export const NIGHT_FIELD = { size: 30000, edge: 5000 };

/**
 * How fast the night runs for each tempo, battle seconds to a real one at the speed ×1 (judgment, M; measured over the
 * five practice nights on both sides, 60 nights: a night plays in 15 to 31 minutes, 10 to 22 of them watching). The
 * speed buttons multiply it. 'scene' is real time: what Brian asked to see.
 */
export const PACE: Record<ConvoyTempo, number> = { quiet: 600, tense: 90, run: 8, scene: 1 };

/** The staff's own nights a live night is ranked among (handoff.ts convoyNight's own count), and the fewest a great night keeps. */
export const STAFF_NIGHTS = 30, STAFF_LEAST = 12;
/**
 * Battle ticks of the staff's nights worked at a time, and the real milliseconds a picture may give them: while his
 * night runs, while it is paused, and once it is handed over or at dawn, when nothing else is owed the time.
 *
 * Why so little at a time: the 3D game reads the rules without a compiler for hot code (RulesHost.cpp), where a tick
 * of a great campaign night (20 boats, 45 escorts) costs about a third of a millisecond and thirty such nights two
 * minutes and more (measured the same way in the cloud, 26 December 2026). Fought all at once at a night's end they
 * would hold the picture still that long; fought beside his night they are done before he is.
 */
const STAFF_CHUNK = 2, STAFF_MS = 2, STAFF_MS_STILL = 8, STAFF_MS_OVER = 12;
/** The staff's nights' whole work a night may ask of the game, in those milliseconds (judgment; M). */
const STAFF_WORK = 60000;

/**
 * How many nights the staff fights of this ticket: thirty, fewer for the greatest nights (never under twelve), so
 * that the count is done before his night is. By the ticket alone: the same night always has the same count.
 */
export function staffCount(t: ConvoyTicket): number {
  const n = (s: Side): number => t.place.fleets.filter((f) => f.side === s).reduce((k, f) => k + f.n, 0);
  const tick = 0.03 + 0.00027 * n('att') * (n('def') + 10); // (ms a battle tick, fitted to four sizes of night)
  const night = ((t.place.light.hours * 3600) / CONVOY.tick) * tick;
  return Math.max(STAFF_LEAST, Math.min(STAFF_NIGHTS, Math.floor(STAFF_WORK / Math.max(1, night))));
}
/** The most sim steps one call works (a stall never runs the night away). */
const MOST_STEPS = 600;
/**
 * The most real time one call spends stepping the night, in milliseconds (judgment; M), and the most real time a call
 * is taken to stand for. Without a compiler for hot code a great night's step costs a third of a millisecond, and the
 * quiet hours at four times the clock ask for 800 steps a second: worked through whatever they cost, a call would
 * hold the picture for a frame and more. Past the budget the rest of that call's clock is dropped, so the greatest
 * nights' quiet hours pass a little slower than the clock says and the picture stays smooth; the action, a step every
 * three seconds, never comes near it. The scene may call ten times a second or once (the sea scene of 26 December
 * calls less often during the action): up to a second is taken as it is.
 */
const STEP_MS = 5, MOST_REAL = 1;

const r1 = (x: number): number => Math.round(x * 10) / 10;
const r3 = (x: number): number => Math.round(x * 1000) / 1000;
const live = (u: ConvoyUnit): boolean => u.state !== 'gone' && u.state !== 'withdrawn';

// ---- A live night's own state ---------------------------------------------------------------------------------------

/** What a live night keeps beside its field: where the scene's field lies, its clock, and the staff's nights. */
export interface NightDesk {
  /** The constant that moves the night's places onto the scene's field (the convoy at its middle as it opens). */
  shift: { x: number; y: number };
  /** Real seconds owed to the field, carried between pictures. */
  owed: number;
  /** The tempo the clock last read, and the battle second it read it at. */
  tempo: ConvoyTempo;
  at: number;
  rates: Record<ConvoyTempo, number>;
  /** The staff's own nights for the card, fought as his night runs. */
  staff: StaffRun;
  /** A night of a campaign (it books), or one of his own (it books nothing). */
  inCampaign: boolean;
  /** A night whose two sides he laid himself: nothing of the other side's kit is hidden from him. */
  open: boolean;
  /** He handed the rest of the night to his staff, whose own nights are still being counted: taken over once they are. */
  hand: boolean;
}

export function nightOpen(sim: ConvoySim, o: { inCampaign?: boolean; open?: boolean; nights?: number } = {}): NightDesk {
  const c = sim.centre;
  const n: NightDesk = {
    shift: { x: Math.round(c.x - NIGHT_FIELD.size / 2), y: Math.round(c.y - NIGHT_FIELD.size / 2) },
    owed: 0, tempo: 'quiet', at: -1, rates: { ...PACE }, staff: new StaffRun(sim.ticket, o.nights ?? staffCount(sim.ticket)), inCampaign: !!o.inCampaign, open: !!o.open, hand: false,
  };
  // (handed to the staff, the rest of the night is settled on the staff's own nights: whatever of them is still to
  // fight is fought then, at once)
  sim.rest = (sec) => restFrom(n.staff.finish(), sim.limit)(sec);
  return n;
}

/**
 * A picture's worth of the night: 'real' seconds at the speed the buttons set (0 paused), at the pace the night's tempo
 * gives. A slower tempo met inside the picture takes hold at the next battle tick. The staff's own nights get their
 * few ticks too, paused or not.
 */
export function nightTick(n: NightDesk, sim: ConvoySim, me: Side, speed: number, real: number): void {
  const still = !!sim.over || n.hand || !(speed > 0);
  if (!n.staff.done) {
    const t0 = Date.now(), most = sim.over || n.hand ? STAFF_MS_OVER : still ? STAFF_MS_STILL : STAFF_MS;
    do { n.staff.work(STAFF_CHUNK); } while (!n.staff.done && Date.now() - t0 < most);
  }
  // (handed over: the night stands still until the staff's count is whole, and is theirs from that picture on)
  if (n.hand) { if (n.staff.done && !sim.over) { n.hand = false; sim.command({ do: 'dice' }, me); } return; }
  if (still) return;
  n.owed += Math.min(MOST_REAL, Math.max(0, real)) * speed;
  const t1 = Date.now();
  let steps = 0, late = false;
  while (!sim.over && steps < MOST_STEPS && !late) {
    if (sim.worked !== n.at) { n.tempo = sim.tempo(me); n.at = sim.worked; }
    const cost = DT / n.rates[n.tempo];
    if (n.owed < cost) break;
    sim.step();
    n.owed -= cost;
    steps++;
    late = steps % 8 === 0 && Date.now() - t1 >= STEP_MS;
  }
  if (steps >= MOST_STEPS || late) n.owed = 0;
}

/**
 * The staff's own nights worked for up to 'ms' milliseconds and nothing else: no clock moves and no view is made
 * (TC.convoyCount). For a scene that asks for the night's view less often than it draws, so that the count is still
 * whole by dawn. { share, done }: how much of the count is done, 0 to 1, and whether it is whole.
 */
export function nightCount(n: NightDesk, ms?: number): { share: number; done: boolean } {
  const most = Math.min(STAFF_MS_OVER, Math.max(0, Number.isFinite(Number(ms)) ? Number(ms) : STAFF_MS));
  if (!n.staff.done && most > 0) {
    const t0 = Date.now();
    do { n.staff.work(STAFF_CHUNK); } while (!n.staff.done && Date.now() - t0 < most);
  }
  return { share: r3(n.staff.share), done: n.staff.done };
}

/** The pace changed by the table (the scene's own camera, or a test): each tempo's battle seconds to a real one. */
export function nightPace(n: NightDesk, to?: Partial<Record<ConvoyTempo, number>>): Record<ConvoyTempo, number> {
  if (to) for (const k of ['quiet', 'tense', 'run', 'scene'] as const) { const v = Number(to[k]); if (Number.isFinite(v) && v > 0) n.rates[k] = Math.min(3600, Math.max(0.25, v)); }
  return { ...n.rates };
}

/**
 * An order as the open night takes it: true where it was taken. The rest of the night handed to his staff ('dice')
 * waits for the staff's own nights where they are not all counted yet (nightTick), so no order holds a picture still.
 */
export function nightCommand(n: NightDesk, sim: ConvoySim, me: Side, c: Command | ConvoyCommand): boolean {
  if (sim.over || n.hand) return false;
  if ((c as { do?: unknown }).do === 'dice' && !n.staff.done) { n.hand = true; return true; }
  return sim.command(nightOrder(n, c) as ConvoyCommand, me);
}

/** Whether the night is over for the table: at its end, and the staff's own nights counted (its card needs them). */
export const nightOver = (n: NightDesk, sim: ConvoySim): boolean => !!sim.over && n.staff.done;

/** An order given on the scene's field, as the night takes it: its place moved back. Every other order as it comes. */
export function nightOrder(n: NightDesk, c: Command | ConvoyCommand): Command | ConvoyCommand {
  const p = c as { x?: unknown; y?: unknown };
  return typeof p.x === 'number' && typeof p.y === 'number' ? ({ ...c, x: p.x + n.shift.x, y: p.y + n.shift.y } as Command | ConvoyCommand) : c;
}

// ---- The field and the head -----------------------------------------------------------------------------------------

/** The buttons of the standing plan as the desk lays them: each row, its choices, and each choice's own sentence. */
export const PLAN_ROWS = {
  att: [
    { key: 'pack', title: 'HOW THE PACK GOES IN', options: [
      { key: 'will', label: 'ATTACK AT WILL', tip: PACK_WORDS.will },
      { key: 'together', label: 'GATHER AND STRIKE TOGETHER', tip: PACK_WORDS.together },
      { key: 'hold', label: 'HOLD OFF', tip: PACK_WORDS.hold },
    ] },
    { key: 'depth', title: 'AT WHAT DEPTH', options: [
      { key: 'captain', label: 'CAPTAINS CHOOSE', tip: DEPTH_WORDS.captain },
      { key: 'surface', label: 'ON THE SURFACE', tip: DEPTH_WORDS.surface },
      { key: 'under', label: 'SUBMERGED', tip: DEPTH_WORDS.under },
    ] },
  ],
  def: [
    { key: 'screen', title: 'HOW THE ESCORTS HUNT', options: [
      { key: 'close', label: 'STAY CLOSE', tip: SCREEN_WORDS.close },
      { key: 'balanced', label: 'BALANCED', tip: SCREEN_WORDS.balanced },
      { key: 'hard', label: 'HUNT TO THE KILL', tip: SCREEN_WORDS.hard },
    ] },
  ],
} as const;

/** The plan's two own buttons. */
export const PLAN_GO = { key: 'go', label: 'SEND THEM IN NOW', tip: 'Every boat waiting off the convoy goes in at once.' } as const;
export const PLAN_STAFF = { key: 'staff', label: 'LET THE STAFF PLAN', tip: 'Your staff picks the plan again, and changes it as the night does.' } as const;
/** The whole rest of the night handed over: the one button that ends his part in it. */
export const NIGHT_HAND = { key: 'hand', label: 'LET THE STAFF FINISH THE NIGHT', tip: 'Your staff fights the rest of the night for you. What you fought so far counts, and the night is over for you.', cmd: { do: 'dice' } } as const;

/**
 * The orders one piece takes, as the desk lays them. 'needs': what he points at after the button (a ship of the
 * convoy, a boat or where one was last seen, a wreck, a spot on the sea); 'may': he may point at one, or give it bare.
 * 'cmd' is the order as TC.convoyOrder takes it, with the pieces and what he pointed at put in ('units', 'target', 'x', 'y').
 */
export const PIECE_ORDERS = {
  ss: [
    { key: 'attack', label: 'ATTACK ON THE SURFACE', tip: 'She closes on the surface, fast and aiming well, and fires. Point at a ship to name her target.', may: 'ship', cmd: { do: 'convoy:attack', under: false } },
    { key: 'under', label: 'ATTACK SUBMERGED', tip: 'She closes at periscope depth, slow and hard to find, and fires. Point at a ship to name her target.', may: 'ship', cmd: { do: 'convoy:attack', under: true } },
    { key: 'dive', label: 'DIVE', tip: 'To periscope depth. She takes no part in the attack until your next order.', cmd: { do: 'convoy:dive' } },
    { key: 'deep', label: 'GO DEEP', tip: 'Deep and quiet, where depth charges find her least. She takes no part in the attack until your next order.', cmd: { do: 'convoy:dive', deep: true } },
    { key: 'surface', label: 'SURFACE', tip: 'She comes up, after one look round at periscope depth.', cmd: { do: 'convoy:surface' } },
    { key: 'evade', label: 'SLIP AWAY', tip: 'She turns away from the escorts and creeps off.', cmd: { do: 'convoy:evade' } },
    { key: 'gun', label: 'DECK GUN', tip: 'On the surface, her gun on the ship you point at.', needs: 'ship', cmd: { do: 'convoy:gun' } },
    { key: 'leave', label: 'GO HOME', tip: 'She leaves the night and does not come back.', cmd: { do: 'convoy:leave' } },
    { key: 'free', label: 'HER CAPTAIN\'S OWN', tip: 'Her captain fights her again, by the pack\'s plan.', cmd: { do: 'convoy:free' } },
  ],
  dd: [
    { key: 'hunt', label: 'HUNT', tip: 'Point at a boat, or at where one was last seen: the escort leaves the screen for her.', needs: 'boat', cmd: { do: 'convoy:hunt' } },
    { key: 'screen', label: 'BACK TO STATION', tip: 'It lets go of what it hunts and goes back to its place round the convoy.', cmd: { do: 'convoy:screen' } },
    { key: 'rescue', label: 'PICK UP SURVIVORS', tip: 'Point at a ship that has gone down.', needs: 'wreck', cmd: { do: 'convoy:rescue' } },
    { key: 'starshell', label: 'STAR SHELL', tip: 'Point at the sea: for a minute the spot is lit, and a surfaced boat there is seen.', needs: 'spot', cmd: { do: 'convoy:starshell' } },
    { key: 'move', label: 'SEARCH THERE', tip: 'Point at the sea: the escort steams there and searches.', needs: 'spot', cmd: { do: 'move' } },
    { key: 'free', label: 'BY THE PLAN', tip: 'It hunts by the screen\'s plan again.', cmd: { do: 'convoy:free' } },
  ],
} as const;

const hoursOf = (sec: number): string => {
  const m = Math.max(0, Math.round(sec / 60)), h = Math.floor(m / 60), r = m % 60;
  return h === 0 ? nof(r, 'minute', 'minutes') : `${nof(h, 'hour', 'hours')}${r ? ` and ${nof(r, 'minute', 'minutes')}` : ''}`;
};

/** A side's kit in words: what its escorts hunt with. */
function kitWords(t: ConvoyTicket): string {
  const k = t.place.kit[t.def.nat] ?? { asdic: true, radar: false, hedgehog: false, groups: false };
  const has = [k.asdic ? 'sonar' : '', k.radar ? 'radar that finds a boat on the surface in the dark' : '', k.hedgehog ? 'ahead-throwing mortars' : '', k.groups ? 'training to hunt in pairs' : ''].filter(Boolean);
  return has.length ? `The escorts have ${andOf(has)}.` : 'The escorts have no sonar: they hunt by eye alone.';
}

/** How dark the night is, in words a lookout would use. */
function lightWords(t: ConvoyTicket): string {
  const L = t.place.light, m = Math.round(L.vis / 100) * 100;
  const moon = L.moon.up <= 0 ? 'No moon' : L.moon.lit >= 0.75 ? 'A bright moon' : L.moon.lit >= 0.35 ? 'A half moon' : 'A thin moon';
  return `${moon}: a boat on the surface is seen at about ${m.toLocaleString('en-US')} metres. ${capital(hoursOf(L.hours * 3600))} of dark.`;
}

/** What stands over the night as it opens: its title, the two sides, and three plain sentences. */
export function nightHead(t: ConvoyTicket, me: Side, n?: Pick<NightDesk, 'open'>) {
  const boats = t.place.fleets.filter((f) => f.side === 'att').reduce((s, f) => s + Math.min(20, f.n), 0);
  const escorts = t.place.fleets.filter((f) => f.side === 'def').reduce((s, f) => s + f.n, 0);
  const side = (s: Side) => ({ nat: t[s].nat, adj: t[s].adj, human: s === me, fleets: t.place.fleets.filter((f) => f.side === s).map((f) => f.name) });
  // (a guard of more than sixteen fights as sixteen pieces, several escorts to a piece, sim.ts: the head says so, since
  // the numbers on the screen are the ships that came and the pieces on the sea are fewer)
  const groups = escorts > 16 ? ` The escorts sail in ${countWords(16)} groups${me === 'def' ? ', and a group takes your orders as one' : ''}.` : '';
  const lines = [
    `${capital(nof(boats, 'boat', 'boats'))} against ${nof(escorts, 'escort', 'escorts')} and ${nof(t.place.ships, 'merchant ship', 'merchant ships')}.${groups}`,
    lightWords(t),
    // (the pack is not told the escorts' kit on a campaign's night: it learns of radar by being found, sim.ts hold)
    ...(me === 'def' || n?.open ? [kitWords(t)] : []),
    me === 'att' ? 'You command the wolf pack: sink the convoy\'s ships and bring your boats home.' : 'You command the escorts: bring the convoy through the night, and sink the boats that come for it.',
  ];
  return { title: t.title, date: t.date, zoneName: t.place.seaName, role: me, smart: !!t.place.smart, lines, att: { ...side('att'), boats }, def: { ...side('def'), escorts, ships: t.place.ships } };
}

/**
 * The whole field as the 3D scene reads it: a recorded night's own head (convoy-record.ts 'field'), its window the
 * whole night, 'live' beside it; and what the order desk lays once (the plan's rows, each piece's orders, the pace).
 */
export function nightField(t: ConvoyTicket, sim: ConvoySim, n: NightDesk, me: Side, P?: { latLon?: [number, number] }) {
  const sideOut = (side: Side) => ({ nat: t[side].nat, adj: t[side].adj, human: side === me, fleets: t.place.fleets.filter((f) => f.side === side).map((f) => ({ id: f.id, name: f.name, n: f.n })) });
  const L = t.place.light, c = sim.centre;
  return {
    size: NIGHT_FIELD.size, edge: NIGHT_FIELD.edge, zoneName: t.place.seaName, title: t.title, date: t.date, when: t.place.when, lat: P?.latLon?.[0] ?? t.place.lat, lon: P?.latLon?.[1] ?? t.place.lon,
    att: sideOut('att'), def: sideOut('def'),
    classes: {
      dd: { len: E.len, beam: E.beam, speed: E.top, turn: 0.12, reach: E.gun },
      ss: { len: B.len, beam: B.beam, speed: B.surfaced, turn: 0.1, reach: CONVOY.surface.gunAt },
      mv: { len: 135, beam: 17.5, speed: CONVOY.convoy.speed, turn: 0.05, reach: 0 },
    },
    torp: { travel: Math.round(B.fireAt / CONVOY.torpedo.speed), radius: CONVOY.torpedo.column },
    light: { sun: L.sun, moon: L.moon, vis: L.vis },
    night: { hours: L.hours, day: L.day },
    subs: { scope: B.scope, deep: B.deep, crush: B.crush, dived: B.dived },
    dc: { sink: 3, lethal: 6.4 },
    kit: t.place.kit,
    wind: { from: r3(mix(t.seed ^ 0x51ed) * 2 * Math.PI), speed: r1(4 + 9 * mix(t.seed ^ 0x2c1b)) },
    window: { from: 0, to: sim.limit, night: sim.limit, shift: { ...n.shift }, live: true as const },
    // The convoy's own shape and way (it steams north, the field's +y): for the camera and the sea to keep with it.
    convoy: { halfW: c.halfW, halfL: c.halfL, speed: c.speed, course: 0, columnGap: CONVOY.convoy.columnGap, shipGap: CONVOY.convoy.shipGap, station: E.station },
    step: CONVOY.tick,
    ...(t.place.smart ? { smart: true as const } : {}),
    desk: { pace: { ...n.rates }, plan: t.place.smart ? PLAN_ROWS[me] : [], go: PLAN_GO, staff: PLAN_STAFF, hand: NIGHT_HAND, orders: me === 'att' ? PIECE_ORDERS.ss : PIECE_ORDERS.dd },
  };
}

// ---- Each view ------------------------------------------------------------------------------------------------------

const DIVE_WORDS = { surfaced: 'on the surface', periscope: 'at periscope depth', deep: 'deep' } as const;

/** One of his boats in a sentence: where she is, what she has left, what she is about, and by whose word. */
function boatLine(u: ConvoyUnit, more: { load?: number; reloadIn?: number } | undefined): string {
  const x = u.extra as ConvoyUnit['extra'] & { doing?: string; order?: string; upAt?: number; doomed?: boolean };
  if (u.state === 'gone') return 'Lost.';
  if (x.doing === 'left') return 'Gone home.';
  if (x.doing === 'out') return 'Not yet come up with the convoy.';
  const depth = DIVE_WORDS[x.dive ?? 'surfaced'];
  const tubes = x.tubes ?? 0, load = more?.load ?? 0;
  const fish = tubes + load === 0 ? 'no torpedoes left' : tubes === 0 ? `reloading, ${Math.max(1, Math.ceil((more?.reloadIn ?? 0) / 60))} min` : `${nof(tubes, 'torpedo', 'torpedoes')} ready${load ? `, ${countWords(load)} below` : ''}`;
  const about = x.doing === 'up' || x.doing === 'gun' ? (x.doomed ? 'forced up and sinking' : x.doing === 'gun' ? 'forced up, fighting her gun' : 'forced up, under repair')
    : x.doing === 'close' ? (x.wait ? 'waiting for the pack' : x.join ? 'joining the pack' : 'going in')
      : x.doing === 'away' ? (tubes === 0 && load > 0 ? 'drawing off to reload' : 'drawing off')
        : x.doing === 'evade' ? 'slipping away' : x.doing === 'deep' ? 'keeping quiet' : '';
  const held = x.heardNames?.length ? `held by ${andOf(x.heardNames)}` : '';
  const whose = x.order ? 'your order' : 'her captain\'s own';
  return capital([depth, fish, about, held, whose].filter(Boolean).join(' · ')) + '.';
}

/** One of his escorts in a sentence. */
function escortLine(u: ConvoyUnit, name: (id: number) => string, more: { shellIn?: number; stayFor?: number } | undefined): string {
  const x = u.extra as ConvoyUnit['extra'] & { doing?: string; order?: string; prey?: number; chase?: number };
  if (u.state === 'gone') return 'Lost.';
  const on = x.echo ? x.echo.on : x.prey ?? x.chase ?? -1, her = on >= 0 ? name(on) : 'a boat';
  const by = x.echo ? { asdic: 'sonar contact', radar: 'radar contact', sight: 'in sight' }[x.echo.kind] : '';
  const about = x.doing === 'screen' ? 'on its station' : x.doing === 'back' ? 'going back to its station'
    : x.doing === 'run' ? (x.echo ? `running in on ${her}` : `running to where ${her} was last seen`)
      : x.doing === 'search' ? `searching for ${her}` : x.doing === 'attack' ? `attacking ${her}` : x.doing === 'open' ? `firing on ${her}`
        : x.doing === 'rescue' ? 'picking up survivors' : x.doing === 'move' ? 'steaming to the spot you gave' : '';
  const stays = more?.stayFor ? `keeps station ${Math.max(1, Math.ceil(more.stayFor / 60))} min more` : '';
  const whose = x.order ? 'your order' : '';
  // (in a guard of more than sixteen a piece stands for several escorts: its sentence says how many are left of it, so
  // that "Escort 4" is not read as one ship under a head that counts 45)
  const group = (x.ships0 ?? 1) > 1 ? (x.ships > 1 ? `a group of ${countWords(x.ships)} escorts` : 'the last escort of its group') : '';
  return capital([group, about, by, stays, whose].filter(Boolean).join(' · ')) + '.';
}

/** A piece in two words for a small card, and the card's tone: 'calm', 'busy' (on its way to a fight), 'alarm' (in one, or hunted) or 'out'. */
function pieceBrief(u: ConvoyUnit): { brief: string; tone: 'calm' | 'busy' | 'alarm' | 'out' } {
  const x = u.extra as ConvoyUnit['extra'] & { doing?: string; doomed?: boolean };
  if (u.state === 'gone') return { brief: 'Lost', tone: 'out' };
  if (u.kind === 'ss') {
    if (x.doing === 'left') return { brief: 'Gone home', tone: 'out' };
    if (x.doing === 'out') return { brief: 'On her way', tone: 'out' };
    if (x.doing === 'up' || x.doing === 'gun') return { brief: x.doomed ? 'Sinking' : 'Forced up', tone: 'alarm' };
    if (x.heardNames?.length) return { brief: 'Hunted', tone: 'alarm' };
    if (x.doing === 'close') return x.wait ? { brief: 'Waiting', tone: 'calm' } : x.join ? { brief: 'Joining', tone: 'calm' } : { brief: 'Going in', tone: 'busy' };
    if (x.doing === 'away') return { brief: (x.tubes ?? 0) === 0 ? 'Reloading' : 'Drawing off', tone: 'calm' };
    return { brief: x.doing === 'evade' ? 'Slipping away' : x.doing === 'deep' ? 'Keeping quiet' : capital(DIVE_WORDS[x.dive ?? 'surfaced']), tone: 'calm' };
  }
  const brief: Record<string, [string, 'calm' | 'busy' | 'alarm']> = {
    screen: ['On station', 'calm'], back: ['Going back', 'calm'], run: ['Running in', 'busy'], search: ['Searching', 'busy'], attack: ['Attacking', 'alarm'],
    open: ['Firing', 'alarm'], rescue: ['Rescue', 'busy'], move: ['Steaming', 'busy'],
  };
  const b = brief[x.doing ?? ''] ?? ['On station', 'calm'];
  return { brief: b[0], tone: b[1] };
}

/** The plan's own sentence under its buttons: what stands, who set it, and what waits on it. */
function planNote(p: ConvoyPlanView, me: Side): string {
  const who = p.by === 'staff' ? 'Your staff\'s plan' : 'Your plan';
  if (me === 'att') {
    const bits: string[] = [PACK_WORDS[p.pack ?? 'will'], DEPTH_WORDS[p.depth ?? 'captain']];
    if (p.radar) bits.push('The pack knows that the escorts have radar.');
    if (p.waiting) bits.push(`${capital(nof(p.waiting, 'boat waits', 'boats wait'))} to go in.`);
    if (p.coming) bits.push(`${capital(nof(p.coming, 'boat is', 'boats are'))} still to come up.`);
    return `${who}. ${bits.join(' ')}`;
  }
  return `${who}. ${SCREEN_WORDS[p.screen ?? 'balanced']} ${p.away ? `${capital(countWords(p.away))} of ${countWords(p.most ?? 0)} allowed ${p.away === 1 ? 'is' : 'are'} away now.` : 'None is away now.'}`;
}

/** The view's 'convoy': what the order desk reads beside the pieces. */
export interface NightView {
  smart: boolean;
  /** The convoy's middle now, on the scene's field, and its way. */
  at: { x: number; y: number; halfW: number; halfL: number; speed: number; course: number };
  /** The clock: the night's tempo, its battle seconds to a real one at ×1, and the speed the buttons set. */
  pace: { tempo: ConvoyTempo; rate: number; speed: number };
  /** The dark still to run, in battle seconds and in words. */
  dark: { left: number; of: number; words: string };
  score: { sunk: number; ships: number; boatsLost: number; boats: number; escortsLost: number; escorts: number };
  /** The standing plan (a smart night's): what is picked on each row, who set it, its sentence, and whether its two own buttons can be pressed. */
  plan: { by: 'staff' | 'player'; picked: Record<string, string>; note: string; go: boolean; staff: boolean } | null;
  /** Each of his own pieces: its sentence, the same in two words for a small card with the card's tone, the order of his it is under (none: its captain's or the plan's), and the buttons that cannot be pressed now, each with why. */
  pieces: Record<string, { line: string; brief: string; tone: 'calm' | 'busy' | 'alarm' | 'out'; order?: string; no?: Record<string, string> }>;
  /** How far the staff's own nights for the card are fought, 0 to 1 (the after card compares his night with them). */
  staffShare: number;
  /**
   * The night's end as the table should show it: 'run' while it is fought, 'hand' once he gave the rest to his staff
   * and their count is being finished, 'count' at dawn while it is, 'over' once the after card can be asked for.
   */
  end: 'run' | 'hand' | 'count' | 'over';
  /** That state's own line for the desk, where it has one. */
  endWords: string;
}

export function nightDesk(n: NightDesk, sim: ConvoySim, me: Side, speed: number, v: ConvoyView): NightView {
  const c = sim.centre, sum = (r: Record<number, number>): number => Object.values(r).reduce((a, b) => a + b, 0);
  const more = sim.deskOf(me), names = new Map(sim.units.map((u) => [u.id, u.name]));
  const pieces: NightView['pieces'] = {};
  for (const u of v.units) {
    if (u.side !== me || u.kind === 'mv') continue;
    const x = u.extra as ConvoyUnit['extra'] & { doing?: string; order?: string };
    const no: Record<string, string> = {};
    if (!live(u)) { const why = u.state === 'gone' ? 'Sunk.' : x.doing === 'out' ? 'Not yet come up with the convoy.' : 'Gone home.'; for (const o of u.kind === 'ss' ? PIECE_ORDERS.ss : PIECE_ORDERS.dd) no[o.key] = why; }
    else if (u.kind === 'ss') {
      const up = x.doing === 'up' || x.doing === 'gun';
      if ((x.tubes ?? 0) + (more[u.id]?.load ?? 0) === 0) no.attack = no.under = 'She has no torpedoes left.';
      if (up) for (const k of ['attack', 'under', 'dive', 'deep', 'evade', 'leave', 'surface']) no[k] = 'She was forced to the surface.';
      if (x.dive !== 'surfaced') no.gun = 'Surface her first.';
      if (!x.order) no.free = 'Her captain fights her already.';
    } else {
      const wait = more[u.id]?.shellIn ?? 0;
      if (wait > 0) no.starshell = `The next star shell is ready in ${Math.max(1, Math.ceil(wait / 60))} min.`;
      if (!sim.ticket.place.smart) no.free = 'No standing plan is in use tonight.';
      else if (!x.order && !more[u.id]?.stayFor) no.free = 'It follows the plan already.';
    }
    pieces[u.id] = { line: u.kind === 'ss' ? boatLine(u, more[u.id]) : escortLine(u, (id) => names.get(id) ?? 'a boat', more[u.id]), ...pieceBrief(u), ...(x.order ? { order: String(x.order) } : {}), ...(Object.keys(no).length ? { no } : {}) };
  }
  const p = v.standing;
  const left = Math.max(0, sim.limit - sim.worked);
  const end: NightView['end'] = sim.over ? (n.staff.done ? 'over' : 'count') : n.hand ? 'hand' : 'run';
  const pct = Math.min(99, Math.floor(n.staff.share * 100));
  return {
    smart: !!sim.ticket.place.smart,
    at: { x: r1(c.x - n.shift.x), y: r1(c.y - n.shift.y), halfW: c.halfW, halfL: c.halfL, speed: c.speed, course: 0 },
    pace: { tempo: n.tempo, rate: n.rates[n.tempo], speed },
    dark: { left, of: sim.limit, words: sim.over ? 'The night is over.' : `${capital(hoursOf(left))} of dark left.` },
    end, endWords: end === 'hand' ? `Your staff takes the night over: counting its own nights first, ${pct}% done.` : end === 'count' ? `The night is over. Your staff is counting its own nights for the report: ${pct}% done.` : '',
    score: { sunk: sim.counts.mv, ships: sim.ticket.place.ships, boatsLost: sum(sim.counts.ss), boats: v.pack, escortsLost: sum(sim.counts.dd), escorts: sim.units.filter((u) => u.kind === 'dd').reduce((k, u) => k + u.extra.ships0, 0) },
    plan: p ? {
      by: p.by, note: planNote(p, me),
      picked: me === 'att' ? { pack: p.pack ?? 'will', depth: p.depth ?? 'captain' } : { screen: p.screen ?? 'balanced' },
      go: me === 'att' && (p.waiting ?? 0) > 0 && end === 'run', staff: p.by === 'player' && end === 'run',
    } : null,
    pieces, staffShare: r3(n.staff.share),
  };
}

/** One piece on the scene's field, in a recording's names, with all the page reads of it beside them. */
function unitOut(u: ConvoyUnit, ox: number, oy: number): Record<string, unknown> {
  const extra: Record<string, unknown> = { ...u.extra };
  const e = u.extra.echo, g = extra.goal as { x: number; y: number } | undefined;
  if (e) extra.echo = { on: e.on, kind: e.kind, range: Math.round(e.range), bearing: r3(e.bearing), err: r3(e.err) };
  if (g) extra.goal = { x: g.x - ox, y: g.y - oy };
  if (typeof extra.huntUntil === 'number') extra.huntUntil = r1(extra.huntUntil);
  return {
    id: u.id, side: u.side, kind: u.kind, name: u.name, nat: u.nat, x: r1(u.x - ox), y: r1(u.y - oy), face: r3(u.face), str: r3(u.str), mor: r3(u.mor), state: u.state,
    figures0: u.figures0, figures: u.figures, w: u.w, d: r1(u.d), act: u.act, speed: r1(u.speed), engaged: u.engaged ?? -1, loop: seaLoop(u.kind, u.act), extra,
  };
}

/** An event on the scene's field (its place, and an aim or a star shell's burst in its extra). */
function eventOut(e: FieldEvent, ox: number, oy: number): Record<string, unknown> {
  const out: Record<string, unknown> = { ...e, t: r1(e.t) };
  if (typeof e.x === 'number') out.x = r1(e.x - ox);
  if (typeof e.y === 'number') out.y = r1(e.y - oy);
  const x = e.extra as Record<string, unknown> | undefined;
  if (x && typeof x.x === 'number' && typeof x.y === 'number') out.extra = { ...x, x: r1((x.x as number) - ox), y: r1((x.y as number) - oy) };
  return out;
}

/**
 * A view of a live night as the 3D game reads it: a recorded night's view (convoy-record.ts), every piece whole each
 * time, with 'lastSeen' (the other side's pieces lately lost from sight) and 'convoy' (the order desk's) beside it.
 */
export function nightView(n: NightDesk, sim: ConvoySim, me: Side, speed: number, v: ConvoyView): Record<string, unknown> {
  const { x: ox, y: oy } = n.shift;
  const boats = sim.packSize, mv = sim.ticket.place.ships, sum = (r: Record<number, number>): number => Object.values(r).reduce((a, b) => a + b, 0);
  const ships = sim.units.filter((u) => u.kind === 'dd').reduce((k, u) => k + u.extra.ships0, 0);
  return {
    t: r1(v.t), limit: v.limit, speed, units: v.units.map((u) => unitOut(u, ox, oy)), balance: { att: r3(v.balance.att), def: r3(v.balance.def) },
    events: v.events.map((e) => eventOut(e, ox, oy)), zones: v.zones.map((z: Zone) => ({ ...z, x: r1(z.x - ox), y: r1(z.y - oy) })),
    // (the night is over for the table once its card can be made: the staff's own nights counted, nightOver)
    ai: v.ai, over: nightOver(n, sim) ? v.over : null, me, contact: v.contact ?? null,
    lost: { att: r3(sum(sim.counts.ss) / Math.max(1, boats)), def: r3((sim.counts.mv + sum(sim.counts.dd)) / Math.max(1, mv + ships)) }, broken: null,
    lastSeen: v.lastSeen.map((s) => ({ ...s, x: r1(s.x - ox), y: r1(s.y - oy) })),
    convoy: nightDesk(n, sim, me, speed, v),
  };
}

// ---- The night's end ------------------------------------------------------------------------------------------------

/** The night's level as the player's side reads it (the field words it as the pack does). */
const FLIP: Record<string, string> = {
  'Heroic victory': 'Crushing defeat', 'Decisive victory': 'Decisive defeat', 'Close victory': 'Close defeat', 'Pyrrhic victory': 'Close defeat',
  'Close defeat': 'Close victory', 'Decisive defeat': 'Decisive victory', 'Crushing defeat': 'Heroic victory',
};

/** The after card's headline (the practice page's own words, convoy-page.ts winnerWords). */
export function winnerWords(over: FieldResult, mv: number, ships: number, lostB: number, lostE: number): string {
  const how = /Heroic|Crushing/.test(over.level) ? 'An overwhelming win' : /Decisive/.test(over.level) ? 'A clear win' : /Pyrrhic/.test(over.level) ? 'A costly win' : 'A close win';
  const through = over.winner === 'def' && over.level === 'Close defeat' && mv <= ships / 20;
  const bits = [mv === 0 ? `none of the ${countWords(ships)} ships sunk` : `${countWords(mv)} of ${countWords(ships)} ships sunk`, lostB === 0 ? 'no boats lost' : `${nof(lostB, 'boat', 'boats')} lost`];
  if (lostE) bits.push(`${nof(lostE, 'escort', 'escorts')} lost`);
  return `${through ? 'The convoy got through' : `${how} for the ${over.winner === 'att' ? 'pack' : 'escorts'}`}: ${andOf(bits)}.`;
}

/** The after card as the 3D game shows it, from the player's side. */
export interface NightAfter {
  won: boolean; level: string; title: string; kicker: string; headline: string;
  /** The night's own lines, then what the two sides did, then how it compares with the staff's own nights. */
  lines: string[]; facts: string[]; staff: string;
  sunk: number; ships: number; boatsLost: number; boats: number; escortsLost: number; escorts: number;
}

export function nightAfter(sim: ConvoySim, me: Side, staff: StaffNights, inCampaign: boolean): NightAfter {
  const t = sim.ticket, over = sim.over!, x = over.extra as unknown as ConvoyOverExtra;
  const sum = (r: Record<number, number>): number => Object.values(r).reduce((a, b) => a + b, 0);
  const lostB = sum(x.counts.ss), lostE = sum(x.counts.dd), mv = x.counts.mv, ships = t.place.ships, tl = x.tally;
  const winner: Side = over.winner === 'att' ? 'att' : 'def';
  const times = (k: number): string => k === 1 ? 'once' : k === 2 ? 'twice' : `${countWords(k)} times`;
  const facts = [
    tl.salvoes === 0 ? 'The boats fired no torpedoes.' : `The boats fired ${nof(tl.salvoes, 'salvo', 'salvoes')}, and ${tl.hits === 0 ? 'none hit' : `${nof(tl.hits, 'torpedo', 'torpedoes')} hit`}.`,
    tl.hunts === 0 ? 'The escorts never went hunting a boat.' : `The escorts went hunting ${times(tl.hunts)}${tl.attacks === 0 ? ' but never got to attack a boat with depth charges' : ` and attacked boats with depth charges ${times(tl.attacks)}`}.`,
  ];
  const night = Math.min(sim.limit, over.seconds ?? sim.limit);
  return {
    won: winner === me, level: me === 'att' ? over.level : FLIP[over.level] ?? over.level, title: t.title,
    kicker: `Convoy night · ${hoursOf(sim.limit)} of dark${night < sim.limit - 60 ? `, over after ${hoursOf(night)}` : ''}`,
    headline: winnerWords(over, mv, ships, lostB, lostE), lines: over.lines, facts,
    staff: campaignWords(t, x, staff, winner, me, inCampaign),
    sunk: mv, ships, boatsLost: lostB, boats: sim.packSize, escortsLost: lostE, escorts: sim.units.filter((u) => u.kind === 'dd').reduce((k, u) => k + u.extra.ships0, 0),
  };
}

/**
 * The night as a campaign's rules book it (handoff.ts nightBooked, on the staff's nights this desk fought): none where
 * it was handed to the staff before anything was fought, and the month is the dice's.
 */
export function nightFought(n: NightDesk, sim: ConvoySim): ConvoyFought | undefined {
  if (!sim.over) return undefined;
  if ((sim.over.extra as { handed?: boolean } | undefined)?.handed && sim.view().contact === null) return undefined;
  return { ...foughtOf(sim.ticket, ranksOf(sim.ticket, sim.counts, n.staff.finish())), mv: sim.counts.mv };
}

/** The after card's last paragraph for a campaign's night that books nothing (nightFought: none). */
export const NIGHT_UNFOUGHT = 'You handed the night to your staff before anything was fought, so the month is theirs: the dice settle it when the month closes, as they would have without you.';

/** The swing's run, for a table's own words. */
export const NIGHT_SWING = CONVOY_BATTLE.swing;
