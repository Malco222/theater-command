// GENERALS WITHOUT A COMMAND (release 2, the night playtest of 26 December 2026: "3 GENERALS AWAIT A COMMAND" stood on
// Italy's list from June 1940 to March 1942, beside 41 corps with nobody. The screen it opened has a button for one man at
// a time, on the empty corps' cards, far below the serving generals.) The list's row opens this page: who would take which
// corps, one button for all of them, one for each, and the way on to the whole GENERALS screen.
//
// The corps are chosen as the computer's countries choose theirs (commanders.ts fit): a tank man to the tanks, the others to
// the big corps in the line. Nobody who serves is moved.

import { assignGeneral, COMMAND, fit, rankOf, SKILLS, vacant, waiting, whyNotAssign } from '../../../src/campaign/commanders';
import { KIND } from '../../../src/campaign/types';
import { atWar } from '../../../src/campaign/game';
import type { Corps, Game, General } from '../../../src/campaign/types';
import { listed, NOT_UP, type PageRow, type RoomPage } from './page-words';

export interface Seat { gen: General; corps: Corps }

/** Which corps without a general each waiting general would take, the best general first. Nothing is changed. */
export function seatsFor(g: Game): Seat[] {
  const me = g.human;
  if (!me) return [];
  const all = vacant(g, me).filter((c) => !c.dead), fed = all.filter((c) => g.supply[me]?.[c.reg]);
  // (A corps that is cut off may lay down its arms and its general with it: it gets one only where no other corps is open.)
  const open = fed.length ? fed : all, out: Seat[] = [];
  for (const gen of waiting(g, me)) {
    let best = -1, at = -Infinity;
    open.forEach((c, i) => {
      if (whyNotAssign(g, gen, c)) return;
      const f = fit(g, gen, c);
      if (f > at) { at = f; best = i; }
    });
    if (best >= 0) out.push({ gen, corps: open.splice(best, 1)[0] });
  }
  return out;
}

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
      { label: 'ALL YOUR GENERALS', act: 'open:generals', ok: true, tip: 'Every general of yours: his corps, his skills and his record. Another corps can be picked for him there.' },
    ],
    sections: [{ heading: one ? 'YOUR STAFF WOULD GIVE HIM' : 'YOUR STAFF WOULD GIVE THEM', text: '', rows }],
  };
}

/** 'command:all', or 'command:one:<general>:<corps>'. Says who took what; close: nobody is left to place. */
export function commandAct(g: Game, part: string[], up: boolean): { ok: boolean; note: string; close: boolean } {
  if (!up) return { ok: false, note: NOT_UP, close: false };
  const wanted = seatsFor(g).filter((x) => part[1] === 'all' || (x.gen.id === Number(part[2]) && x.corps.id === Number(part[3])));
  const did = wanted.filter((x) => assignGeneral(g, x.gen, x.corps));
  if (!did.length) return { ok: false, note: 'That command is no longer open.', close: !seatsFor(g).length };
  const said = did.slice(0, 3).map((x) => `${nameOf(x.gen)} takes over ${x.corps.name} at ${g.regions[x.corps.reg].name}`);
  const more = did.length - said.length;
  return { ok: true, note: `${listed([...said, ...(more ? [`${more} more generals have their corps`] : [])])}.`, close: !seatsFor(g).length };
}
