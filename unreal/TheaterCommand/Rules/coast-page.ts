// (Release 2, the coast watch: truewatch.ts and watchnow.ts; the playtest of 25 December 2026, find 2.) The page SHORES
// THAT LIE OPEN: every shore of the player's that a landing can sail for as the map stands, what is new of them first,
// with who could come, what he has there and a way to look at the place. The list's plain row opens it, where shores
// that have lain open for months wait among his standing jobs.

import { TRUEWATCH, trueWatchOn, watchFill } from '../../../src/campaign/truewatch';
import { stillOpen, type WatchStill } from '../../../src/campaign/watchnow';
import { friendlyUnits, placeName } from '../../../src/campaign/game';
import { harbourName } from '../../../src/campaign/towns';
import type { Game } from '../../../src/campaign/types';
import type { PageRow, RoomPage } from './page-words';

/** What he has at a shore: nobody, or so many corps of so many divisions, too few to throw the force back (the watch asked the odds). */
function holds(g: Game, x: WatchStill): string {
  const S = TRUEWATCH.says, there = friendlyUnits(g, x.shore, g.human!).filter((c) => c.kind !== 'fort'), divs = there.reduce((n, c) => n + c.divs * c.str, 0);
  if (!there.length) return S.pageBare;
  const n = Math.round(divs);
  return watchFill(there.length === 1 ? S.pageHeldOne : S.pageHeld, { n: there.length, divs: n < 1 ? 'less than one division' : n === 1 ? 'about one division' : `about ${n} divisions` });
}

const rowOf = (g: Game, x: WatchStill): PageRow => ({
  nat: x.by, title: placeName(x.shore.name),
  lines: [watchFill(x.corps === 1 ? TRUEWATCH.says.pageForce : TRUEWATCH.says.pageForceMany, { Adj: g.nations[x.by].adj, quay: harbourName(x.quay), n: x.corps }), holds(g, x)],
  tones: ['', ''],
  buttons: [{ label: 'GO THERE', act: `goto:region:${x.shore.id}`, ok: true, tip: 'Looks at the place on the map.' }],
});

/** The page, or null where the rule does not read or nobody plays. */
export function coastPage(g: Game): RoomPage | null {
  if (!g.human || !trueWatchOn(g)) return null;
  const S = TRUEWATCH.says, all = stillOpen(g, g.human), part = (heading: string, xs: WatchStill[]): RoomPage['sections'] => (xs.length ? [{ heading, text: '', rows: xs.map((x) => rowOf(g, x)) }] : []);
  return {
    id: 'coast', title: S.page, top: [], note: all.length ? S.pageNote : '',
    headline: !all.length ? S.pageHeadNone : all.length === 1 ? S.pageHeadOne : watchFill(S.pageHead, { n: all.length }),
    sections: [...part(S.pageNews, all.filter((x) => !x.old)), ...part(S.pageOld, all.filter((x) => x.old))],
  };
}
