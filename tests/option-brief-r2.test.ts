// Release 2, tc.UI.OptionBrief: short switch cards on the OPTIONS page.
//
// Brian, 16 December 2026, of the campaign's screens: "its still very big and cluttered". The Mac's pictures of 23
// December 2026 (camp-options 006) showed the page under its new headings: four switch cards in sight, each a wall of
// ten to thirteen lines of small type, and a plate "8 MORE" for a shelf of twelve. Under the headings a card now says
// its switch's name and ONE line, the beginning of its words; the words in full are the card's tip.
//
// 1. It is the cards' layout only: no switch is added, changed or taken away, and a press on a card's button does what
//    it did.
// 2. The words are never lost: they are the card's tip, and the page's opening line says to rest the pointer there.
// 3. It shows only where the headings do (tc.UI.OptionShelves); off, every card's words in full, as before.
// 4. The line fits: 45 letters at most, where the card's line holds 48 of its typewriter face.
// The C++ of the screen is not compiled here: these read the sources, as the Mac's build will compile them. The cutting
// itself (OptionShelves::Brief, a header with no Unreal in it but its strings) was compiled and run in the cloud with
// clang++ -Wall -Wextra -Wshadow -Werror on every switch's words, 23 December 2026; the same steps are played here.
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

// The header's cutting, step for step (CampaignOptionShelves.h, OptionShelves::Brief).
const brief = (blurb: string, room: number): string => {
  const whole = blurb.length;
  let ends = whole;
  for (let spot = 0; spot < whole; ++spot) {
    if (blurb[spot] === '.' && (spot + 1 === whole || blurb[spot + 1] === ' ')) { ends = spot + 1; break; }
  }
  if (ends <= room || room < 8) return blurb.slice(0, ends);
  let cut = room - 3;
  for (let spot = cut; spot > 0; --spot) {
    if (blurb[spot] === ' ') { cut = spot; break; }
  }
  while (cut > 1 && ' ,;:'.includes(blurb[cut - 1])) --cut;
  return blurb.slice(0, cut) + '...';
};

describe('the switch', () => {
  it('is a console variable that is off until the ship list sets it, with a launch word', () => {
    expect(controller).toMatch(/TAutoConsoleVariable<int32> CVarOptionBrief\(\s*TEXT\("tc\.UI\.OptionBrief"\), 0,/);
    const style = between(controller, 'bool ACampaignPlayerController::IsOptionBriefStyle()', '\n}\n');
    expect(style).toContain('FParse::Param(FCommandLine::Get(), TEXT("TheaterOptionBrief"))');
    expect(style).toContain('CVarOptionBrief.GetValueOnGameThread() != 0');
    expect(controllerH).toContain('static bool IsOptionBriefStyle();');
  });

  it('ships on, as a row of its own that the page lists under THE SCREEN', () => {
    const row = ship.split('\n').find((l) => l.includes('TEXT("optionbrief")')) ?? '';
    expect(row).toContain('{ TEXT("optionbrief"), EKind::Variable, TEXT("Front door: short switch cards on OPTIONS"), ');
    expect(row).toContain('TEXT("tc.UI.OptionBrief"), true, ');
    expect(row.trimEnd().endsWith('false },')).toBe(true);
    // Its own words say what is seen, how the rest is read, and what off gives.
    expect(row).toContain('Rest the pointer on a card to read all that the switch does.');
    expect(row).toContain('Off: every card shows its words in full, as before.');
    // One row of that key and one of that variable; the rows about it stand as they did.
    expect(count(ship, 'TEXT("optionbrief")')).toBe(1);
    expect(count(ship, 'TEXT("tc.UI.OptionBrief")')).toBe(1);
    expect(ship.indexOf('TEXT("optionshelves")')).toBeLessThan(ship.indexOf('TEXT("optionbrief")'));
    expect(ship.indexOf('TEXT("optionbrief")')).toBeLessThan(ship.indexOf('TEXT("slimtray")'));
    // "Front door:" is a subject the shelves know: THE SCREEN.
    expect(shelvesH).toContain('{ TEXT("Front door:"), TEXT("screen") }');
  });
});

describe('the card', () => {
  const page = between(hud, '// ---- The options: the game\'s standing choices', 'ListHead(TEXT("THE CONTROLS"))');

  it('is short only where the headings show and the switch is on', () => {
    expect(page).toContain('const bool bBriefCards = ACampaignPlayerController::IsOptionBriefStyle() && ACampaignPlayerController::IsOptionShelvesStyle();');
  });

  it('says one line of the switch\'s words, and keeps all of them as its tip', () => {
    expect(page).toContain('const FText BlurbShown = bBriefCards ? FText::FromString(OptionShelves::Brief(Option.Blurb.ToString(), 92)) : Option.Blurb;'); // (92 letters, two lines, since the check of every screen of 26 December 2026: one line broke off before it said anything)
    expect(page).toContain('.ToolTipText(bBriefCards ? Option.Blurb : FText::GetEmpty())');
    expect(page).toContain('Folding(TEXT("Options.Blurb"), SNew(STextBlock).Text(BlurbShown)');
    // The card shows the short line in the one place where it showed the words; nothing else of the card is changed.
    expect(page).not.toContain('SNew(STextBlock).Text(Option.Blurb)');
    expect(page).toContain('Folding(TEXT("Options.Name"), SNew(STextBlock).Text(FText::FromString(OptionShelves::Plain(OpenShelf, Option.Name.ToString())))');
    expect(page).toContain('Controller->PressOption(Id)');
    expect(page).toContain('SNew(STextBlock).Text(Option.State)');
  });

  it('tells him on the page that the words are a rest of the pointer away', () => {
    expect(page).toContain('TEXT("How the game looks, sounds and handles. What you choose here is remembered the next time you play.")');
    expect(page).toContain('(bBriefCards ? TEXT(" Rest the pointer on a switch to read all that it does.") : TEXT(""))');
  });

  it('uses names that stand nowhere else in the file (the Mac builds with -Wshadow -Werror)', () => {
    expect(count(hud, 'bBriefCards')).toBe(count(page, 'bBriefCards'));
    expect(count(page, 'const bool bBriefCards')).toBe(1);
    expect(count(hud, 'BlurbShown')).toBe(2);
  });
});

describe('the cutting (OptionShelves::Brief)', () => {
  const fn = between(shelvesH, 'inline FString Brief(const FString& Blurb, int32 Room)', '\n\t}\n');

  it('is written as it is played here', () => {
    expect(fn).toContain("if (Blurb[Spot] == TEXT('.') && (Spot + 1 == Whole || Blurb[Spot + 1] == TEXT(' ')))");
    expect(fn).toContain('if (Ends <= Room || Room < 8)');
    expect(fn).toContain('int32 Cut = Room - 3;');
    expect(fn).toContain('return Blurb.Left(Cut) + TEXT("...");');
    // No local of it is named as a function of the header is (At, Find, Of, Count): -Wshadow.
    expect(fn).not.toMatch(/int32 (At|Find|Of|Count|Shelves|Places)\b/);
  });

  it('keeps a first sentence whole where it fits, and cuts at a whole word where it does not', () => {
    expect(brief('Off: as before. More words follow here.', 45)).toBe('Off: as before.');
    expect(brief('When an enemy staff orders a main effort against you or an ally, you may overhear the order.', 45)).toBe('When an enemy staff orders a main effort...');
    // No comma, colon or space is left hanging before the full stops.
    expect(brief('An agent can be dropped by parachute, by night, onto enemy ground.', 45)).toBe('An agent can be dropped by parachute, by...');
    expect(brief('Each agent can work under a cover, chosen on the card of the agent himself.', 37)).toBe('Each agent can work under a cover...');
    // A figure's point is no sentence's end.
    expect(brief('It costs 1.5 times as much.', 45)).toBe('It costs 1.5 times as much.');
    expect(brief('', 45)).toBe('');
  });

  it('gives every ship row\'s words a line of 45 letters at most, that says something', () => {
    const tips = [...ship.matchAll(/\{ TEXT\("(\w+)"\), EKind::\w+, TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("((?:[^"\\]|\\.)*)"\)/g)]
      .map((m) => [m[1], m[2].replace(/\\"/g, '"')]).filter(([, tip]) => tip.length > 0);
    expect(tips.length).toBeGreaterThan(80);
    for (const [key, tip] of tips) {
      const line = brief(tip, 45);
      expect(line.length, key).toBeLessThanOrEqual(45);
      expect(line.length, key).toBeGreaterThanOrEqual(12);
      expect(tip.startsWith(line.replace(/\.\.\.$/, '')), key).toBe(true);
    }
  });
});

describe('the picture steps', () => {
  const steps = src('Tools/map_feel/optionshelves.steps.txt');

  it('are the headings\' own: their file says what the short cards must show', () => {
    expect(steps).toContain('tc.UI.OptionBrief');
    expect(steps).toContain('-TheaterR2Without=optionbrief');
    // A shelf with more rows than a page still has its plate, so the steps that press it stand.
    expect(steps).toContain('press\tARMIES AND SUPPLY\n');
    expect(count(steps, 'press\tMORE\n')).toBe(2);
  });
});
