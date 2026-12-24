// tc.Speed.TreesEven (the 3D game's campaign map): when the woods turn for the month (autumn, winter, spring), their
// 128 squares are planted again a few a frame (tc.Speed.TreesSpread, 6 ms a frame). How many went in a frame came from
// what a square's planting had cost on average, the far and the empty squares among them, while the squares in sight
// go first and are the dearest; and a square in sight is handed whole to the draw thread at the frame's end, which was
// never counted. On the Mac's campaign logs of 23 December 2026 the frames after a month's end took 60 to 90 ms, five
// to nine in a row. Now the squares go one at a time while the frame's ms last, the planting by the clock and what
// comes after it by the square's points. Held here: the rule itself, on the Mac's own figures, and that the 3D game's
// source is that rule, keeps the old one under the switch, and makes a picture wait for the turn.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const table = readFileSync(`${source}/Campaign/CampaignMapActor.cpp`, 'utf8');
const head = readFileSync(`${source}/Campaign/CampaignMapActor.h`, 'utf8');
const speed = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');

interface Square { plantMs: number; points: number; inSight: boolean }
const msAPointAfter = 0.00008; // (as PlantTreesDue has it)
/** What a square costs its frame in all: its planting, and for a square in sight what comes after it. */
const costOf = (square: Square): number => square.plantMs + (square.inSight ? square.points * msAPointAfter : 0);

/** The new rule: squares in their order, one at a time while the frame's ms last; one always. The squares of each frame. */
const even = (squares: Square[], frameMs: number): Square[][] => {
  const frames: Square[][] = [];
  for (let next = 0; next < squares.length;) {
    const frame: Square[] = [];
    let clock = 0, after = 0;
    while (next < squares.length && (frame.length === 0 || clock + after < frameMs)) {
      const square = squares[next++];
      frame.push(square);
      clock += square.plantMs;
      if (square.inSight) after += square.points * msAPointAfter;
    }
    frames.push(frame);
  }
  return frames;
};

/** The old rule: so many squares a frame as the average planting of the frame before allows (it began each turn at the last turn's average). */
const byAverage = (squares: Square[], frameMs: number, average: number): Square[][] => {
  const frames: Square[][] = [];
  for (let next = 0; next < squares.length;) {
    const picked = Math.min(Math.max(Math.floor(frameMs / Math.max(average, 0.02)), 1), squares.length - next);
    const frame = squares.slice(next, next + picked);
    next += picked;
    average = 0.5 * average + 0.5 * (frame.reduce((sum, square) => sum + square.plantMs, 0) / picked);
    frames.push(frame);
  }
  return frames;
};

// The Mac's figures (campaign logs of 23 December 2026): 128 squares; the 25 in sight stand with about 26 thousand
// points each and take about 1.2 ms to plant; the rest are out of sight and cheaper; the last turn ended at 0.39 ms a square.
const woods: Square[] = [
  ...Array.from({ length: 25 }, (): Square => ({ plantMs: 1.2, points: 26000, inSight: true })),
  ...Array.from({ length: 103 }, (_, k): Square => ({ plantMs: k % 3 === 0 ? 0.9 : 0.25, points: k % 3 === 0 ? 20000 : 4000, inSight: false })),
];
const worst = (frames: Square[][]): number => Math.max(...frames.map((frame) => frame.reduce((sum, square) => sum + costOf(square), 0)));

describe('the woods\' turn for the month, a square at a time', () => {
  it('plants every square once, in its order, and never fewer than one a frame', () => {
    for (const frameMs of [0.5, 2, 6, 20, 1000]) {
      const frames = even(woods, frameMs);
      expect(frames.flat()).toEqual(woods);
      expect(frames.every((frame) => frame.length >= 1)).toBe(true);
    }
    expect(even(woods, 1000)).toHaveLength(1); // (ms enough: all in one frame)
    expect(even([], 6)).toHaveLength(0);
  });

  it('keeps a frame within its ms but for the last square taken', () => {
    for (const frameMs of [2, 6, 12]) {
      for (const frame of even(woods, frameMs)) {
        const before = frame.slice(0, -1).reduce((sum, square) => sum + costOf(square), 0);
        expect(before).toBeLessThan(frameMs);
      }
    }
  });

  it('takes the Mac\'s frames of the turn from over 40 ms to under 10', () => {
    const old = byAverage(woods, 6, 0.39);
    expect(old[0].length).toBe(15); // (as the logs have it: 13 to 25 squares in the first frames)
    expect(worst(old)).toBeGreaterThan(40);
    const now = even(woods, 6);
    expect(now[0].length).toBe(2);
    expect(worst(now)).toBeLessThan(10);
    // The squares in sight are all planted within a quarter of a second at 50 frames a second, and the whole turn within a second.
    const lastInSight = now.findIndex((frame) => frame.includes(woods[24]));
    expect(lastInSight).toBeLessThan(13);
    expect(now.length).toBeLessThan(50);
  });

  it('is the rule in the 3D game\'s source, with the old one kept under the switch', () => {
    const a = table.indexOf('void ACampaignMapActor::PlantTreesDue(');
    expect(a).toBeGreaterThan(-1);
    const plant = table.slice(a, table.indexOf('\n}\n', a));
    expect(plant).toContain('if (FrameMs > 0.0 && TheaterSpeed::TreesEven())');
    expect(plant).toContain('const double MsAPointAfter = 0.00008;');
    expect(plant).toContain('while (Picked < TreesDue.Num() && (Picked == 0 || (FPlatformTime::Seconds() - Started) * 1000.0 + After < FrameMs))');
    expect(plant).toContain('const int32 Next = TreesDue[Picked++];');
    expect(plant).toContain('BuildTrees(&OneSquare);');
    // (only a square in sight has anything come after its planting: one put away is not handed to the draw thread)
    expect(plant).toContain('if (TreesShown.IsValidIndex(Next) && TreesShown[Next] && TreeMeshes.IsValidIndex(Next) && TreeMeshes[Next])');
    expect(plant).toContain('After += (Its ? Its->ProcVertexBuffer.Num() : 0) * MsAPointAfter;');
    // The old rule, as it was.
    expect(plant).toContain('Picked = FrameMs > 0.0 ? FMath::Clamp(FMath::FloorToInt32(FrameMs / FMath::Max(static_cast<double>(TreeSquareMs), 0.02)), 1, TreesDue.Num()) : TreesDue.Num();');
    expect(plant).toContain('BuildTrees(&Squares);');
    // Either way what was planted leaves the list, and the squares in sight go first.
    expect(plant.indexOf('TreesDue.RemoveAt(0, Picked);')).toBeGreaterThan(plant.indexOf('BuildTrees(&Squares);'));
    expect(plant.indexOf('TreesDue.Sort(')).toBeLessThan(plant.indexOf('TheaterSpeed::TreesEven()'));
    expect(speed).toContain('TEXT("tc.Speed.TreesEven"), 1,');
    expect(speed).toContain('bool TreesEven()\n\t{\n\t\treturn CVarTreesEven.GetValueOnGameThread() != 0;\n\t}');
  });

  it('makes a picture and a look step wait for the turn', () => {
    expect(head).toContain('bool AreFineSheetsComing() const { return bFineSheetsComing || bLandTilesComing || bSquaresComing || FogAsideBuilding.IsValid() || SkyAsideBuilding.IsValid() || TreesDue.Num() > 0; }');
  });
});
