// Release 2: a picture step file that ends a month while armies still wait presses END THE MONTH twice.
//
// Since the smooth month end (tc.UI.SmoothMonth; Brian, 16 December 2026: "right now its very choppy, clunky") the
// first press with armies waiting ends nothing: it arms a nudge on END THE MONTH itself ("10 ARMIES WAIT", "without
// orders. ENTER again ends the month, TAB shows them.") and only a second press ends the month. A run of steps
// (-TheaterSteps) is asked as the player is: only the photographer's own pictures mark a run as scripted. The Mac run
// of 22 December 2026 showed it on French months, and four of the campaign's step files (HOLD THIS LINE, DISPATCHES,
// several armies in one order, the towns' standing tags) still ended their German September with one press, so every
// picture after it would have shown September and proved nothing of the month that followed.
//
// 1. Why: the controller asks unless the run is scripted, and the step player never marks its run so.
// 2. Germany's September 1939 has armies that wait, so those four files press twice, one step after the other. The
//    close looks at Vienna and Northumbria, which no Mac picture has shown yet, come before that month end, so that
//    nothing of the new month can lie over them.
//    (The same file no longer presses the Screen size row on OPTIONS: no step can reach that row, so the other two
//    sizes are asked for by the launch word, and a picture run starts at the size its own options file last kept.)
// 3. Sweden at peace has none in its first four months, so the files that play Sweden's months press once a month.
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${f}`, import.meta.url), 'utf8') as string;
const steps = (name: string): string[] => src(`Tools/map_feel/${name}.steps.txt`).split('\n').filter((l) => l.trim() && !l.startsWith('#'));
type Round = { bright: number; quiet: number };
type Door = { level: string; depth: string };
const TC = (globalThis as unknown as { TC: {
  starts: () => Door;
  start: (o: Record<string, unknown>) => unknown;
  view: () => { date: string; round: Round };
  endMonth: () => unknown;
} }).TC;
function begin(nation: string): { date: string; round: Round } {
  const door = TC.starts();
  TC.start({ human: nation, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth });
  return TC.view();
}

describe('the month end asks a run of steps as it asks the player', () => {
  const pc = src('Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
  const player = src('Source/TheaterCommand/Campaign/CampaignStepPlayer.cpp');
  const photographer = src('Source/TheaterCommand/Campaign/CampaignPhotographer.cpp');

  it('asks unless the run is scripted, and counts the armies that still wait', () => {
    expect(pc).toContain('else if ((!bScripted || (IsSmoothMonthStyle() && FParse::Param(FCommandLine::Get(), TEXT("TheaterMonthNudge")))) && bAskAtMonthsEnd && EndAskedTurn != Session->GetView().Turn)');
    expect(pc).toContain('const int32 Idle = Session->GetView().Round.Bright;');
    expect(pc).toContain('EndNudgeSince = FPlatformTime::Seconds();');
  });

  it('a step file is not such a run: its end-month is the player\'s own press', () => {
    expect(photographer).toContain('Controller->SetScripted(true);');
    expect(player).not.toContain('SetScripted(');
    expect(player).toMatch(/else if \(Verb == TEXT\("end-month"\)\)\s*\{\s*bMonth = true;\s*Player\.EndMonth\(\);/);
  });

  it('the second press comes after the nudge\'s deaf half second: a month-end step settles for 2.5 seconds', () => {
    expect(pc).toContain('if (FPlatformTime::Seconds() - EndNudgeSince < 0.5)');
    expect(player).toContain('const float Settle = bMonth ? 2.5f :');
  });
});

describe('the step files that end a German month press twice', () => {
  it('Germany, September 1939, has armies that wait', () => {
    const v = begin('GER');
    expect(v.date).toBe('September 1939');
    expect(v.round.bright).toBeGreaterThan(0);
  }, 120_000);

  for (const name of ['holdorder', 'dispatchlog', 'grouporder', 'standing']) {
    it(`${name}: Germany's month, two presses one after the other`, () => {
      const list = steps(name);
      expect(list[0]).toBe('start\tGER 1939-09 seed 1');
      const at = list.map((l, i) => (l === 'end-month' ? i : -1)).filter((i) => i >= 0);
      expect(at.length).toBe(2);
      expect(at[1]).toBe(at[0] + 1);
      // and the notes say which picture shows the nudge and which the new month
      expect(src(`Tools/map_feel/${name}.steps.txt`)).toMatch(/ARMIES WAIT" and under it "without orders\. ENTER again ends the\n# month, TAB shows them\."/);
    });
  }
});

describe('the two towns whose tags met an airfield\'s badge are looked at before the month ends', () => {
  it('standing: Vienna, Northumbria, then the two presses, then Germany from high up', () => {
    const list = steps('standing');
    const at = (step: string): number => list.indexOf(step);
    expect(at('look-at\tVienna near')).toBeGreaterThan(0);
    expect(at('look-at\tNorthumbria near')).toBe(at('look-at\tVienna near') + 1);
    expect(at('end-month')).toBe(at('look-at\tNorthumbria near') + 1);
    expect(list.slice(-3)).toEqual(['end-month', 'end-month', 'look-at\tBerlin far']);
  });

  it('standing: no step tries the Screen size row, which no step can reach; the sizes are asked by the launch word', () => {
    const list = steps('standing');
    expect(list.filter((l) => /^(press|scroll-to)\t/.test(l))).toEqual([]);
    const file = src('Tools/map_feel/standing.steps.txt');
    expect(file).toContain('Start it with -TheaterScreenSize=medium');
    expect(file).toContain('the same file once more with -TheaterScreenSize=small, and with =large');
    // why: a run that takes pictures keeps its own options, and reads the size kept there unless the launch word names one
    const pc = src('Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
    expect(pc).toContain('bPictures ? TEXT("options-pictures.json") : TEXT("options.json")');
    expect(pc).toContain('if (Kept->TryGetNumberField(TEXT("screenSize"), Number) && !FCString::Strifind(FCommandLine::Get(), TEXT("TheaterScreenSize=")))');
  });
});

describe('the step files that play Sweden\'s months press once a month', () => {
  it('Sweden at peace has no army that waits from September to December 1939', () => {
    let v = begin('SWE');
    expect(v.round.bright).toBe(0);
    for (const month of ['October 1939', 'November 1939', 'December 1939']) {
      TC.endMonth();
      v = TC.view();
      expect(v.date).toBe(month);
      expect(v.round.bright, month).toBe(0);
    }
  }, 300_000);

  it('moments: four months, four presses, none doubled', () => {
    const list = steps('moments');
    expect(list[0]).toBe('start\tSWE 1939-09 seed 1');
    expect(list.filter((l) => l === 'end-month').length).toBe(4);
    expect(list.join('\n')).toContain('end-month\nend-month\nend-month'); // (November, December and January: three quiet presses in a row, each its own month)
  });
});
