// tc.Speed.RestSpread (the 3D game's campaign map; waste, 26 December 2026). After END MONTH everything on the table but
// the ground and the armies was laid in one frame: 153 ms at the middle on the map of the whole world and 721 at worst
// (the Mac's 143 logs of 24 December), its largest single part about 46. With the switch on it is laid in parts, in the
// same order, as many a frame as fit in about 8 ms, and the rivers are painted once and not twice.
//
// That the finished table is the same, whatever is pressed in between, is played through with these very functions and
// no engine: unreal/TheaterCommand/Tools/rest_spread/run.sh. Here stands what that rests on in the sources: off as it
// comes; every part laid, once; the list of steps, which everything else waits for, is not empty before the last part;
// and what two parts would each do is left to one.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const at = (file: string): string => readFileSync(`${root}/${file}`, 'utf8');
const table = at('Campaign/CampaignPlayerController.cpp');
const header = at('Campaign/CampaignPlayerController.h');
const map = at('Campaign/CampaignMapActor.cpp');
const body = (text: string, owner: string, name: string): string => {
  const a = text.search(new RegExp(`^[\\w:<>*& ]+ ${owner}::${name}\\(`, 'm'));
  expect(a, name).toBeGreaterThan(-1);
  return text.slice(a, text.indexOf('\n}\n', a) + 3);
};
const steps = (name: string): string => body(table, 'ACampaignPlayerController', name);
const laid = (name: string): string => body(map, 'ACampaignMapActor', name);

describe('after END MONTH the table is laid a few parts a frame', () => {
  it('the switch is off as it comes, and is read at every step', () => {
    expect(table).toMatch(/TAutoConsoleVariable<int32> CVarRestSpread\(\s*TEXT\("tc\.Speed\.RestSpread"\), 0,/);
    // (whether it is on, which value the log names, and whether the tour's stops are in it)
    expect(table.match(/CVarRestSpread\.GetValueOnGameThread\(\)/g)).toHaveLength(3);
    expect(table.match(/CVarRestSpread\./g)).toHaveLength(3);
    // (never where pictures are taken by themselves, nor where an order's answer is one frame)
    expect(steps('SpreadsRest')).toContain('return CVarRestSpread.GetValueOnGameThread() != 0 && !bScripted && CVarPictureFirst.GetValueOnGameThread() != 0;');
    expect(at('Release2Ship.cpp')).not.toContain('RestSpread');
  });

  it('with it off, all of the parts in the one step; and each part has its place', () => {
    expect(steps('ShowWarRest')).toMatch(/for \(int32 Part = 0; Part < RestParts; \+\+Part\)\s*\{\s*ShowRestPart\(View, Part\);\s*\}/);
    expect(steps('ShowRestStep')).toMatch(/if \(!SpreadsRest\(\)\)\s*\{[^}]*ShowWarRest\(\*View\);\s*return;/);
    const parts = Number(header.match(/static constexpr int32 RestParts = (\d+);/)?.[1]);
    const cases = [...steps('ShowRestPart').matchAll(/^\tcase (\d+):/gm)].map((found) => Number(found[1]));
    expect(cases).toEqual(Array.from({ length: parts }, (_, part) => part));
    expect(steps('ShowRestPart').match(/^\t\tbreak;/gm)).toHaveLength(parts);
  });

  it('what is left goes to the head of the list, before the save and whatever else waits', () => {
    expect(steps('ShowRestStep')).toContain('Afterwards.Insert(TFunction<void()>([this, Laying]() { ShowRestStep(Laying); }), 0);');
    // (the step is taken off the list before it runs, or it would take off its own next one)
    expect(table).toMatch(/const TFunction<void\(\)> Step = MoveTemp\(Afterwards\[0\]\);\s*Afterwards\.RemoveAt\(0\);\s*Step\(\);/);
    expect(steps('IsAnswering')).toContain('Afterwards.Num() > 0');
  });

  it('the frame in which the borders are drawn is left to them, once', () => {
    const step = steps('ShowRestStep');
    expect(step).toMatch(/if \(RestNext < RestParts && Map\.IsValid\(\) && Map->DrawsBordersNow\(\) && RestWaited != GFrameCounter\)\s*\{[^}]*RestWaited = GFrameCounter;\s*GoOn\(\);\s*return;/);
    // (the step runs before the map is seen to in the same tick, and the map draws them under the same words)
    const tick = steps('PlayerTick');
    expect(tick.indexOf('THEATER_SPEED_SCOPE(AnswerStep);')).toBeGreaterThan(-1);
    expect(tick.indexOf('Map->UpdateForCamera(')).toBeGreaterThan(tick.indexOf('THEATER_SPEED_SCOPE(AnswerStep);'));
    expect(laid('DrawsBordersNow')).toContain('return BordersDue != 0 && GFrameCounter >= BordersDue;');
    expect(laid('UpdateForCamera')).toMatch(/if \(BordersDue != 0 && GFrameCounter >= BordersDue\)\s*\{\s*BordersDue = 0;\s*BuildBorders\(\);/);
  });

  it('a new picture begins at the first part, and an older one\'s step has nothing left to lay', () => {
    expect(steps('ShowWar')).toMatch(/\+\+RestLaying;\s*RestNext = 0;\s*RestStop = INDEX_NONE;\s*if \(bPictureFirst\)\s*\{\s*Later\(\[this, Laying = RestLaying\]\(\) \{ ShowRestStep\(Laying\); \}\);/);
    expect(steps('ShowRestStep')).toMatch(/if \(Laying != RestLaying\)\s*\{\s*return;/);
  });

  it('a stop of the month\'s tour is laid so only with the switch at 2, and lays the war as it stood at that stop', () => {
    // (WatchNextStep takes the stop, LayWatchedStep lays it: with a battle seen being fought there, once that is decided)
    const watch = steps('WatchNextStep') + steps('LayWatchedStep');
    expect(watch).toContain('const bool bRestLater = SpreadsRest() && CVarRestSpread.GetValueOnGameThread() >= 2;');
    expect(watch).toMatch(/ShowWar\(Step\.View, Marches, nullptr, bRestLater\);\s*RestStop = bRestLater \? WatchIndex - 1 : INDEX_NONE;/);
    // (WatchIndex has gone on to the next stop by then)
    expect(watch.indexOf('Month.Steps[WatchIndex++]')).toBeLessThan(watch.indexOf('RestStop ='));
    expect(steps('GetRestView')).toMatch(/if \(Month\.Steps\.IsValidIndex\(RestStop\)\)\s*\{\s*return &Month\.Steps\[RestStop\]\.View;/);
    // (the season's own step reads the same war)
    expect(steps('ShowWar')).toContain('Map->SetSeason(Laid->Turn);');
  });

  it('what belongs together is laid together', () => {
    const works = steps('ShowRestPart').match(/case 6:[\s\S]*?\n\t\}\n/)?.[0] ?? '';
    for (const call of ['ShowWorksGoing(', 'UseAirfields(', 'ShowBuildings(', 'ShowAirfieldSigns(']) expect(works).toContain(call);
  });

  it('the season and the haze leave the rivers\' paints to the part after them', () => {
    expect(laid('TurnRivers')).toContain('!RecolourRiversOrOwe()');
    expect(laid('ShowShroud')).toContain('TheaterSpeed::RiverInks() && RecolourRiversOrOwe()');
    expect(laid('RecolourRiversOrOwe')).toMatch(/if \(GFrameCounter <= InPartsUntil\)\s*\{\s*bRiverInksOwed = true;\s*return true;\s*\}\s*return RecolourRivers\(\);/);
    const order = steps('ShowRestPart');
    expect(order.indexOf('LayRiverInksOwed()')).toBeGreaterThan(order.indexOf('ShowShroud('));
    // (whoever paints or lays them has paid what is owed)
    for (const name of ['RecolourRivers', 'BuildWaterways', 'LayRiverInksOwed']) expect(laid(name)).toContain('bRiverInksOwed = false;');
    // (and if the parts never come, the map does it itself)
    expect(laid('UpdateForCamera')).toMatch(/if \(bRiverInksOwed && GFrameCounter > InPartsUntil\)\s*\{\s*LayRiverInksOwed\(\);/);
    expect(laid('UpdateForCamera')).toContain('if (GFrameCounter > InPartsUntil && LastWorks.Num() > 0 &&');
  });

  it('a month\'s end is told in the log with the switch off as with it on', () => {
    expect(steps('FinishMonth')).toMatch(/MonthLaid = FMonthLaid\(\);\s*MonthLaid\.bOn = !bScripted;\s*ShowWar\(/);
    expect(steps('PlayerTick')).toContain('TellMonthLaid();');
    expect(steps('TellMonthLaid')).toContain('%s laid on the table, tc.Speed.RestSpread %d: the rest of the table in %d frames, the longest %.0f ms (%s %.0f); all of it %d frames, %.0f ms: %s');
  });
});
