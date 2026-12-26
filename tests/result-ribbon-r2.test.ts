// A battle's result on the map (release 2, tc.UI.ResultRibbon; Brian, 16 December 2026, of the campaign: "very
// choppy, clunky, and hard to navigate and get really immersed in it"; the campaign audit's G5, "the battle result
// appears on the map").
//
// Every attack ended on a card that held the screen until a key put it down. With the switch on, after SEND THEM IN
// the card puts itself down and the result stands as a ribbon at the top of the map, on the strip the month's big
// moments use. It is the 3D game's own: the rules answer an attack as before and nothing of it goes into a save, so
// there is nothing to play here. What this file holds is the screen code's own text: the switch and its row, that
// the ribbon tells the same result the card told, that the card and the sentence are kept (K, DISPATCHES), that
// Enter, Esc and Space put the ribbon away and go no further, that a battle fought by hand keeps its card, and that
// a run that takes pictures keeps the card unless it asks. The Mac's pictures
// (Tools/map_feel/resultribbon.steps.txt) are its real test.
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';

const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${f}`, import.meta.url), 'utf8') as string;
const pc = src('Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
const head = src('Source/TheaterCommand/Campaign/CampaignPlayerController.h');
const hud = src('Source/TheaterCommand/Campaign/CampaignHUD.cpp');
const player = src('Source/TheaterCommand/Campaign/CampaignStepPlayer.cpp');
const ship = src('Source/TheaterCommand/Release2Ship.cpp');
const steps = src('Tools/map_feel/resultribbon.steps.txt');

/** The body of one function of the controller, from its opening line to the next function's. */
function body(name: string): string {
  const from = pc.indexOf(`\n${name}\n{`);
  expect(from, name).toBeGreaterThan(0);
  const to = pc.indexOf('\n}\n', from);
  return pc.slice(from, to);
}
const count = (text: string, piece: string): number => text.split(piece).length - 1;

describe('a battle\'s result on the map', () => {
  it('has its switch, ON on the ship list with an Options row, and a flag for a run', () => {
    expect(ship).toMatch(/\{ TEXT\("resultribbon"\), EKind::Variable, TEXT\("Map: a battle's result on the map"\), TEXT\("[^"]+"\), TEXT\("tc\.UI\.ResultRibbon"\), true,/);
    // (its row follows the joint order's and comes before the looks' rows, as every campaign screen row does)
    expect(ship.indexOf('TEXT("resultribbon")')).toBeGreaterThan(ship.indexOf('TEXT("grouporder")'));
    expect(ship.indexOf('TEXT("resultribbon")')).toBeLessThan(ship.indexOf('TEXT("nightraid")'));
    expect(pc).toContain('TEXT("tc.UI.ResultRibbon"), 0,');
    expect(body('bool ACampaignPlayerController::IsResultRibbonStyle()')).toContain('FParse::Param(FCommandLine::Get(), TEXT("TheaterResultRibbon"))');
    expect(head).toContain('static bool IsResultRibbonStyle();');
  });

  it('is told once the battle is fought and shown: sent in, not fought by hand, on the banner\'s strip, and in a picture run only when asked', () => {
    // (told by TellFight: at once, or where tc.Map.TrueFight shows the battle on the map, when that is decided)
    const after = body('void ACampaignPlayerController::AfterFight(int32 RegionId, bool bMarch, bool bStorm, bool bSally, const FAttackResult& Result)');
    const fight = body('void ACampaignPlayerController::TellFight(int32 RegionId, bool bMarch, bool bStorm, bool bSally, const FAttackResult& Result, bool bSeen)');
    const told = fight.indexOf('ShowResultRibbon(');
    expect(told).toBeGreaterThan(0);
    // (after the card has its result, the table has been repainted and the corps that followed up are in hand)
    expect(told).toBeGreaterThan(fight.indexOf('FaceOff.bResolved = true;'));
    expect(told).toBeGreaterThan(fight.indexOf('FaceOff.ResultDetail = FText::FromString(Outcome'));
    expect(told).toBeGreaterThan(fight.indexOf('ShowWar(Session->GetView(), Result.Moved, nullptr, true);\n\tif (Result.Moved.Num() > 0)'));
    expect(fight).toContain('if (IsResultRibbonStyle() && IsMomentBannerStyle() && !bOwnFight && (!bScripted || bRibbonAsked))');
    expect(fight).toContain('static const bool bRibbonAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterResultRibbon"));');
    // (won as the victory's sound has it, and a town stormed)
    expect(fight).toContain('ShowResultRibbon(Result.bTaken || Result.bSiege || Result.bFell);');
    expect(count(pc, 'ShowResultRibbon(')).toBe(2); // (the one call, and the function)
    // An attack refused, or a march that met no fight, tells no result: those leave the function before it.
    expect(after.indexOf('if (!Result.bFought)')).toBeGreaterThan(0);
    expect(after.indexOf('if (!Result.bFought)')).toBeLessThan(after.indexOf('TellFight(RegionId, bMarch, bStorm, bSally, Result, false);'));
    expect(after).not.toContain('ShowResultRibbon(');
  });

  it('a battle he fought himself keeps its card', () => {
    const back = body('void ACampaignPlayerController::LiveHandBack(int32 RegionId, const TArray<int32>& CorpsIds, double TicketSeed, const FString& ResultJson)');
    expect(back).toMatch(/bOwnFight = true;[^\n]*\n\tAfterFight\(RegionId, false, false, false, Result\);\n\tbOwnFight = false;/);
    expect(count(pc, 'bOwnFight = true;')).toBe(1);
    expect(head).toContain('bool bOwnFight = false;');
  });

  it('the ribbon says what the card said: the result and the place, the outcome and its price, under the winner\'s flag', () => {
    const show = body('void ACampaignPlayerController::ShowResultRibbon(bool bWon)');
    expect(show).toContain('if (!Session || !Map.IsValid() || !FaceOff.bVisible || !FaceOff.bResolved)');
    expect(show).toContain('const FString Title = FaceOff.ResultTitle.ToString();');
    expect(show).toContain('const FString Detail = FaceOff.ResultDetail.ToString().Replace(TEXT("  "), TEXT(" "));');
    expect(show).toContain('Strip.Head = (Where.IsEmpty() ? Title : Title + TEXT(" at ") + Where).ToUpper();');
    expect(show).toContain('Strip.Line = Detail;');
    expect(show).toContain('Strip.Tag = bWon ? FaceOff.OurTag : FaceOff.TheirTag;');
    expect(show).toContain('Strip.bGood = bWon;');
    expect(show).toContain('Strip.Region = FaceOff.Region;');
    expect(show).toContain('Strip.bResult = true;');
    expect(head).toContain('bool bResult = false;');
    // One ribbon at a time, and at once: a new battle's takes the place of the last one's and goes before the month's moments.
    expect(show.indexOf('MomentBanners.RemoveAll([](const FMomentBanner& Old) { return Old.bResult; });')).toBeGreaterThan(0);
    expect(show.indexOf('MomentBanners.Insert(Strip, 0);')).toBeGreaterThan(show.indexOf('MomentBanners.RemoveAll('));
    expect(show).toContain('MomentBannerAge = 0.0f;');
  });

  it('puts the card down as CONTINUE did: the march plays on, a moment that is due begins, and no second smoke', () => {
    const show = body('void ACampaignPlayerController::ShowResultRibbon(bool bWon)');
    expect(show).toContain('BattleMusicUntil = FPlatformTime::Seconds() + 6.0;');
    expect(show).toMatch(/const bool bMoment = bMomentDue;\n\tbMomentDue = false;\n\tFaceOff\.bVisible = false;\n\tif \(bMoment\)\n\t\{\n\t\tStartMoment\(FaceOff\.Region\);/);
    expect(show).not.toContain('AddBattleSmoke'); // (AfterFight has just raised it)
    expect(show).not.toContain('CloseFaceOff()');
    // The card's own CONTINUE is as it was.
    const close = body('void ACampaignPlayerController::CloseFaceOff()');
    expect(close).toContain('Map->AddBattleSmoke(FaceOff.Region);');
    expect(close).not.toContain('ResultRibbon');
  });

  it('keeps the whole card for K and the sentence for DISPATCHES', () => {
    const show = body('void ACampaignPlayerController::ShowResultRibbon(bool bWon)');
    expect(show.indexOf('ResultCard = FaceOff;')).toBeGreaterThan(0);
    expect(show.indexOf('ResultCard = FaceOff;')).toBeLessThan(show.indexOf('FaceOff.bVisible = false;'));
    expect(show).toContain('Kept.Text = (Where.IsEmpty() ? Title : Title + TEXT(" at ") + Where) + TEXT(". ") + Detail;');
    expect(show).toContain('Kept.When = ResultWhen;');
    expect(show).toMatch(/if \(KeptNotices\.Num\(\) > 30\)\s*\{\s*KeptNotices\.RemoveAt\(0\);/);
    const key = body('void ACampaignPlayerController::KeyMoment()');
    expect(key).toMatch(/if \(Pressed\.bResult\)\n\t\{[^}]*if \(ResultCard\.bResolved && !IsCardUp\(\)\)\n\t\t\{\n\t\t\tFaceOff = ResultCard;\n\t\t\tFaceOff\.bVisible = true;\n\t\t\tFaceOffSince = FPlatformTime::Seconds\(\);/);
    // (before the film, the full card and the year's card of the month's moments, which a result has none of)
    expect(key.indexOf('if (Pressed.bResult)')).toBeLessThan(key.indexOf('else if (Pressed.Film.Num() > 0)'));
    // The strip names its keys.
    const keys = body('FString ACampaignPlayerController::GetMomentBannerKeys() const');
    expect(keys).toContain('if (Moment->bResult)');
    expect(keys).toContain('TEXT("K  \\u00B7  THE BATTLE\'S CARD      G  \\u00B7  GO THERE      ENTER  \\u00B7  CARRY ON")');
    expect(keys).toContain('TEXT("K  \\u00B7  THE BATTLE\'S CARD      ENTER  \\u00B7  CARRY ON")');
    // A war left or begun forgets the card with the banners.
    expect(body('void ACampaignPlayerController::ForgetMoments()')).toContain('ResultCard = FFaceOff();');
  });

  it('Enter, Esc and Space put the ribbon away and go no further: no month is ended by the key that used to press CONTINUE', () => {
    const away = body('bool ACampaignPlayerController::PutAwayResult()');
    expect(away).toMatch(/if \(!IsResultUp\(\)\)\n\t\{\n\t\treturn false;/);
    expect(away).toContain('MomentBanners.RemoveAt(0);');
    expect(away).toContain('MomentBannerLast = MomentBanners[0];'); // (K just after it still opens the card)
    expect(away).toContain('KeyShutAt = FPlatformTime::Seconds();'); // (and the map's own Enter waits its half second)
    expect(body('bool ACampaignPlayerController::IsResultUp() const')).toMatch(/const FMomentBanner\* Moment = GetMomentBanner\(\);\n\treturn Moment && Moment->bResult;/);
    for (const name of ['EnterKey', 'EscapeKey', 'SpaceKey']) {
      const key = body(`void ACampaignPlayerController::${name}()`);
      const put = key.indexOf('if (PutAwayResult())\n\t{\n\t\treturn;');
      expect(put, name).toBeGreaterThan(0);
      expect(put, name).toBeGreaterThan(key.indexOf('if (IsAnswering())')); // (an order still being answered takes no key at all)
      // ...and before the key does anything of its own
      for (const own of ['EndMonth();', 'Escape();', 'SpaceBar();']) {
        if (key.includes(own)) expect(put, name).toBeLessThan(key.indexOf(own));
      }
    }
    expect(count(pc, 'PutAwayResult()')).toBe(4); // (the three keys and the function)
    // A step of a picture run that presses Enter over a ribbon waits for no month.
    expect(player).toContain('bMonth = !Player.IsTableBusy() && !Player.GetEndAsk().bVisible && !Player.IsResultUp(); Player.PressEnter();');
  });

  it('a result not read before the month\'s end is not told in the next, and it has no second sound', () => {
    const tick = body('void ACampaignPlayerController::TickMoments(float DeltaTime)');
    expect(tick).toMatch(/if \(MomentBanners\[0\]\.bResult\)\n\t\{\n\t\tconst FCampaignSession\* Teller = GetSession\(\);\n\t\tif \(bMonthTurning \|\| !Teller \|\| Teller->GetView\(\)\.Date != ResultWhen\)\n\t\t\{\n\t\t\tMomentBanners\.RemoveAt\(0\);/);
    expect(tick.indexOf('if (MomentBanners[0].bResult)')).toBeLessThan(tick.indexOf('if (!IsMomentBannerFree())'));
    expect(tick).toContain('if (MomentBannerAge <= 0.0f && !MomentBanners[0].bResult)');
  });

  it('needs no new screen code: the strip is the moment banner\'s, drawn from what the controller holds', () => {
    expect(hud).not.toContain('ResultRibbon');
    expect(hud).not.toContain('bResult');
    expect(hud).toContain('Controller->GetMomentBanner() ? EVisibility::HitTestInvisible : EVisibility::Collapsed'); // (no click falls on it)
  });

  it('says so in the Guide, where SEND THEM IN is said', () => {
    const guide = body('void ACampaignPlayerController::OpenHowToPlay()');
    const at = guide.indexOf('if (IsResultRibbonStyle() && IsMomentBannerStyle())');
    expect(at).toBeGreaterThan(guide.indexOf('Add(TEXT("ATTACKING"),'));
    expect(at).toBeLessThan(guide.indexOf('Add(TEXT("WAR AND PEACE"),'));
    // (the sentence it follows is still there to be found: once where it is written, twice where it is replaced)
    expect(guide).toContain('SEND THEM IN fights it, CALL IT OFF does not.');
    expect(guide.split('then order them as the battle runs.\\n').length - 1).toBe(3);
    expect(guide).toContain('Once it is fought, the smoke rises where they fought and a ribbon at the top of the map says who won and what it cost. K opens the battle\'s whole card again, and Enter puts the ribbon away.');
  });

  it('has steps for the Mac\'s pictures: a win, the card again, a loss, Enter that ends no month, one ribbon at a time, DISPATCHES', () => {
    const lines = steps.split('\n').filter((l) => l && !l.startsWith('#'));
    expect(lines.length).toBe(22);
    expect(lines[0]).toBe('start\tGER 1939-09 seed 1');
    expect(lines.filter((l) => l === 'press\tSEND THEM IN').length).toBe(4);
    expect(lines).toContain('key\tk');
    expect(lines).toContain('press\tCONTINUE');
    expect(lines).toContain('key\tenter');
    expect(lines).toContain('key\tj');
    expect(lines[lines.length - 1]).toBe('open-page\tguide');
    expect(steps).toContain('-TheaterResultRibbon');
  });
});
