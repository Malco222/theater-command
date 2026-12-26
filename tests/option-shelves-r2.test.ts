// Release 2, tc.UI.OptionShelves: the OPTIONS page under headings.
//
// Brian, 16 December 2026, of the campaign's screens: "its still very big and cluttered", "easy, intuitive, and fun".
// The Mac's pictures of 22 December 2026 showed OPTIONS inside a war as 8 rows and a plate reading "158 MORE":
// one list with no headings, so a switch his cards promise "you can turn it off in Options" stood dozens of presses
// down. The rows now stand on shelves by subject, shown as bars with one open, and the page lists that shelf alone.
//
// 1. Which row stands on which shelf is one table (CampaignOptionShelves.h), read by a row's id. The list of rows
//    itself (GetOptions, the ship list) is not touched, so other work on the rows does not meet this.
// 2. No row is ever left off the page: a row the table does not know goes by the subject its name says, then by a
//    word in its id, and at last onto OTHER RULES.
// 3. Off, the page is laid out as before.
// The C++ is not compiled here: these read the sources, as the Mac's build will compile them.
import { describe, expect, it } from 'vitest';
// @ts-ignore (node's own module: the test reads the 3D game's sources and a step file from the tree)
import { readFileSync } from 'node:fs';

const root = 'unreal/TheaterCommand/';
const src = (p: string): string => readFileSync(root + p, 'utf8') as string;
const shelvesH = src('Source/TheaterCommand/Campaign/CampaignOptionShelves.h');
const hud = src('Source/TheaterCommand/Campaign/CampaignHUD.cpp');
const controller = src('Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
const controllerH = src('Source/TheaterCommand/Campaign/CampaignPlayerController.h');
const ship = src('Source/TheaterCommand/Release2Ship.cpp');

const between = (text: string, from: string, to: string): string => { const a = text.indexOf(from); const b = text.indexOf(to, a + from.length); expect(a).toBeGreaterThan(-1); expect(b).toBeGreaterThan(a); return text.slice(a, b); };
const pairs = (text: string): [string, string][] => [...text.matchAll(/\{ TEXT\("([^"]+)"\), TEXT\("([^"]+)"\) \}/g)].map((m) => [m[1], m[2]]);
const shelves = [...between(shelvesH, 'inline const FShelf* Shelves', 'inline const FPlace* Places').matchAll(/\{ TEXT\("(\w+)"\), TEXT\("([^"]+)"\), TEXT\("([^"]+)"\) \}/g)].map((m) => ({ key: m[1], name: m[2], tip: m[3] }));
const places = pairs(between(shelvesH, 'inline const FPlace* Places', 'inline int32 Count()'));
const ofBody = shelvesH.slice(shelvesH.indexOf('inline int32 Of('));
const subjects = pairs(between(ofBody, 'Subjects[][2]', 'for (const auto& Subject'));
const hints = pairs(between(ofBody, 'Hints[][2]', 'for (const auto& Hint'));
/** The header's four steps, as the page will take them. */
const shelfOf = (id: string, name: string): string => {
  const placed = places.find(([i]) => i === id);
  if (placed) return placed[1];
  const subject = subjects.find(([s]) => name.startsWith(s));
  if (subject) return subject[1];
  const hint = hints.find(([h]) => id.toLowerCase().includes(h.toLowerCase()));
  return hint ? hint[1] : 'other';
};
/** The rows the page is given: GetOptions' own, and the ship list's rows that have a switch nowhere else. */
const getOptions = between(controller, 'TArray<FGameOption> ACampaignPlayerController::GetOptions', '\n}\n');
const ownRows = [...getOptions.matchAll(/Add\(\s*TEXT\("([^"]+)"\),\s*TEXT\("((?:[^"\\]|\\.)*)"\)/g)].map((m) => ({ id: m[1], name: m[2] }));
const shipRows = [...between(ship, 'const FFeature ShipList[] = {', '\n\t};').matchAll(/\{ TEXT\("([^"]+)"\), EKind::(\w+), TEXT\("((?:[^"\\]|\\.)*)"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("(?:[^"\\]|\\.)*"\), (true|false),/g)]
  .filter((m) => m[4] === 'true' && ['Launch', 'TrialWord', 'Variable'].includes(m[2]) && m[3]).map((m) => ({ id: `r2:${m[1]}`, name: m[3] }));

describe('the shelves', () => {
  it('are sixteen, each with its own key, its own words and a tip, and OTHER RULES is the last', () => {
    expect(shelves.map((s) => s.key)).toEqual(['war', 'screen', 'map', 'month', 'sound', 'armies', 'towns', 'sea', 'air', 'spies', 'rivals', 'battle', 'fields', 'effects', 'speed', 'other']);
    expect(new Set(shelves.map((s) => s.name)).size).toBe(16);
    expect(shelves.every((s) => s.tip.length > 20)).toBe(true);
    expect(shelves[15].name).toBe('OTHER RULES');
  });

  it('a bar\'s words fit a fifth of the page: eighteen letters at most, in capitals', () => {
    for (const s of shelves) {
      expect(s.name.length, s.name).toBeLessThanOrEqual(18);
      expect(s.name).toBe(s.name.toUpperCase());
    }
  });

  it('no bar reads as another button of the screen does, so a picture step can press it', () => {
    const others = ['BUILD', 'FORCES', 'MONEY', 'RESEARCH', 'DIPLOMACY', 'MENU', 'GENERALS', 'SPIES', 'HONOURS', 'HONORS', 'GUIDE', 'OPTIONS', 'DISPATCHES', 'THE GRAND CAMPAIGN', 'HISTORICAL SCENARIOS', 'SAVED WARS', 'ONE BATTLE', 'BACK TO THE WAR', 'MORE', 'CONTINUE', 'ON', 'OFF'];
    for (const s of shelves) expect(others, s.name).not.toContain(s.name);
    // ...and none is the beginning of another, which a press that finds no exact button would take for it.
    for (const a of shelves) for (const b of shelves) if (a !== b) expect(b.name.includes(a.name), `${a.name} in ${b.name}`).toBe(false);
    // The plate under the list reads "158 MORE": no button's words are MORE and no more, so "press MORE" takes the
    // first button that carries the word, and a bar would stand before the plate.
    for (const s of shelves) expect(s.name.includes('MORE'), s.name).toBe(false);
  });
});

describe('where a row stands', () => {
  it('every line of the table names a shelf there is, and no row twice', () => {
    const keys = shelves.map((s) => s.key);
    for (const [id, shelf] of places) expect(keys, id).toContain(shelf);
    expect(new Set(places.map(([id]) => id)).size).toBe(places.length);
    expect(places.some(([, shelf]) => shelf === 'other')).toBe(false);
  });

  it('every row of this tree that the table names is spelled as the game spells it', () => {
    // Rows of other threads that the joined version of 23 December 2026 holds and this branch may not: named here so
    // that a slip of the pen in the table (an id no row has) fails, and a row not yet joined does not.
    const elsewhere = ['dummycheckrule', 'enemydummyrule', 'gunsbyresearchrule', 'openingsrule', 'papersrule', 'patrolsrule', 'preparesrule', 'prisonersrule', 'raidfogrule', 'realluckrule', 'retoolsrule', 'rousedrule', 'spystaffrule', 'squeezerule', 'stafffogrule', 'tankstandrule', 'tankworthrule', 'weatherrule', 'wholeworld', 'wxstationsrule'];
    // (a look of the ship list goes by "r2:" and its key, whether it ships on today or not)
    const looks = [...ship.matchAll(/^\t\t\{ TEXT\("(\w+)"\), EKind::(?:Launch|TrialWord|Variable),/gm)].map((m) => `r2:${m[1]}`);
    const known = new Set([...ownRows.map((r) => r.id), ...looks]);
    const strays = places.map(([id]) => id).filter((id) => !known.has(id) && !elsewhere.includes(id));
    expect(strays).toEqual([]);
  });

  it('nine rows in ten of the page have a shelf by name or by subject, and none is lost', () => {
    const rows = [...ownRows, ...shipRows];
    expect(rows.length).toBeGreaterThan(100);
    const on = new Map<string, number>();
    for (const r of rows) on.set(shelfOf(r.id, r.name), (on.get(shelfOf(r.id, r.name)) ?? 0) + 1);
    expect([...on.values()].reduce((a, b) => a + b, 0)).toBe(rows.length);
    expect((on.get('other') ?? 0) * 10).toBeLessThanOrEqual(rows.length);
    // No shelf is the old long list again.
    for (const [key, n] of on) expect(n, key).toBeLessThanOrEqual(40);
    // The switches Brian was told he would find in Options, where he would look for them.
    expect(shelfOf('screensize', 'Screen size')).toBe('screen');
    expect(shelfOf('askend', 'Ask before a month ends with idle armies')).toBe('month');
    expect(shelfOf('armisticearmyrule', 'The Armistice Army')).toBe('armies');
    // (the Pacific's rows, 23 December 2026: three of them were promised him with "you can turn it off in Options")
    for (const [id, shelf] of [['parleyrule', 'war'], ['cederule', 'war'], ['exilerule', 'war'], ['fromwaitrule', 'armies'], ['takenheldrule', 'armies'], ['widerrule', 'armies'], ['shorefreerule', 'sea'], ['berthsrule', 'sea'], ['neutralportsrule', 'sea'], ['postroomrule', 'armies'], ['cratedairrule', 'air'], ['secondwaverule', 'armies'], ['cityshorerule', 'armies'], ['truewatchrule', 'month'], ['deckswaitrule', 'sea'], ['groundedrule', 'air'], ['roadsrule', 'rivals'], ['armclockrule', 'rivals'], ['noscriptrule', 'rivals']]) {
      expect(ownRows.some((r) => r.id === id), id).toBe(true);
      expect(shelfOf(id, ownRows.find((r) => r.id === id)!.name), id).toBe(shelf);
    }
    expect(shelfOf('r2:holdorder', 'Map: HOLD THIS LINE on an army\'s card')).toBe('map');
    expect(shelfOf('r2:optionshelves', 'Front door: OPTIONS sorted under headings')).toBe('screen');
    // (BATTLE LOOKS had grown to 42 on 24 December 2026: what is not the look of the field or of its men stands with its like,
    // and the page keeps its fifteen bars in three lines. 25 December 2026: 42 again, and 58 with the looks that wait for a yes: the
    // country, its fields and trees, has a heading of its own now; SUPPLY's six rows stand with the armies, a battle's sounds with SOUND.)
    for (const [id, shelf] of [['r2:rollingground', 'fields'], ['r2:farhills', 'fields'], ['r2:bankfaces', 'fields'], ['r2:fullcorn', 'fields'], ['r2:clothmen', 'battle'], ['r2:citywrecks', 'battle'], ['r2:shipplates', 'sea'], ['r2:deepsound', 'sound'], ['r2:wind', 'effects'], ['r2:sunshafts', 'effects'], ['r2:laststand', 'sound'], ['r2:whisper', 'screen'], ['r2:tagroom', 'screen']]) {
      expect(shipRows.some((r) => r.id === id), id).toBe(true);
      expect(shelfOf(id, shipRows.find((r) => r.id === id)!.name), id).toBe(shelf);
    }
    // (THE CAMPAIGN MAP had grown to 41 the same evening, with the worn towns: the month's own switches stand with the month.)
    for (const [id, shelf] of [['r2:monthcard', 'month'], ['r2:smoothmonth', 'month'], ['r2:monthaside', 'month'], ['r2:quietmonths', 'month'], ['r2:truetowns', 'map']]) {
      expect(shipRows.some((r) => r.id === id), id).toBe(true);
      expect(shelfOf(id, shipRows.find((r) => r.id === id)!.name), id).toBe(shelf);
    }
    // (and to 42 on 26 December 2026, with the ships that sail like ships: the map's bars, boards and gestures stand with the screen.)
    for (const [id, shelf] of [['r2:trackpad', 'screen'], ['r2:onepanel', 'screen'], ['r2:slimbar', 'screen'], ['r2:boards', 'screen'], ['r2:builddoor', 'screen'], ['r2:shipway', 'map'], ['r2:shipride', 'map'], ['r2:shipsmoke', 'map'], ['r2:truesea', 'map']]) {
      expect(shipRows.some((r) => r.id === id), id).toBe(true);
      expect(shelfOf(id, shipRows.find((r) => r.id === id)!.name), id).toBe(shelf);
    }
    // (and to 41 the next morning, with the real warships: how a raid looks on the map stands with the raids, in THE AIR.)
    for (const [id, shelf] of [['r2:trueraid', 'air'], ['r2:nightraid', 'air'], ['r2:flakring', 'air'], ['r2:trueships', 'map'], ['r2:truefight', 'map']]) {
      expect(shipRows.some((r) => r.id === id), id).toBe(true);
      expect(shelfOf(id, shipRows.find((r) => r.id === id)!.name), id).toBe(shelf);
    }
    // (THE SEA had grown to 41 on 25 December 2026, with the living crews: a sea battle's smoke, fire and wreckage stand with the other battles'.)
    for (const [id, shelf] of [['r2:seafire', 'effects'], ['r2:seastruck', 'effects'], ['r2:seagunsmoke', 'effects'], ['r2:seawreckage', 'effects'], ['r2:deckcrew', 'sea'], ['r2:seafineships', 'sea']]) {
      expect(shipRows.some((r) => r.id === id), id).toBe(true);
      expect(shelfOf(id, shipRows.find((r) => r.id === id)!.name), id).toBe(shelf);
    }
    expect([...on.keys()].length).toBeLessThanOrEqual(15);
  });

  it('a row nobody has placed still has its shelf: by its subject, by a word in its id, and at last OTHER RULES', () => {
    expect(shelfOf('r2:newthing', 'Battle sound: something new')).toBe('effects'); // (the longer beginning before "Battle")
    expect(shelfOf('r2:newthing', 'Battle looks: something new')).toBe('battle');
    expect(shelfOf('r2:newthing', 'Sea looks: something new')).toBe('sea');
    expect(shelfOf('newspyrule', 'Something new')).toBe('spies');
    expect(shelfOf('newfleetrule', 'Something new')).toBe('sea');
    expect(shelfOf('somethingnew', 'Something new')).toBe('other');
    expect(ofBody).toContain('return Find(TEXT("other"));');
  });
});

describe('the page', () => {
  const page = between(hud, '// ---- The options: the game\'s standing choices', 'ListHead(TEXT("THE CONTROLS"))');

  it('with the switch on, shows the shelves that hold a row as bars, five to a line, and lists the open shelf alone', () => {
    expect(hud).toContain('#include "Campaign/CampaignOptionShelves.h"');
    expect(page).toContain('if (ACampaignPlayerController::IsOptionShelvesStyle())');
    expect(page).toContain('++ShelfHeld[OptionShelves::Of(Option.Id, Option.Name.ToString())];');
    expect(page).toMatch(/if \(ShelfHeld\[ShelfAt\] == 0\)\s*\{\s*continue;/); // (an empty shelf has no bar)
    expect(page).toContain('for (int32 BarFirst = 0; BarFirst < ShelfBars.Num(); BarFirst += 5)');
    // The bars stand above the list, so they stay in sight while it scrolls (23 December 2026), and every page that is
    // laid out clears them first, so that no other page keeps them.
    expect(page).toContain('BarLines->AddSlot()');
    expect(page).not.toMatch(/Starts->AddSlot\(\)[^;]*\[BarLine\]/);
    expect(page).toContain('ListPinned->SetVisibility(EVisibility::SelfHitTestInvisible);');
    expect(hud).toMatch(/Starts->ClearChildren\(\);[\s\S]{0,2600}ListPinned->SetContent\(SNullWidget::NullWidget\);\s*ListPinned->SetVisibility\(EVisibility::Collapsed\);\s*if \(Opening\.Tab == 3\)/);
    expect(hud.indexOf('SAssignNew(ListPinned, SBox)')).toBeLessThan(hud.indexOf('SAssignNew(ListArea, SBox)'));
    // They are not rows of cards: the plate counts switches, and the card stands tall enough for the first row of them
    // (LookAtList reads both from the rows AddGrid lays).
    expect(page).not.toContain('AddGrid(ShelfBars');
    expect(hud).toMatch(/void AddGrid\(const TArray<TSharedRef<SWidget>>& Cells, int32 Columns\)[\s\S]{0,900}ListRows\.Emplace\(/);
    expect(page).toContain('ListHead(OptionShelves::At(ShelfOpen).Name)');
    expect(page).toContain('if (OptionShelves::Of(Option.Id, Option.Name.ToString()) == ShelfOpen)');
    expect(page).toContain('for (const FGameOption& Option : OnShelf)');
    // The open shelf is the one last pressed, else the first that holds a row.
    expect(page).toContain('int32 ShelfOpen = OptionShelves::Find(OptionShelfKey);');
    expect(page).toContain('const int32 ShelfFirst = ShelfHeld.IndexOfByPredicate(');
    expect(page).toContain('ShelfOpen = ShelfFirst;');
    expect(hud).toMatch(/\n\t\tFString OptionShelfKey;/);
  });

  it('a press on a bar opens its shelf as a page opened afresh: laid out again, at its top', () => {
    const press = between(page, '.OnClicked_Lambda([this, ShelfKey]()', 'return FReply::Handled();');
    expect(press).toContain('OptionShelfKey = ShelfKey;');
    expect(press).toContain('ShownOpening = MIN_int32;');
    expect(press).toContain('ListTab = INDEX_NONE;');
    // (what the page does for a tab it was not last laid out for)
    expect(hud).toContain('const bool bNewPage = Opening.Tab != ListTab;');
    expect(hud).toMatch(/if \(Opening\.Tab != ListTab && StartsScroll\.IsValid\(\)\)\s*\{\s*ListTab = Opening\.Tab;\s*StartsScroll->SetScrollOffset\(0\.0f\);/);
    expect(hud).toContain('Controller->GetOpening().Revision != ShownOpening');
  });

  it('off, every row is listed as before; and the Mac\'s check still reads every row from the log either way', () => {
    expect(page).toMatch(/else\s*\{\s*OnShelf = Options;\s*\}/);
    expect(page).toContain('UE_LOG(LogTemp, Log, TEXT("Options page: %d rows: %s"), Options.Num(), *Shown);');
    // (before the branch that sorts the rows; the short cards' own line above it, tc.UI.OptionBrief, only asks whether the headings show)
    expect(page.indexOf('Options page: %d rows')).toBeLessThan(page.indexOf('if (ACampaignPlayerController::IsOptionShelvesStyle())'));
    expect(page.indexOf('if (ACampaignPlayerController::IsOptionShelvesStyle())')).toBeGreaterThan(-1);
    expect(page).toContain('AddGrid(Cells, 2);');
  });
});

describe('its switch', () => {
  it('is tc.UI.OptionShelves, off until the ship list sets it, with a launch word for a run', () => {
    expect(controller).toMatch(/TAutoConsoleVariable<int32> CVarOptionShelves\(\s*TEXT\("tc\.UI\.OptionShelves"\), 0,/);
    expect(controller).toMatch(/bool ACampaignPlayerController::IsOptionShelvesStyle\(\)\s*\{\s*static const bool bAsked = FParse::Param\(FCommandLine::Get\(\), TEXT\("TheaterOptionShelves"\)\);\s*return bAsked \|\| CVarOptionShelves\.GetValueOnGameThread\(\) != 0;/);
    expect(controllerH).toContain('static bool IsOptionShelvesStyle();');
  });

  it('ships on, as a row of the ship list that the page itself shows under THE SCREEN', () => {
    expect(ship).toMatch(/\{ TEXT\("optionshelves"\), EKind::Variable, TEXT\("Front door: OPTIONS sorted under headings"\), TEXT\("[^"]+"\), TEXT\("tc\.UI\.OptionShelves"\), true, TEXT\("(?:[^"\\]|\\.)+"\), false \},/);
    expect(ship.indexOf('TEXT("optionshelves")')).toBeGreaterThan(ship.indexOf('TEXT("resultribbon")'));
    expect(shipRows.find((r) => r.id === 'r2:optionshelves')?.name).toBe('Front door: OPTIONS sorted under headings');
  });
});

describe('the picture steps', () => {
  const file = src('Tools/map_feel/optionshelves.steps.txt');
  const steps = file.split('\n').filter((l) => l.trim() && !l.startsWith('#'));

  it('open OPTIONS inside a Swedish war and press bars that the shelves really carry', () => {
    expect(steps).toEqual([
      'start\tSWE 1939-09 seed 1', 'key\tspace', 'close', 'press\tMENU', 'press\tOPTIONS',
      'press\tTHE SECRET WAR', 'press\tCOMPUTER COUNTRIES', 'press\tTHE SCREEN', 'press\tARMIES AND SUPPLY', 'press\tMORE',
      'press\tMORE', 'press\tBATTLE LOOKS', 'press\tBACK TO THE WAR', 'press\tMENU', 'press\tOPTIONS', 'press\tBACK TO THE WAR',
    ]);
    const names = shelves.map((s) => s.name);
    for (const bar of ['THE SECRET WAR', 'COMPUTER COUNTRIES', 'THE SCREEN', 'ARMIES AND SUPPLY', 'BATTLE LOOKS']) expect(names).toContain(bar);
    // No month ends in it (Sweden at peace has no army waiting, but the page needs none).
    expect(steps.some((s) => s.startsWith('end-month'))).toBe(false);
  });

  it('the screen-size steps reach their row through its heading: THE SCREEN, then the size', () => {
    // (Tuesday's Mac run, 22 December 2026: scroll-to never reached the Screen size row, some fifty rows down the list.)
    const screen = src('Tools/map_feel/screen.steps.txt').split('\n').filter((l) => l.trim() && !l.startsWith('#'));
    for (const size of ['MEDIUM', 'SMALL', 'LARGE']) {
      const at = screen.indexOf(`press\t${size}`);
      expect(at, size).toBeGreaterThan(2);
      expect(screen.slice(at - 3, at)).toEqual(['press\tMENU', 'press\tOPTIONS', 'press\tTHE SCREEN']);
    }
    expect(screen.some((l) => l.startsWith('scroll-to'))).toBe(false);
    // ...and the row is among the first six of its shelf, the three lines a page shows under the bars.
    const onScreen = [...ownRows, ...shipRows].filter((r) => shelfOf(r.id, r.name) === 'screen').map((r) => r.id);
    for (const id of ['screensize', 'smallmap', 'compass']) {
      expect(onScreen.indexOf(id), id).toBeGreaterThan(-1);
      expect(onScreen.indexOf(id), id).toBeLessThan(6);
    }
  });

  it('name the launch words a run needs, and every bar of the page in the order the shelves stand', () => {
    const flat = file.replace(/\n# ?/g, ' ').replace(/\s+/g, ' ');
    for (const word of ['-TheaterScreenSize=medium', '-TheaterR2RowsAsShipped', '-TheaterR2Without=optionshelves']) expect(flat).toContain(word);
    // (read from the note of step 005 on: the file's opening lines name some bars too)
    const from = flat.indexOf('005: OPTIONS.');
    expect(from).toBeGreaterThan(-1);
    const said = shelves.filter((s) => s.key !== 'other').map((s) => flat.indexOf(s.name, from));
    expect(said.every((at) => at > -1)).toBe(true);
    expect([...said].sort((a, b) => a - b)).toEqual(said);
  });
});
