// MOVE THE ARMY, small corps made into bigger ones (release 2, the campaign's seventh round): each full place at the front
// where joining them opens room for corps that wait, a press for each and one at the page's head for all of them. The
// reckoning and the order are src/campaign/smallcorps.ts.

import { placeName } from '../../../src/campaign/game';
import { reservesOf } from '../../../src/campaign/reserves';
import { joinSmall, planJoins, type JoinPlace } from '../../../src/campaign/smallcorps';
import type { Game } from '../../../src/campaign/types';
import { NOT_UP, cap, listed, type PageButton, type PageRow, type RoomPage } from './page-words';

/** The most places the section lists. */
const ROWS = 6;
const corpsN = (n: number): string => `${n} corps`;
const divs = (n: number): string => `${n} division${n === 1 ? '' : 's'}`;
const at = (g: Game, id: number): string => placeName(g.regions[id].name);
const names = (g: Game, ps: JoinPlace[]): string => { const over = ps.length - 3; return listed([...ps.slice(0, over === 1 ? 4 : 3).map((p) => at(g, p.region)), ...(over > 1 ? [`${over} more places`] : [])]); };
/** The places at the front these joins open. */
export const opens = (ps: JoinPlace[]): number => ps.reduce((n, p) => n + p.opens, 0);
const plansOf = (s: Game, named: readonly number[]): JoinPlace[] => planJoins(s, reservesOf(s, undefined, named));

function joinRow(g: Game, p: JoinPlace, up: boolean): PageRow {
  const r = g.regions[p.region], after = p.corps - p.fewer, kept = p.joins.map((j) => `${j[0].name} (${divs(j.reduce((n, c) => n + c.divs, 0))})`);
  return {
    nat: r.ctrl, title: `${r.name}  \u00B7  ${corpsN(p.corps)} into ${after}`,
    lines: [
      p.front ? `${corpsN(p.corps)} of yours hold it, with only ${divs(p.divs)} between them. Joined they are ${after === 1 ? 'one' : after}, and ${p.opens === 1 ? 'one more corps has' : `${p.opens} more corps have`} room beside them.`
        : `${corpsN(p.corps)} wait here with ${divs(p.divs)} between them. Joined they are ${after === 1 ? 'one' : after}, and need ${p.fewer === 1 ? 'one place less' : `${p.fewer} places less`} at the front.`,
      `${p.fewer === 1 ? 'The other goes' : 'The others go'} into ${listed([...kept.slice(0, 3), ...(kept.length > 3 ? [`${kept.length - 3} more`] : [])])}.`,
    ],
    buttons: [
      { label: `MAKE ${p.corps} INTO ${after}`, act: `moves:join:${p.region}`, ok: up, tip: up ? `Joins the small corps at ${at(g, p.region)}. No men are lost, every division keeps its name, and the better general commands. A joined corps has the moves of the one that had the fewest left.` : NOT_UP },
      { label: 'GO THERE', act: `goto:region:${p.region}`, ok: true, tip: 'Looks at the place on the map.' },
    ],
  };
}

export interface JoinHalf { top: PageButton[]; sections: RoomPage['sections'] }

/** The section and its button at the page's head: only where the front has no place for corps that wait. */
export function joinHalf(s: Game, up: boolean, named: readonly number[] = []): JoinHalf {
  const ps = plansOf(s, named), rest = ps.slice(ROWS), room = opens(ps);
  if (!ps.length) return { top: [], sections: [] };
  return {
    top: ps.length > 1 ? [{ label: `JOIN SMALL CORPS AT ${ps.length} PLACES`, act: 'moves:join', ok: up, tip: up ? `Joins the small corps at ${names(s, ps)}${room ? `, which opens ${room === 1 ? 'one place' : `${room} places`} at the front` : ''}. No men are lost, and every division keeps its name.` : NOT_UP }] : [],
    sections: [{
      heading: 'JOIN SMALL CORPS INTO BIGGER ONES',
      text: `A province has room for five corps, big or small, and corps of yours find no place at the front. Joined, the same divisions take up fewer places.${rest.length ? ` There are small corps at ${names(s, rest)} too.` : ''}`,
      rows: ps.slice(0, ROWS).map((p) => joinRow(s, p, up)),
    }],
  };
}

/** A press on the section (`moves:join`, or `moves:join:<province>` for one place): what it did, in a sentence or two. */
export function joinAct(s: Game, part: string[], named: readonly number[] = []): { ok: boolean; note: string } {
  const ps = plansOf(s, named).filter((p) => part[2] === undefined || p.region === Number(part[2]));
  if (!ps.length) return { ok: false, note: 'No small corps can be joined there now.' };
  const room = opens(ps), n = ps.reduce((k, p) => k + p.corps, 0), after = ps.reduce((k, p) => k + p.corps - p.fewer, 0);
  joinSmall(s, ps);
  return { ok: true, note: `${cap(corpsN(n))} at ${names(s, ps)} are now ${after === 1 ? 'one' : after}, with every division still there.${room ? ` ${room === 1 ? 'One place is' : `${room} places are`} open at the front for the corps that wait.` : ''}` };
}
