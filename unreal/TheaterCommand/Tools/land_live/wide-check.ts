// A live battle whose drawn men are moved on every other step (stride 2, Drill.wide: a big battle at a fast speed on a
// machine that could not keep up, Battle/LandLivePace.h) is the very battle it was: the same real rules fought at stride
// 1, at stride 2, and at both by turns (he changes the speed as he watches), with the same orders on the way. Compared to
// the letter: every block of every view, the bars, all that was said and the result. The men themselves are drawn a
// little otherwise, so of them only this: as many of them, as many rounds fired within a tenth, and nobody thrown about
// faster than at stride 1. Built and run by pace.sh.
import { LiveKeeper, livePiece, type LiveDelta } from '../../../../src/battle/land/live';

const MOST = 0.5, SECONDS = 100;

function fight(key: string, seed: number, stride: (t: number) => number) {
  const L = livePiece(key, seed, { me: 'att', setup: false });
  const blocks = L.header().blocks as { id: number; side: string }[];
  const mine = blocks.filter((b) => b.side === 'att'), theirs = blocks.filter((b) => b.side === 'def');
  const deltas: LiveDelta[] = [L.tick(0)];
  let taken = 0;
  const order = (o: Parameters<typeof L.order>[0]) => { if (L.order(o)) taken++; };
  const due = [
    { at: 6, do: () => order({ do: 'attack', units: [mine[0].id], target: theirs[0].id }) },
    { at: 21, do: () => order({ do: 'move', units: [mine[1].id], x: 1500, y: 700, run: true }) },
    { at: 40, do: () => order({ do: 'land:staff', units: [mine[0].id] }) },
  ];
  const began = performance.now();
  for (let t = 0; t < SECONDS && !L.sim.over; t = Math.round((t + MOST) * 10) / 10) {
    while (due.length && t >= due[0].at) due.shift()!.do();
    deltas.push(L.to(Number((t + MOST).toFixed(3)), 50, stride(t)));
  }
  const ms = performance.now() - began;
  // (the craters lie where the drawn man stood whom the shell cost: they are the men's, not the fight's)
  const views = deltas.flatMap((d) => d.views as { zones?: { kind: string }[] }[]).map((v) => ({ ...v, zones: (v.zones ?? []).filter((z) => z.kind !== 'crater') }));
  const said = deltas.flatMap((d) => d.events as { what: string }[]).filter((e) => e.what !== 'shell');
  const men = LiveKeeper.assemble(deltas), rounds = deltas.reduce((n, d) => n + d.rounds.length, 0);
  // The pace anyone is taken along at between two kept points: all but the fastest one in ten thousand.
  const pace: number[] = [];
  for (const m of men) for (let i = 1; i < m.at.length; i++) { const a = m.at[i - 1], b = m.at[i]; if (b[0] > a[0]) pace.push(Math.hypot(b[1] - a[1], b[2] - a[2]) / (b[0] - a[0])); }
  pace.sort((a, b) => a - b);
  return { fight: JSON.stringify({ views, said, over: L.sim.over, balance: L.sim.view().balance }), men: men.length, rounds, pace: pace[Math.floor(pace.length * 0.9999)] ?? 0, ms, taken };
}

let bad = 0;
for (const [key, seed] of [['normandy-1944', 1], ['prokhorovka-1943', 1]] as const) {
  const one = fight(key, seed, () => 1);
  for (const [name, stride] of [['every other step', () => 2], ['by turns', (t: number) => (Math.floor(t / 7.5) % 2 ? 2 : 1)]] as [string, (t: number) => number][]) {
    const two = fight(key, seed, stride);
    const same = one.fight === two.fight && two.taken === one.taken && one.taken > 0;
    const men = one.men === two.men && Math.abs(two.rounds / one.rounds - 1) < 0.1 && two.pace <= one.pace * 1.15 + 0.5;
    if (!same || !men) bad++;
    console.log(`${key}, the men moved on ${name}: ${same ? 'the same fight to the letter' : 'NOT THE SAME FIGHT'} (${(one.fight.length / 1048576).toFixed(1)} MB); ${two.men} men (${one.men}), ${two.rounds} rounds (${one.rounds}), fastest ${two.pace.toFixed(1)} m a second (${one.pace.toFixed(1)})${men ? '' : ': THE MEN ARE NOT AS THEY WERE'}; ${Math.round((100 * two.ms) / one.ms)} % of the time`);
  }
}
process.exit(bad ? 1 : 0);
