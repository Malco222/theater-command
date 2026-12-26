// DISPATCHES, the last notices to read again (release 2, tc.UI.DispatchLog; the campaign audit's feedback find: a
// notice stands a few seconds at the top of the map and is gone for good).
//
// It is the 3D game's own: no rule is asked and nothing goes into a save, so there is nothing of it to play here.
// What this file can hold is the screen code's own text: the switch and its row on the ship list, the key, the MENU's
// row, the page's words, and that a notice is kept whether or not the switch is on. The Mac's pictures
// (Tools/map_feel/dispatchlog.steps.txt) are its real test.
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';

const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${f}`, import.meta.url), 'utf8') as string;
const pc = src('Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
const head = src('Source/TheaterCommand/Campaign/CampaignPlayerController.h');
const hud = src('Source/TheaterCommand/Campaign/CampaignHUD.cpp');
const steps = src('Source/TheaterCommand/Campaign/CampaignStepPlayer.cpp');
const ship = src('Source/TheaterCommand/Release2Ship.cpp');

/** The body of one function of the controller, from its opening line to the next function's. */
function body(name: string): string {
  const from = pc.indexOf(`\n${name}\n{`);
  expect(from, name).toBeGreaterThan(0);
  const to = pc.indexOf('\n}\n', from);
  return pc.slice(from, to);
}

describe('DISPATCHES: the last notices can be read again', () => {
  it('has its switch, ON on the ship list with an Options row, and a flag for a run', () => {
    expect(ship).toMatch(/\{ TEXT\("dispatchlog"\), EKind::Variable, TEXT\("Map: DISPATCHES, the last notices to read again"\), TEXT\("[^"]+"\), TEXT\("tc\.UI\.DispatchLog"\), true,/);
    expect(pc).toContain('TEXT("tc.UI.DispatchLog"), 0,');
    expect(pc).toContain('FParse::Param(FCommandLine::Get(), TEXT("TheaterDispatchLog"))');
  });

  it('keeps every notice as it is said, switch or no switch: the last thirty, one said twice running once, each with its month', () => {
    const notify = body('void ACampaignPlayerController::Notify(const FString& Text, double Seconds)');
    expect(notify).not.toContain('IsDispatchLogStyle');
    expect(notify).toContain('if (!Text.IsEmpty() && (KeptNotices.Num() == 0 || KeptNotices.Last().Text != Text))');
    expect(notify).toContain('Kept.When = Teller ? Teller->GetView().Date : FString();');
    expect(notify).toMatch(/if \(KeptNotices\.Num\(\) > 30\)\s*\{\s*KeptNotices\.RemoveAt\(0\);/);
    // A new war, or one opened from a save, starts its own: the opening line is its first.
    const enter = body('void ACampaignPlayerController::EnterCampaign()');
    expect(enter.indexOf('KeptNotices.Reset();')).toBeGreaterThan(0);
    expect(enter.indexOf('KeptNotices.Reset();')).toBeLessThan(enter.indexOf('TEXT("%s. You lead %s.%s")'));
  });

  it('opens on J and from the MENU, only with the switch on, and the same press puts it away', () => {
    expect(pc).toContain('InputComponent->BindKey(EKeys::J, IE_Pressed, this, &ACampaignPlayerController::OpenDispatches);');
    // No other hand is on that key.
    expect(pc.split('BindKey(EKeys::J,').length - 1).toBe(1);
    const open = body('void ACampaignPlayerController::OpenDispatches()');
    // The switch is asked before anything is touched: with it off the key ends no newsreel and closes no page.
    expect(open.indexOf('if (!IsDispatchLogStyle())')).toBeGreaterThan(0);
    expect(open.indexOf('if (!IsDispatchLogStyle())')).toBeLessThan(open.indexOf('EndNewsreel();'));
    expect(open).toMatch(/if \(Document\.bValid && Document\.Title == TEXT\("Dispatches"\)\)\s*\{\s*CloseDocument\(\);\s*return;/);
    expect(hud).toContain('SlimRow(3, TEXT("DISPATCHES"), TEXT("J"), TEXT("What your staff has told you lately at the top of the map, newest first: a notice stands there only a few seconds. (J)"), [this]() { Controller->OpenDispatches(); })');
    expect(hud).toContain('.Visibility_Lambda([]() { return ACampaignPlayerController::IsDispatchLogStyle() ? EVisibility::Visible : EVisibility::Collapsed; })');
  });

  it('is a page of the Guide\'s kind: newest first, a heading for each month, and a word when nothing has been said', () => {
    const open = body('void ACampaignPlayerController::OpenDispatches()');
    expect(open).toContain('Sheet.Title = TEXT("Dispatches");');
    expect(open).toContain('TEXT("What your staff has told you at the top of the map, newest first. The last thirty are kept. Esc, or J again, closes this page.")');
    expect(open).toContain('for (int32 Index = KeptNotices.Num() - 1; Index >= 0; --Index)');
    expect(open).toContain('if (Sheet.Sections.Num() == 0 || Sheet.Sections.Last().Heading != SaidIn)');
    expect(open).toContain('TEXT("Nothing has been said in this war so far. What your staff tells you at the top of the map is kept here as it is said.")');
    expect(open).toContain('Document = Sheet;');
    // No local of it takes the name of a member of the controller (the Mac builds with -Wshadow -Werror): the month's
    // answer is the member Month.
    expect(head).toContain('FMonthResult Month;');
    expect(open).not.toMatch(/\b(const )?FString&? (Month|Document|Page)\b/);
  });

  it('is told in the Guide, and a picture step can open it', () => {
    expect(pc).toContain('Guide.Sections.Last().Body += TEXT("\\nWhat your staff tells you at the top of the map stands only a few seconds: DISPATCHES (J, or in the MENU) keeps the last thirty, newest first.");');
    expect(steps).toContain('else if (Page == TEXT("dispatches")) { Player.OpenDispatches(); }');
    expect(steps).toContain('else if (Key == TEXT("j")) { Player.OpenDispatches(); }');
    const file = src('Tools/map_feel/dispatchlog.steps.txt');
    for (const step of ['key\tj', 'press\tMENU', 'press\tDISPATCHES', 'open-page\tguide']) expect(file, step).toContain(`\n${step}\n`);
  });

  it('each new call of the header is defined once', () => {
    for (const name of ['void ACampaignPlayerController::OpenDispatches()', 'bool ACampaignPlayerController::IsDispatchLogStyle()']) expect(pc.split(`\n${name}\n`).length - 1, name).toBe(1);
    expect(head).toContain('void OpenDispatches();');
    expect(head).toContain('static bool IsDispatchLogStyle();');
    expect(head).toContain('TArray<FKeptNotice> KeptNotices;');
  });
});
