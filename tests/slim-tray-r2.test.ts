// Release 2, tc.UI.SlimTray: a slim army card.
//
// Brian, 16 December 2026: "the UI bars are big and hard to see the map some times", "its still very big and
// cluttered". The Mac's pictures of 23 December 2026 showed an army of four corps in hand with its card over two
// thirds of the window: the rows of division cards lay over the very map he must right-click on to send the army.
// The card of his own army now stands slim, a line of corps in place of the division cards, until he asks for them.
//
// 1. It is the card's layout only: the division cards are made as before and only hidden, a corps' plate takes the
//    press its card takes (ToggleCorps), and no order, card or rule is touched.
// 2. What he chose (cards shown or hidden) is kept, and the options file is written as before until he first shows them.
// 3. A step file's run starts with the cards shown and keeps nothing: the step files written before this press
//    buttons on those cards.
// 4. Off, a fleet in hand, or an army only looked at: the card as before.
// The C++ is not compiled here: these read the sources, as the Mac's build will compile them.
import { describe, expect, it } from 'vitest';
// @ts-ignore (node's own module: the test reads the 3D game's sources and a step file from the tree)
import { readFileSync } from 'node:fs';

const root = 'unreal/TheaterCommand/';
const src = (p: string): string => readFileSync(root + p, 'utf8') as string;
const hud = src('Source/TheaterCommand/Campaign/CampaignHUD.cpp');
const controller = src('Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
const controllerH = src('Source/TheaterCommand/Campaign/CampaignPlayerController.h');
const ship = src('Source/TheaterCommand/Release2Ship.cpp');
const shelvesH = src('Source/TheaterCommand/Campaign/CampaignOptionShelves.h');

const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  const b = text.indexOf(to, a + from.length);
  expect(a, from).toBeGreaterThan(-1);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
};
const count = (text: string, piece: string): number => text.split(piece).length - 1;

describe('the switch', () => {
  it('is a console variable that is off until the ship list sets it, with a launch word', () => {
    expect(controller).toMatch(/TAutoConsoleVariable<int32> CVarSlimTray\(\s*TEXT\("tc\.UI\.SlimTray"\), 0,/);
    const style = between(controller, 'bool ACampaignPlayerController::IsSlimTrayStyle()', '\n}\n');
    expect(style).toContain('FParse::Param(FCommandLine::Get(), TEXT("TheaterSlimTray"))');
    expect(style).toContain('return bAsked || CVarSlimTray.GetValueOnGameThread() != 0;');
    expect(controllerH).toContain('static bool IsSlimTrayStyle();');
  });

  it('ships on, as a row of its own that OPTIONS lists under THE CAMPAIGN MAP', () => {
    const row = ship.split('\n').find((l) => l.includes('TEXT("slimtray")'));
    expect(row).toBeDefined();
    expect(row).toMatch(/\{ TEXT\("slimtray"\), EKind::Variable, TEXT\("Map: a slim army card"\), TEXT\("[^"]+"\), TEXT\("tc\.UI\.SlimTray"\), true, TEXT\(".*"\), false \},$/);
    expect(count(ship, 'TEXT("slimtray")')).toBe(1);
    expect(count(ship, 'TEXT("tc.UI.SlimTray")')).toBe(1);
    // (the OPTIONS page puts a row the table does not name on the shelf its name's subject says: "Map:" is the map's)
    expect(shelvesH).not.toContain('slimtray');
    expect(shelvesH).toContain('{ TEXT("Map:"), TEXT("map") }');
    // What the row tells him is what the card does.
    expect(row).toContain('SHOW DIVISIONS');
    expect(row).toContain('HIDE DIVISIONS');
    expect(row).toContain('Off: the division cards always, as before.');
  });
});

describe('what is kept', () => {
  it('hidden until he shows them, and the file written as before until then', () => {
    expect(controllerH).toMatch(/bool bTrayCardsHidden = true;/);
    expect(controllerH).toMatch(/bool bTrayCardsHiddenInRun = false;/);
    expect(controller).toContain('const FString TrayKept = bTrayCardsHidden ? FString() : FString(TEXT(",\\"trayCardsHidden\\":false"));');
    expect(controller).toContain('*(PiecesKept + ArmsKept + TrayKept)), *OptionsFile());');
    expect(controller).toContain('bTrayCardsHidden = Yes(TEXT("trayCardsHidden"), true);');
  });

  it('a press keeps it at once, and a press that changes nothing does nothing', () => {
    const set = between(controller, 'void ACampaignPlayerController::SetTrayCardsHidden(bool bHide)', '\n}\n');
    expect(set).toMatch(/if \(AreTrayCardsHidden\(\) == bHide\)\s*\{\s*return;\s*\}/);
    expect(set).toMatch(/bTrayCardsHidden = bHide;\s*SaveOptions\(\);/);
  });

  it("a step file's run starts with the cards shown and keeps nothing", () => {
    expect(controller).toContain('static const bool bRun = FCString::Strifind(FCommandLine::Get(), TEXT("TheaterSteps=")) != nullptr;');
    const are = between(controller, 'bool ACampaignPlayerController::AreTrayCardsHidden() const', '\n}\n');
    expect(are).toContain('return SlimTrayStepRun() ? bTrayCardsHiddenInRun : bTrayCardsHidden;');
    const set = between(controller, 'void ACampaignPlayerController::SetTrayCardsHidden(bool bHide)', '\n}\n');
    // (in a run the press is taken and the function leaves before the kept flag and the file are touched)
    expect(set).toMatch(/if \(SlimTrayStepRun\(\)\)\s*\{\s*bTrayCardsHiddenInRun = bHide;[^\n]*\s*return;\s*\}\s*bTrayCardsHidden = bHide;/);
  });
});

describe('the card', () => {
  const offered = between(hud, 'bool TraySlimOffered() const', '\n\t\t}\n');
  const now = between(hud, 'bool TraySlimNow() const', '\n\t\t}\n');
  const line = between(hud, "// ---- (release 2, tc.UI.SlimTray) The slim card's line:", '// ---- (end release 2)');

  it('is offered only with the switch, the rows of cards it hides, and an army of his own in hand', () => {
    expect(offered).toContain('!ACampaignPlayerController::IsSlimTrayStyle() || !ACampaignPlayerController::IsUnitBoardStyle() || !Controller.IsValid()');
    expect(offered).toContain('return InHandNow.bVisible && !InHandNow.bLook && !InHandNow.bFleet;');
    expect(now).toContain('return TraySlimOffered() && Controller->AreTrayCardsHidden();');
  });

  it('has its line of plates between the orders and the cards, only while slim, and hides the rows of cards only then', () => {
    const at = hud.indexOf('SAssignNew(TraySlimLine, SWrapBox)');
    expect(at).toBeGreaterThan(hud.indexOf('SAssignNew(TrayOrders, SWrapBox)'));
    expect(at).toBeGreaterThan(hud.indexOf('SAssignNew(TrayRail, SHorizontalBox)'));
    expect(at).toBeLessThan(hud.indexOf('SAssignNew(CardRowsBox, SBox)'));
    expect(hud.slice(at, at + 400)).toContain('.Visibility_Lambda([this]() { return TraySlimNow() ? EVisibility::Visible : EVisibility::Collapsed; })');
    expect(hud.slice(at, at + 400)).toContain('.PreferredSize_Lambda([this]() { return OrdersRoom(); })');
    expect(hud).toMatch(/SAssignNew\(CardRowsBox, SBox\)\s*\.Visibility_Lambda\(\[this\]\(\) \{ return bWrapCards && !TraySlimNow\(\) \? EVisibility::Visible : EVisibility::Collapsed; \}\)/);
    expect(hud).toContain('TSharedPtr<SWrapBox> TraySlimLine;');
    // The division cards are made as before, hidden or not (other work reads them: the rows' width, the bigger card).
    expect(hud).toMatch(/for \(const FTrayCard& Card : Controller->GetArmyTray\(\)\.Cards\)\s*\{\s*AddCard\(MakeCard\(Card\), 8\.0f\);\s*\}/);
  });

  it('is laid out afresh with the tray, after the cards of the bigger card are forgotten and before the cards are made', () => {
    const fill = hud.indexOf("// ---- (release 2, tc.UI.SlimTray) The slim card's line:");
    const reset = hud.lastIndexOf('BigCardTargets.Reset();', fill);
    expect(reset).toBeGreaterThan(-1);
    expect(fill - reset).toBeLessThan(900);
    expect(fill).toBeLessThan(hud.indexOf('auto AddCard = [this](const TSharedRef<SWidget>& Card, float Gap)'));
    expect(line).toMatch(/if \(TraySlimLine\.IsValid\(\)\)\s*\{\s*TraySlimLine->ClearChildren\(\);\s*if \(TraySlimOffered\(\)\)/);
  });

  it('one button beside the army\'s figures shows or hides the division cards, in the same place either way, and says which it will do', () => {
    const figures = hud.indexOf('SAssignNew(TrayFigures, SHorizontalBox)');
    const button = hud.indexOf('Controller->SetTrayCardsHidden(!Controller->AreTrayCardsHidden());');
    expect(figures).toBeGreaterThan(-1);
    expect(button).toBeGreaterThan(figures);
    expect(button).toBeLessThan(hud.indexOf('SAssignNew(TrayOrders, SWrapBox)'));
    const row = hud.slice(hud.lastIndexOf('+ SVerticalBox::Slot()', figures), hud.indexOf('SAssignNew(TrayOrders, SWrapBox)'));
    // It stands wherever the slim card is offered, hidden cards or shown; and the row is gone where it holds nothing.
    expect(row).toContain('.Visibility_Lambda([this]() { return TraySlimOffered() ? EVisibility::Visible : EVisibility::Collapsed; })');
    expect(row).toContain('|| TraySlimOffered() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })');
    expect(row).toContain('.Text_Lambda([this]() { return FText::FromString(TraySlimNow() ? TEXT("SHOW DIVISIONS") : TEXT("HIDE DIVISIONS")); })');
    // (the figures themselves as they were: not to be pressed)
    expect(row).toContain('TrayFigures->GetChildren()->Num() > 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })');
    expect(count(hud, 'TEXT("SHOW DIVISIONS")')).toBe(1);
    expect(count(hud, 'TEXT("HIDE DIVISIONS")')).toBe(1);
    expect(count(hud, 'Controller->SetTrayCardsHidden(')).toBe(1);
  });

  it('a plate for each corps, lit as its card is, taking the press its card takes, dead where its card is dead', () => {
    expect(line).toContain('for (const FTrayCard& InLine : Army.Cards)');
    expect(line).toContain('const bool bLineGoes = InLine.bPicked && InLine.bCanOrder;');
    expect(line).toContain('ButtonStyle(bLineGoes ? &PickedCard : &LeftCard)');
    expect(line).toContain('.IsEnabled(InLine.bCanOrder && InLine.Apart.IsEmpty())');
    expect(line).toContain('Controller->ToggleCorps(LineCorps);');
    // (the rules' own reason first, where its card is dead)
    expect(line).toMatch(/const FString LineTip = !InLine\.Apart\.IsEmpty\(\) \? InLine\.Apart\s*: !InLine\.NoOrders\.IsEmpty\(\) \? InLine\.NoOrders/);
    // (and the bigger card of the corps while the pointer rests on it, as its card brings up)
    expect(line).toMatch(/BigCardTarget\(SNew\(SButton\)[\s\S]+\], InLine\.CorpsId, INDEX_NONE\)/);
  });

  it('says a corps in plain words: its divisions, its men, its mood', () => {
    expect(line).toContain('FString::Printf(TEXT("%d %s"), InLine.Divisions, InLine.Divisions == 1 ? TEXT("division") : TEXT("divisions"))');
    expect(line).toContain('FString::Printf(TEXT("  \\u00B7  %s men"), *FText::AsNumber(InLine.Men).ToString())');
    expect(line).toContain('FString::Printf(TEXT("  \\u00B7  %s"), *InLine.MoraleWord)');
  });

  it("new names shadow nothing in the screen's file (the Mac builds with -Wshadow -Werror)", () => {
    // Each new local stands in the slim card's own blocks only; a second use elsewhere would be another variable to check by eye.
    const rest = hud.replace(line, '').replace(offered, '');
    for (const name of ['InLine', 'bLineGoes', 'LineSays', 'LineTip', 'LineCorps', 'InHandNow']) {
      expect(new RegExp('\\b' + name + '\\b').test(rest), name).toBe(false);
    }
  });
});

describe('the picture steps', () => {
  const file = src('Tools/map_feel/slimtray.steps.txt');
  const steps = file.split('\n').filter((l) => l.trim() && !l.startsWith('#'));

  it('take an army of four corps in hand, hide and show its cards, and press a plate', () => {
    expect(steps).toEqual([
      'start\tGER 1939-09 seed 1', 'key\tspace', 'select-unit\tXVI Corps', 'press\tHIDE DIVISIONS', 'press\tXVI CORPS', 'press\tXVI CORPS',
      'press\tSHOW DIVISIONS', 'press\tHIDE DIVISIONS', 'close', 'select-unit\tX Corps', 'press\tSHOW DIVISIONS', 'close',
    ]);
    // No month ends in it (Germany in September 1939 would be asked twice: armies wait without orders).
    expect(steps.some((s) => s.startsWith('end-month'))).toBe(false);
  });

  it('press the words the card really carries, and say that a run starts with the cards shown', () => {
    for (const words of ['SHOW DIVISIONS', 'HIDE DIVISIONS']) {
      expect(steps.filter((s) => s === 'press\t' + words).length).toBeGreaterThan(0);
      expect(hud).toContain('TEXT("' + words + '")');
    }
    // The first press is HIDE: the cards are shown when a run starts.
    expect(steps.find((s) => s.startsWith('press\t'))).toBe('press\tHIDE DIVISIONS');
    expect(file).toContain("A STEP FILE'S RUN STARTS WITH THE DIVISION CARDS SHOWN");
    expect(file).toContain('-TheaterR2Without=slimtray');
    // Every step has its numbered note, in order.
    const notes = [...file.matchAll(/^# (\d{3})[:,]/gm)].map((m) => Number(m[1]));
    expect(notes).toEqual(steps.map((_, i) => i + 1));
  });
});

describe('the last line of the army\'s card', () => {
  it('folds where the orders do, the brass words before it counted: BY SEA with islands too small for the army ran off the screen', () => {
    const foot = between(hud, 'SAssignNew(FootLead, STextBlock)', '// The reminder of the controls');
    expect(foot).toContain('return Info ? Info->Hint : FText::GetEmpty();');
    expect(between(foot, '.WrapTextAt_Lambda(', '})')).toContain('OrdersRoom() - Lead');
  });
});
