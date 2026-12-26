// The day of an air battle (switch 'day', rules.ts; Brian, 11 December 2026, the rules helper's item 21: "I don't want
// every outcome of every air battle to be exactly the same. I want the variables to be realistic ... sometimes the
// bombers to do better and the fighters to do better, but in a realistic manner").
//
// Off the switch, the same raid flown again on another day scatters only by the battle's small dice: each group's luck
// at its first fight (±15%, never told) and whole aircraft falling by chance. Real raids on the same target with much
// the same forces came out very differently (the Eighth's four raids on Bremen of autumn 1943: from 1% to 7.5% of the
// bombers lost, data/battle/air-day.json), and for reasons the crews could name. On the switch, each battle draws its
// day from a stream of its own (fork 89 of the battle's seed; no other draw moves) and tells it:
//
// - the cloud over the target (the sky the battle already drew, sky.ts, until now shown and never counted): the more
//   cloud, the fewer of the defence's fighters find the bombers, and the wider the bombs fall;
// - each defending group's controller: brought in well, as usual, late, or sent after a feint;
// - each escort group's rendezvous: on time, late, or missed;
// - each group's leaders, at its first fight: the luck the battle always drew, now told when it is well off even.
//
// And the height the bombs fall from, which is no draw but the player's order: from higher they fall wider.
//
// Each is mean one over the days that place sees (air-day.json), so the raid card stays the average day and the
// forces still decide: a strong escorted raid still usually beats a weak defence. What a day draws moves what each
// group can do in the battle (its kit, sim.ts arm) and when it comes into the fight, never what was sent.

import data from '../../../data/battle/air-day.json';
import { coverOf, type AirCloud } from './sky';
import { namesInOne } from './squadrons';
import type { Band } from './book';

interface Row { how: string; p: number; kit: number; hold?: [number, number] }
interface DayBook { cloud: { find: number; aim: number; findRange: [number, number]; aimRange: [number, number] }; control: Row[]; meet: Row[]; lead: number; height: { aim: [number, number, number] } }
export const DAY: DayBook = data as unknown as DayBook;

const clamp = (v: number, [a, b]: [number, number]): number => Math.max(a, Math.min(b, v));
const MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December'];

/**
 * The mean of 1 - k x cover over the days a place sees that month: the deck's chance of a deck day, and each kind's
 * cover over its whole draw (sky.ts coverOf). Where the campaign's weather chose the kind of sky (and its card priced
 * it), over that kind's days only.
 */
export function cloudMean(c: AirCloud, k: number): number {
  const N = 200;
  const over = (kind: AirCloud['kind']): number => {
    let s = 0;
    for (let i = 0; i < N; i++) s += 1 - k * coverOf(kind, c.chance, (i + 0.5) / N);
    return s / N;
  };
  return c.weather ? over(c.kind) : c.chance * over('deck') + (1 - c.chance) * over('cumulus');
}

/** The day's cloud as the battle counts it: its eighths, how well the defence finds the raid, how well the bombs fall. */
export interface DayCloud { cover: number; eighths: number; find: number; aim: number; usual: number }

export function cloudDay(c: AirCloud): DayCloud {
  const C = DAY.cloud;
  const find = clamp((1 - C.find * c.cover) / cloudMean(c, C.find), C.findRange);
  const aim = clamp((1 - C.aim * c.cover) / cloudMean(c, C.aim), C.aimRange);
  // The usual cover there that month (the mean of the cover itself), for the words.
  const usual = (1 - cloudMean(c, 1));
  return { cover: c.cover, eighths: Math.round(Math.max(0, Math.min(1, c.cover)) * 8), find: r3(find), aim: r3(aim), usual: r3(usual) };
}

const r3 = (x: number): number => Math.round(x * 1000) / 1000;

/** One group's day from a table (the controller's or the rendezvous): its row, its share of the fight, and how long it is held back as a share of the bombers' time to the target. */
export interface DayDraw { how: string; kit: number; hold: number }

/** The row for a draw u (0..1) by the rows' chances; v (0..1) places its hold within the row's range. The fight's share is over the table's mean, so the average day is the card's. */
export function drawRow(table: Row[], u: number, v: number): DayDraw {
  const all = table.reduce((s, r) => s + r.p, 0);
  const mean = table.reduce((s, r) => s + r.p * r.kit, 0) / all;
  let at = u * all, row = table[table.length - 1];
  for (const r of table) { if (at < r.p) { row = r; break; } at -= r.p; }
  return { how: row.how, kit: r3(row.kit / mean), hold: row.hold ? r3(row.hold[0] + v * (row.hold[1] - row.hold[0])) : 0 };
}

/**
 * A group of k tactical groups' day (squadrons.ts partsOf: a Geschwader's Gruppen each had their own controller, the
 * escort's groups their own rendezvous): k rows, its share of the fight their mean. It flies as one, so it is held
 * back only as long as most of them were (the median hold: one Gruppe sent after a feint does not keep the other three
 * on the ground), and told as the worst of those that held it back, else 'well' where the mean is well up. One
 * tactical group is its one row.
 */
export function drawRows(table: Row[], draws: [number, number][]): DayDraw {
  const rows = draws.map(([u, v]) => drawRow(table, u, v));
  if (rows.length === 1) return rows[0];
  const kit = r3(rows.reduce((s, r) => s + r.kit, 0) / rows.length);
  const hs = rows.map((r) => r.hold).sort((a, b) => a - b), mid = (hs.length - 1) / 2;
  const hold = r3((hs[Math.floor(mid)] + hs[Math.ceil(mid)]) / 2);
  const order = table.map((r) => r.how);
  const worst = hold > 0 ? rows.filter((r) => r.hold > 0).sort((a, b) => order.indexOf(b.how) - order.indexOf(a.how))[0] : undefined;
  return { how: worst ? worst.how : kit >= 1.1 ? table[0].how : table.find((r) => r.kit === 1 && !r.hold)?.how ?? rows[0].how, kit, hold };
}

// ---- The words. {N} is the group as told() names it (names.ts), [one|many] its verb.

/** The sky as a man looking up would say it: "6/8 cloud" and "ten-tenths" were the forecaster's words. */
const skyWords = (eighths: number): string => (eighths <= 0 ? 'a clear sky' : eighths <= 2 ? 'a few clouds' : eighths <= 4 ? 'scattered clouds' : eighths <= 7 ? 'a mostly cloudy sky' : 'solid cloud');
/** And how that is for the month there. */
const forMonth = (c: { cover: number; usual: number }, when: string): string => (c.cover > c.usual + 0.15 ? `cloudier than usual for ${when}` : c.cover < c.usual - 0.15 ? `clearer than usual for ${when}` : `about usual for ${when}`);

/** The cloud over the target, told as the battle opens. */
export function cloudWords(place: string, month: number, d: DayCloud, raid: boolean): string {
  const words = skyWords(d.eighths), sky = `${words[0].toUpperCase()}${words.slice(1)}`;
  const when = MONTHS[((month % 12) + 12) % 12];
  const usual = `, ${forMonth(d, when)}`;
  // An easy day for this place can still be more cloud than sky, and a hard one more sky than cloud: said as the sky looks.
  const thick = d.eighths >= 5, thin = d.eighths <= 3;
  const then = d.eighths === 8 && d.find >= 1.1 ? '.'
    : d.find >= 1.1
      ? raid
        ? thick ? ': gaps enough to find the bombers, and for the bombers to see the target.' : ': the bombers are easily found, and so is the target.'
        : thick ? ': gaps enough for the fighters to find each other.' : ': the fighters will find each other easily.'
      : d.find <= 0.9
        ? raid
          ? thin ? ': enough to hide some of the bombers, and the target from some of them.' : ': fighters will struggle to find the bombers, and the bombers to see the target.'
          : thin ? ': enough for fighters to lose each other.' : ': the fighters will struggle to find each other.'
        : '.';
  return `${sky} over ${place}${usual}${then}`;
}

/** A defending group held back by its controller: as it is kept back, and as it goes at last. */
export function controlWords(how: string, onGround: boolean, at: 'held' | 'go' | 'met'): string {
  if (at === 'met') return how === 'well' ? '{N}, well placed by [its|their] controller, [comes|come] in on the raid in strength.' : '';
  if (how === 'astray') return at === 'held'
    ? '{N} [has|have] been sent after a feint and [is|are] far from the raid.'
    : '{N}, back from chasing a feint, [turns|turn] for the raid at last.';
  if (onGround) return at === 'held'
    ? '{N} [is|are] still on the ground: [its|their] controller has not placed the raid yet.'
    : '{N} [takes|take] off late and [climbs|climb] to meet the raid.';
  return at === 'held'
    ? '{N} [is|are] orbiting [its|their] beacon, waiting for [its|their] controller\'s vector.'
    : '{N} [has|have] [its|their] vector at last and [turns|turn] for the raid.';
}

/** An escort group late at the rendezvous or missing it: as the raid sets out, as it goes after the bombers, and as it catches them up. */
export function meetWords(how: string, at: 'held' | 'go' | 'met', box: string): string {
  if (at === 'met') return `{N} [has|have] caught up with ${box}.`;
  if (how === 'missed') return at === 'held'
    ? '{N} [has|have] missed the rendezvous: the bombers go on without [it|them].'
    : '{N} [has|have] found the bomber stream at last and [races|race] after it.';
  return at === 'held'
    ? '{N} [is|are] late at the rendezvous: the bombers fly on alone for now.'
    : '{N} [sets|set] out after the bombers at full throttle.';
}

/** A group's leaders that day, from its luck at its first fight: '' when it is near even. */
export function leadWords(bomber: boolean, luck: number): string {
  if (Math.abs(luck - 1) < DAY.lead) return '';
  if (bomber) return luck > 1 ? 'The gunners of {n} are shooting well today.' : '{N} [is|are] flying a loose formation today: [its|their] gunners cannot cover each other.';
  return luck > 1 ? '{N} [is|are] well led today: [its|their] attacks go in hard and together.' : '{N} [goes|go] in piecemeal today: [its|their] leader cannot hold [it|them] together.';
}

/**
 * A defending fighter group that its controller placed well and whose leaders had a day of their own, in one breath:
 * told as two lines one under the other they read as two reports that deny each other ("comes in on the raid in
 * strength", "goes in piecemeal today").
 */
export const placedAndLed = (luck: number): string => (luck > 1
  ? '{N}, well placed by [its|their] controller and well led, [comes|come] in hard and together.'
  : '{N} [is|are] well placed by [its|their] controller but [goes|go] in piecemeal: [its|their] leader cannot hold [it|them] together.');

/** How many squadrons a line of the after card names; more of them, and it counts them. */
const NAMED = 3;

/**
 * The after card's account of the day (at most four lines): the cloud, the controllers, the escort's rendezvous and the
 * leaders, each only where it moved something. A raid by night is told as the night it was.
 */
export function dayLines(o: { place: string; month: number; cloud: DayCloud | null; raid: boolean; control: [string, string][]; meet: [string, string][]; well: string[]; ragged: string[]; adj: string; night?: boolean; bombed?: { n: number; from: Band }[] }): string[] {
  const out: string[] = [];
  // (Two groups of one name, a carrier wing's say, are told once.)
  const list = (names: string[]): string => namesInOne([...new Set(names)]);
  if (o.cloud) {
    const c = o.cloud, day = o.night ? 'night' : 'day', when = MONTHS[((o.month % 12) + 12) % 12];
    const line = `The ${day}: ${skyWords(c.eighths)} over ${o.place}, ${forMonth(c, when)}.`;
    if (c.find >= 1.1 || c.find <= 0.9 || (o.raid && (c.aim >= 1.1 || c.aim <= 0.9))) {
      // (in words: "at 109% of a usual day" told a player nothing he could use)
      const found = c.find >= 1.3 ? 'far more easily than usual' : c.find >= 1.1 ? 'more easily than usual' : c.find > 0.9 ? 'about as easily as usual' : c.find > 0.7 ? 'less easily than usual' : 'far less easily than usual';
      const fell = c.aim >= 1.3 ? 'much closer to the target' : c.aim >= 1.1 ? 'closer to the target' : c.aim > 0.9 ? 'about as true as usual' : c.aim > 0.7 ? 'wider of the target' : 'much wider of the target';
      out.push(`${line} The fighters found each other ${found}${o.raid ? `, and the bombs fell ${fell}` : ''}.`);
    } else out.push(line);
  }
  // Where most of them bombed from, if not from the usual height.
  const n = (b: Band): number => (o.bombed ?? []).reduce((s, x) => s + (x.from === b ? x.n : 0), 0), all = n(0) + n(1) + n(2);
  const wide = 2 * n(2) > all ? 'From high up, the bombs fell wider.' : 2 * n(0) > all ? 'From low down, the bombs fell closer together.' : '';
  if (wide) { if (out.length) out[0] += ` ${wide}`; else out.push(wide); }
  // (In a great raid a dozen squadrons had a day of their own, and their names filled the card: five long lines over the
  // Ruhr. A line with more than three of them counts them: "brought 3 squadrons in well and held 2 back too long".)
  const teller = (all: string[]): ((xs: string[]) => string) => {
    if (new Set(all).size <= NAMED) return list;
    let first = true;
    return (xs) => {
      const n = `${xs.length === 1 ? 'one' : xs.length}${!first ? '' : xs.length === 1 ? ' squadron' : ' squadrons'}`;
      first = false;
      return n;
    };
  };
  const how = (k: string): string[] => o.control.filter(([, h]) => h === k).map(([n]) => n);
  const ctl = teller([...how('well'), ...how('late'), ...how('astray')]);
  const parts = [
    how('well').length ? `brought ${ctl(how('well'))} in well` : '',
    how('late').length ? `held ${ctl(how('late'))} back too long` : '',
    how('astray').length ? `sent ${ctl(how('astray'))} after a feint` : '',
  ].filter(Boolean);
  if (parts.length) out.push(`The ${o.adj} controllers ${parts.length > 1 ? `${parts.slice(0, -1).join(', ')} and ${parts[parts.length - 1]}` : parts[0]}.`);
  const late = o.meet.filter(([, h]) => h === 'late').map(([n]) => n), missed = o.meet.filter(([, h]) => h === 'missed').map(([n]) => n);
  const esc = teller([...late, ...missed]);
  const m = [late.length ? `${esc(late)} came late to the rendezvous` : '', missed.length ? `${esc(missed)} missed ${late.length ? 'it' : 'the rendezvous'}` : ''].filter(Boolean).join(' and ');
  if (m) out.push(`The escort: ${m}.`);
  const led = teller([...o.well, ...o.ragged]);
  const l = [o.well.length ? `well led: ${led(o.well)}` : '', o.ragged.length ? `ragged: ${led(o.ragged)}` : ''].filter(Boolean);
  if (l.length) out.push(`On the ${o.night ? 'night' : 'day'}, ${l.join('; ')}.`);
  return out.slice(0, 4);
}
