// A live battle asked for its pieces only when a step of the rules is due (Battle/LandLivePace.h) is the battle asked for
// them at every turn, as it was before 22 December 2026: the same real rules fought both ways under a picture at 57
// frames a second and x4, with orders given on the way, their pieces put together (LiveKeeper.assemble) and every round,
// event and view compared, to the letter. Built and run by pace.sh.
import { LiveKeeper, livePiece, type LiveDelta } from '../../../../src/battle/land/live';

const STEP = 0.1, MOST = 0.5, SECONDS = 70, FPS = 57, SPEED = 4;

function fight(key: string, seed: number, empty: boolean) {
  const L = livePiece(key, seed, { me: 'att', setup: false });
  const blocks = L.header().blocks as { id: number; side: string }[];
  const mine = blocks.filter((b) => b.side === 'att'), theirs = blocks.filter((b) => b.side === 'def');
  const deltas: LiveDelta[] = [L.tick(0)];
  let fought = 0, empties = 0, taken = 0;
  const order = (o: Parameters<typeof L.order>[0]) => { if (L.order(o)) taken++; };
  const due = [
    { at: 6, do: () => order({ do: 'attack', units: [mine[0].id], target: theirs[0].id }) },
    { at: 21, do: () => order({ do: 'move', units: [mine[1].id], x: 1500, y: 700, run: true }) },
    { at: 40, do: () => order({ do: 'land:staff', units: [mine[0].id] }) },
  ];
  for (let shown = 0; shown < SECONDS && !L.sim.over; shown += SPEED / 2 / FPS) {
    const target = shown + 2.5 * SPEED;
    // (the calls one frame leaves time for)
    for (let call = 0; call < 4 && (empty ? fought + 1e-6 < target : fought + 0.5 * STEP <= target); call++) {
      // (an order is taken between two steps, at the same step of the battle both ways)
      while (due.length && fought >= due[0].at) due.shift()!.do();
      const d = L.to(Number(Math.min(target, fought + MOST).toFixed(3)), 50);
      if (d.t === fought) empties++;
      fought = d.t;
      deltas.push(d);
    }
  }
  const all = <K extends 'rounds' | 'events' | 'views'>(k: K) => deltas.flatMap((d) => d[k] as unknown[]);
  const words = JSON.stringify({ tracks: LiveKeeper.assemble(deltas), rounds: all('rounds'), events: all('events'), views: all('views'),
    phases: deltas.flatMap((d) => d.phases), fought });
  return { words, pieces: deltas.length, empties, fought, taken };
}

let bad = 0;
for (const [key, seed] of [['normandy-1944', 1], ['prokhorovka-1943', 1]] as const) {
  const was = fight(key, seed, true), now = fight(key, seed, false);
  const same = was.words === now.words && now.empties === 0 && was.empties > 0 && now.taken > 0 && now.taken === was.taken;
  if (!same) bad++;
  console.log(`${key}: ${now.fought.toFixed(1)} s fought (orders taken: ${now.taken}) in ${now.pieces} pieces, ${now.empties} empty; before, ${was.empties} of ${was.pieces}; ${was.words === now.words ? 'the same battle to the letter' : 'NOT THE SAME BATTLE'} (${(now.words.length / 1048576).toFixed(1)} MB)`);
}
process.exit(bad ? 1 : 0);
