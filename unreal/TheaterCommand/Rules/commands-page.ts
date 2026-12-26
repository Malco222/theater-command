// GENERALS WITHOUT A COMMAND (release 2, the night playtest of 26 December 2026: "3 GENERALS AWAIT A COMMAND" stood on
// Italy's list from June 1940 to March 1942, beside 41 corps with nobody. The screen it opened has a button for one man at
// a time, on the empty corps' cards, far below the serving generals.) The list's row opens this page: who would take which
// corps, one button for all of them, one for each, and the way on to the whole GENERALS screen.
//
// The corps are chosen as the computer's countries choose theirs (commanders.ts fit, suited): a tank man to the tanks, the others to
// the big corps in the line. Nobody who serves is moved.

import { assignGeneral, COMMAND, rankOf, suited, vacant } from '../../../src/campaign/commanders';
import { KIND } from '../../../src/campaign/types';
import { atWar } from '../../../src/campaign/game';
import type { Corps, Game, General } from '../../../src/campaign/types';
import { listed, NOT_UP, type PageRow, type RoomPage } from './page-words';

export interface Seat { gen: General; corps: Corps }

/** Which corps without a general each waiting general would take, the best general first (commanders.ts suited: the GENERALS screen's own pairs). Nothing is changed. */
export const seatsFor = (g: Game): Seat[] => (g.human ? suited(g, g.human) : []);

const nameOf = (gen: General): string => `${rankOf(gen)} ${gen.name}`;

/** What a corps gains by him: "His corps attacks 6% harder, defends 4% better and tires 12% less in battle." */
function brings(gen: General): string {
  const pc = (id: 'offense' | 'defense' | 'logistics', per: number): number => Math.round(gen.skills[id] * per * 100), k = COMMAND.skills;
  const parts = [
    [pc('offense', k.offense.per ?? 0), 'attacks', 'harder'], [pc('defense', k.defense.per ?? 0), 'defends', 'better'],
  ].filter(([n]) => (n as number) > 0).map(([n, what, how]) => `${what} ${n}% ${how}`);
  const tired = Math.round(gen.skills.leadership * (k.leadership.steady ?? 0) * 100);
  if (tired > 0) parts.push(`tires ${tired}% less in battle`);
  return parts.length ? `With him the corps ${listed(parts)}.` : 'With him the corps learns with every battle.';
}

/** The page, or null where no general of his waits beside a corps with nobody. */
export function commandsPage(g: Game, up: boolean): RoomPage | null {
  const seats = seatsFor(g), me = g.human;
  if (!me || !seats.length) return null;
  const empty = vacant(g, me).filter((c) => !c.dead).length, one = seats.length === 1;
  const rows: PageRow[] = seats.map(({ gen, corps: c }) => {
    const r = g.regions[c.reg], line = r.nb.some((j) => atWar(g, me, g.regions[j].ctrl));
    const traits = gen.traits.map((t) => COMMAND.traits[t]).filter((t) => t?.good).map((t) => t.effect);
    return {
      nat: me, title: `${nameOf(gen)}  \u00B7  ${c.name}`,
      lines: [
        `${KIND[c.kind].label}, ${c.divs} division${c.divs === 1 ? '' : 's'}, at ${r.name}${line ? ', in the front line' : ''}.`,
        [brings(gen), ...traits].join(' '),
      ],
      tones: ['', 'muted'],
      buttons: [{ label: 'GIVE HIM THIS CORPS', act: `command:one:${gen.id}:${c.id}`, ok: up, tip: up ? `${nameOf(gen)} takes over ${c.name} at once. It costs nothing.` : NOT_UP }],
    };
  });
  return {
    id: 'command', title: 'GENERALS WITHOUT A COMMAND',
    headline: `${one ? 'A general waits' : `${seats.length} generals wait`}, and ${empty === 1 ? 'a corps has' : `${empty} corps have`} nobody.`,
    note: 'A corps with no general fights by the book. Your staff has picked a corps for each man: the fast troops for one who knows them, the big corps in the line for the others.',
    top: [
      ...(one ? [] : [{ label: 'GIVE EACH A COMMAND', act: 'command:all', ok: up, tip: up ? 'Each of them takes the corps named below at once. It costs nothing, and nobody who serves is moved.' : NOT_UP }]),
      ...(commandsKept(g) ? [] : [{ label: 'GIVE THEM COMMANDS EVERY MONTH', act: 'command:keep:1', ok: up, tip: up ? `Gives ${one ? 'him' : 'each of them'} a corps now, and from now on every new general as each month opens, without another press. Nobody who serves is moved. You can take it back on YOUR STAFF.` : NOT_UP }]),
      { label: 'ALL YOUR GENERALS', act: 'open:generals', ok: true, tip: 'Every general of yours: his corps, his skills and his record. Another corps can be picked for him there.' },
    ],
    sections: [{ heading: one ? 'YOUR STAFF WOULD GIVE HIM' : 'YOUR STAFF WOULD GIVE THEM', text: '', rows }],
  };
}

/**
 * The same order given once for every month (the Soviet Union by hand, 26 December 2026: the row stood on the list in 39 months
 * of 74, and a new general comes about every third month of a great war). As each month opens the generals who wait get their
 * corps, as GIVE EACH A COMMAND does it, until he stops it on YOUR STAFF.
 */
export const commandsKept = (g: Game): boolean => !!g.human && g.flags[`genk:${g.human}`] === 1;
const GIVEN = 3;
/** "General X takes over 6th Corps at Kiev and 2 more generals have their corps." */
const givenWords = (g: Game, did: Seat[]): string => {
  const more = did.length - GIVEN;
  return listed([...did.slice(0, GIVEN).map((x) => `${nameOf(x.gen)} takes over ${x.corps.name} at ${g.regions[x.corps.reg].name}`),
    ...(more > 0 ? [more === 1 ? 'one more general has his corps' : `${more} more generals have their corps`] : [])]);
};
/** What that order does as his month opens, told in one line of the month's report; null where nobody waited. */
export function commandsMonth(g: Game): string | null {
  if (!commandsKept(g)) return null;
  const did = seatsFor(g).filter((x) => assignGeneral(g, x.gen, x.corps));
  if (!did.length) return null;
  const text = `${givenWords(g, did)}.`;
  g.headlines.push({ turn: g.turn, week: g.week, kind: 'info', text, nat: g.human! });
  return text;
}
/** Its row under EVERY MONTH. */
export function everyMonthCommands(g: Game, me: string, up: boolean): PageRow {
  const on = commandsKept(g);
  return {
    nat: me, title: on ? 'New generals get a corps by themselves' : 'New generals wait for a corps from you',
    lines: [on ? 'As each month opens a general who waits takes the corps your staff has picked for him. Nobody who serves is moved.' : 'You can say it once: then each takes the corps your staff has picked for him as each month opens, as GIVE EACH A COMMAND does.'],
    buttons: [on ? { label: 'STOP GIVING THEM', act: 'command:keep:0', ok: up, tip: up ? 'Takes the order back: from next month a new general waits until you give him a corps.' : NOT_UP }
      : { label: 'GIVE THEM COMMANDS EVERY MONTH', act: 'command:keep:1', ok: up, tip: up ? 'Gives those who wait a corps now, and every new general as each month opens, without another press.' : NOT_UP }],
  };
}

/** 'command:keep:1' and 'command:keep:0' (the order for every month), 'command:all', or 'command:one:<general>:<corps>'. Says who took what; close: nobody is left to place. */
export function commandAct(g: Game, part: string[], up: boolean): { ok: boolean; note: string; close: boolean } {
  if (!up) return { ok: false, note: NOT_UP, close: false };
  if (part[1] === 'keep') {
    if (part[2] !== '1') { delete g.flags[`genk:${g.human}`]; return { ok: true, note: 'From next month new generals wait until you give them a corps.', close: false }; }
    g.flags[`genk:${g.human}`] = 1;
    const now = seatsFor(g).filter((x) => assignGeneral(g, x.gen, x.corps));
    return { ok: true, note: `From now on every new general gets a corps as each month opens.${now.length ? ` ${givenWords(g, now)}.` : ''}`, close: !seatsFor(g).length };
  }
  const wanted = seatsFor(g).filter((x) => part[1] === 'all' || (x.gen.id === Number(part[2]) && x.corps.id === Number(part[3])));
  const did = wanted.filter((x) => assignGeneral(g, x.gen, x.corps));
  if (!did.length) return { ok: false, note: 'That command is no longer open.', close: !seatsFor(g).length };
  return { ok: true, note: `${givenWords(g, did)}.`, close: !seatsFor(g).length };
}
