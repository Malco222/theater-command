// What an attack leaves empty behind it (release 2, src/campaign/leftempty.ts; the campaign playtest of 24 December
// 2026, its finding 3: "Attack card: win, not keep").
//
// Germany, April 1940. The card for Flanders read "about 90%". The attack won, the four corps that fought followed up,
// Antwerp behind them stood empty with five Allied corps beside it at Brussels, the French walked into it the same
// month, and 157,879 men were cut off in Flanders. Nothing on the card had said so. Now the rules send the card a row:
// what the attack would leave empty, how many enemy corps he can see beside it, whether its loss would close the road
// behind an army (the red one), and the guard that could stay, or plainly that none would hold.
//
// 1. It is the card only. The row reads the map and writes nothing; an attack is fought and followed up as before.
// 2. Who "would leave" is who the game moves in after a win, checked here against the game moving them.
// 3. The guard is the fewest corps, the lightest that do, and not the corps he picked up first while another will do.
// 4. Played to the month's end on the playtest's own war: the bare attack loses the province behind it; with the
//    guard left it is held. At Antwerp no guard would hold, and the card says that instead of offering one: with a
//    corps left there it falls the same month all the same.
// The war is the playtest's, saved one order before its find; it lies beside the Mac's picture steps, whose head says
// how it was made (unreal/TheaterCommand/Tools/map_feel/leftempty.steps.txt), and nothing in it was set by hand.
// The C++ is not compiled here: the last block reads the sources, as the Mac's build will compile them.
// @ts-ignore (node's own module: the test reads a played save, a step file and the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { fights } from '../src/campaign/game';
import { followers, guardFor, leftEmpty } from '../src/campaign/leftempty';
import { loadGame } from '../src/campaign/save';
import { placesSaid } from '../src/campaign/towns';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Row = { red: boolean; text: string; label: string; guard: string; ids: number[] } | null;
type Card = { chanceWords: string; chancePct: number; ids: number[]; attackers: { id: number }[]; empties?: Row; lines: { label: string }[] } | null;
type Seen = { id: number; nat: string; name: string; reg: number; garrison?: boolean };
type TCApi = {
  load: (t: string) => unknown; save: () => { text: string }; view: () => { date: string; human: string; corps: Seen[]; regions: { id: number; ctrl: string }[] };
  previewAttack: (ids: number[], to: number, open?: boolean, glance?: boolean) => Card;
  attack: (ids: number[], to: number) => { note: string }; endMonth: () => { headlines: { text: string }[] };
};
const TC = (globalThis as unknown as { TC: TCApi }).TC;

const feel = 'unreal/TheaterCommand/Tools/map_feel/';
const save = readFileSync(`${feel}leftempty-ger-apr1940.save.json`, 'utf8') as string;
const chart = loadGame(save)!;
const at = (name: string): number => chart.regions.find((r) => r.name === name)!.id;
const ANTWERP = at('Antwerp'), FLANDERS = at('Flanders'), BRUSSELS = at('Brussels'), ARDENNES = at('Ardennes'), SEDAN = at('Sedan'), NAMUR = at('Namur');
/** The war as the playtest left it, on the bridge. */
const fresh = (): void => { expect(TC.load(save)).not.toBe(null); };
/** His corps in the field at a province, by the bridge's own view, in its order. */
const mine = (reg: number): Seen[] => TC.view().corps.filter((c) => c.reg === reg && c.nat === 'GER' && !c.garrison);
const idsAt = (reg: number): number[] => mine(reg).map((c) => c.id);
const named = (reg: number): string[] => mine(reg).map((c) => c.name).sort();
const holder = (reg: number): string => TC.view().regions[reg].ctrl;
/** The same war on the rules' own table, for the readings the card is made from. */
const table = (): Game => loadGame(TC.save().text)!;
const corpsOf = (g: Game, ids: number[]): Corps[] => ids.map((id) => g.corps.find((c) => c.id === id)!);

describe('the war the playtest left', () => {
  it('is Germany in April 1940, four corps alone in Antwerp with five Allied corps in the field beside them', () => {
    fresh();
    const v = TC.view();
    expect([v.date, v.human, chart.turn, chart.seed]).toEqual(['April 1940', 'GER', 8, 1]);
    expect([holder(ANTWERP), holder(FLANDERS), holder(BRUSSELS), holder(ARDENNES), holder(SEDAN), holder(NAMUR)]).toEqual(['GER', 'BEL', 'BEL', 'GER', 'FRA', 'BEL']);
    expect(named(ANTWERP)).toEqual(['VIII Corps', 'X Corps', 'XIII Corps', 'XVII Corps']);
    expect(named(ARDENNES)).toEqual(['IX Corps', 'V Corps', 'XXI Corps']);
    // (The field, not the town: two more Allied corps are Brussels' garrison, and a garrison is no army beside him.)
    expect(chart.regions[BRUSSELS].units.filter((u) => !u.dead && fights(u)).map((u) => u.nat).sort()).toEqual(['BEL', 'FRA', 'FRA', 'UK', 'UK']);
    expect(chart.regions[NAMUR].units.filter((u) => !u.dead && fights(u)).length).toBe(3);
    // Antwerp borders Flanders and Brussels: the attack goes one way, the enemy stands the other.
    expect(chart.regions[ANTWERP].nb).toEqual(expect.arrayContaining([FLANDERS, BRUSSELS]));
  });
});

describe('the card for Flanders, as the 3D game opens it', () => {
  it('still says about 90%, and now says in red what winning leaves: Antwerp empty, and no road back', () => {
    fresh();
    const card = TC.previewAttack(idsAt(ANTWERP), FLANDERS, true)!;
    expect(card.chanceWords).toBe('about 90%');
    expect(card.ids.slice().sort((a, b) => a - b)).toEqual(idsAt(ANTWERP).sort((a, b) => a - b));
    const row = card.empties!;
    expect(row.red).toBe(true);
    expect(row.text).toBe('If this attack wins, it empties Antwerp: 5 enemy corps stand beside it, at Brussels. If Antwerp then falls, the troops that take Flanders have no road back.');
  });

  it('offers no guard there, and says why: nothing he has in Antwerp would hold it', () => {
    fresh();
    const row = TC.previewAttack(idsAt(ANTWERP), FLANDERS, true)!.empties!;
    expect([row.label, row.ids]).toEqual(['', []]);
    expect(row.guard).toBe('No guard you could leave would hold Antwerp: the enemy beside it outweighs everything you have there together.');
    // The rules' reading behind it: all four together are outweighed at the odds a guard is asked to stand.
    const g = table();
    const plan = guardFor(g, 'GER', corpsOf(g, idsAt(ANTWERP)), g.regions[FLANDERS], idsAt(ANTWERP)[0])!;
    expect(plan.posts).toEqual([{ region: ANTWERP, stay: [], short: true }]);
    expect(plan.go).toEqual([]);
  });

  it('does not go quiet when he leaves one corps or two of the four behind, and does when the greater part stays', () => {
    fresh();
    const ids = idsAt(ANTWERP);
    const left = (n: number): Row => TC.previewAttack(ids.slice(n), FLANDERS, false)!.empties ?? null;
    const stays = mine(ANTWERP)[0].name;
    expect(left(1)!.text).toBe(`If this attack wins, it leaves Antwerp to ${stays} alone: 5 enemy corps stand beside it, at Brussels, and outweigh it. If Antwerp then falls, the troops that take Flanders have no road back.`);
    expect(left(1)!.red).toBe(true);
    expect(left(2)!.text).toContain('it leaves Antwerp to 2 corps: 5 enemy corps stand beside it, at Brussels, and outweigh them.');
    // One corps sent, three kept: what stands in Antwerp is as it was, and the warning is for what the attack does.
    expect(left(3)).toBe(null);
  });

  it('is on the card and not on the pointer tip, which is asked on every hover', () => {
    fresh();
    expect(TC.previewAttack(idsAt(ANTWERP), FLANDERS, false, true)!.empties).toBe(null);
    expect(TC.previewAttack(idsAt(ANTWERP), FLANDERS, false, false)!.empties).not.toBe(null);
  });

  it('adds no line to the ticket, whose lines past eight open folded away', () => {
    fresh();
    const labels = TC.previewAttack(idsAt(ANTWERP), FLANDERS, true)!.lines.map((l) => l.label);
    expect(labels.some((l) => /empt|guard|behind/i.test(l))).toBe(false);
  });

  it('never tells him of an army the fog hides: with Brussels dark there is nothing to say', () => {
    const g = table();
    const going = corpsOf(g, g.regions[ANTWERP].units.filter((u) => u.nat === 'GER').map((u) => u.id));
    const seen = new Uint8Array(g.regions.length).fill(2);
    expect(leftEmpty(g, 'GER', going, g.regions[FLANDERS], seen).places.map((p) => [p.region, p.foes, p.cut])).toEqual([[ANTWERP, 5, true]]);
    seen[BRUSSELS] = 0;
    expect(leftEmpty(g, 'GER', going, g.regions[FLANDERS], seen).places).toEqual([]);
  });
});

describe('the card is the display only', () => {
  it('writes nothing: the war is the same text after every card above is read', () => {
    fresh();
    const before = TC.save().text;
    TC.previewAttack(idsAt(ANTWERP), FLANDERS, true);
    TC.previewAttack(idsAt(ANTWERP).slice(1), FLANDERS, false);
    TC.previewAttack(idsAt(ARDENNES), SEDAN, true);
    TC.previewAttack(idsAt(ARDENNES), NAMUR, true);
    expect(TC.save().text).toBe(before);
  });

  it('says who would move in exactly as the game then moves them, where all follow and where some cannot', () => {
    // (Verdun from Lorraine: the motorised corps has the moves left for the road, the two infantry corps have not.)
    const seenPart: boolean[] = [];
    for (const [from, to] of [['Antwerp', 'Flanders'], ['Ardennes', 'Sedan'], ['Lorraine', 'Verdun']]) {
      fresh();
      const target = at(to);
      const card = TC.previewAttack(idsAt(at(from)), target, true)!;
      const g = table();
      const going = corpsOf(g, card.attackers.map((a) => a.id));
      const forecast = followers(g, going, g.regions[target]).map((c) => c.id).sort((a, b) => a - b);
      TC.attack(card.ids, target);
      const now = TC.view().corps;
      const moved = going.filter((c) => now.find((k) => k.id === c.id)?.reg === target).map((c) => c.id).sort((a, b) => a - b);
      expect(moved.length, `${from} to ${to} was won`).toBeGreaterThan(0);
      expect(forecast, `${from} to ${to}`).toEqual(moved);
      seenPart.push(moved.length < going.length);
    }
    expect(seenPart).toEqual([false, false, true]);
  });
});

describe('the guard', () => {
  it('is offered where one would hold: the Ardennes, emptied for Sedan with three Allied corps at Namur', () => {
    fresh();
    const ids = idsAt(ARDENNES);
    const card = TC.previewAttack(ids, SEDAN, true)!;
    expect(card.chanceWords).toBe('about 50%');
    const row = card.empties!;
    expect(row.red).toBe(false);
    expect(row.text).toBe('If this attack wins, it empties the Ardennes: 3 enemy corps stand beside it, at Namur.');
    expect(row.label).toBe('LEAVE A GUARD AT ARDENNES');
    // The corps the button opens the card with are the card's own, less the guard.
    const stay = ids.filter((id) => !row.ids.includes(id));
    expect(row.ids.every((id) => card.ids.includes(id))).toBe(true);
    expect(stay.length).toBe(2);
    const names = mine(ARDENNES).filter((c) => stay.includes(c.id)).map((c) => c.name);
    for (const n of names) expect(row.guard).toContain(n);
    expect(row.guard).toMatch(/ would stay in the Ardennes, enough not to be outweighed by the enemy beside it\. The card then shows the attack without them\.$/);
  });

  it('is the fewest that hold, and not the corps he picked up first, whichever that was', () => {
    fresh();
    const ids = idsAt(ARDENNES);
    for (const first of ids) {
      const order = [first, ...ids.filter((id) => id !== first)];
      const row = TC.previewAttack(order, SEDAN, false)!.empties!;
      expect(row.ids, `picked ${first} first`).toEqual([first]);
    }
    // One corps would not do: the heaviest of the three alone is outweighed by what stands at Namur.
    const g = table();
    const going = corpsOf(g, ids);
    const place = leftEmpty(g, 'GER', going, g.regions[SEDAN]).places[0];
    const heaviest = Math.max(...going.map((c) => c.divs * c.str));
    expect(heaviest * 1.2).toBeLessThan(place.weight);
    const plan = guardFor(g, 'GER', going, g.regions[SEDAN], ids[0])!;
    expect(plan.posts.map((p) => [p.region, p.stay.length, p.short])).toEqual([[ARDENNES, 2, false]]);
    expect(plan.posts[0].stay.reduce((n, c) => n + c.divs * c.str, 0) * 1.2).toBeGreaterThanOrEqual(place.weight);
    expect(plan.go.map((c) => c.id)).toEqual([ids[0]]);
  });

  it('shows what it costs the attack: the card read again without the guard has its own chance and no warning', () => {
    fresh();
    const row = TC.previewAttack(idsAt(ARDENNES), SEDAN, true)!.empties!;
    // (As the 3D game's button opens it: the corps the row names, and the staff does not widen the attack again.)
    const smaller = TC.previewAttack(row.ids, SEDAN, false)!;
    expect(smaller.ids).toEqual(row.ids);
    expect(smaller.chanceWords).toBe('about 0%');
    expect(smaller.empties).toBe(null);
  });
});

describe('played to the end of the month', () => {
  const ring = (lines: { text: string }[]): string[] => lines.map((h) => h.text).filter((t) => t.startsWith('The ring closes'));

  it('Flanders as the playtest ordered it: Antwerp is lost and the ring closes on the four corps', () => {
    fresh();
    const ids = idsAt(ANTWERP);
    expect(TC.attack(ids, FLANDERS).note).toMatch(/victory in Flanders/);
    expect([holder(ANTWERP), named(ANTWERP), named(FLANDERS).length]).toEqual(['GER', [], 4]);
    const month = TC.endMonth();
    expect(holder(ANTWERP)).not.toBe('GER');
    expect(ring(month.headlines).some((t) => /^The ring closes in Flanders: 4 German corps, [\d,]+ men, are cut off from all supply\./.test(t))).toBe(true);
  }, 300000);

  it('and no guard would have saved it, as the card says: with a corps left in Antwerp it falls the same month', () => {
    fresh();
    const ids = idsAt(ANTWERP);
    TC.attack(ids.slice(1), FLANDERS);
    expect(named(ANTWERP).length).toBe(1);
    TC.endMonth();
    expect(holder(ANTWERP)).not.toBe('GER');
  }, 300000);

  it('Sedan with everyone: the Ardennes behind them is walked into the same month', () => {
    fresh();
    const ids = idsAt(ARDENNES);
    TC.attack(TC.previewAttack(ids, SEDAN, true)!.ids, SEDAN);
    expect([holder(ARDENNES), named(ARDENNES), named(SEDAN).length]).toEqual(['GER', [], 3]);
    const month = TC.endMonth();
    expect(holder(ARDENNES)).not.toBe('GER');
    expect(ring(month.headlines).length).toBeGreaterThan(0);
  }, 300000);

  it('Sedan with the guard left: the Ardennes is held at the end of the month, and no ring closes', () => {
    fresh();
    const row = TC.previewAttack(idsAt(ARDENNES), SEDAN, true)!.empties!;
    TC.attack(row.ids, SEDAN);
    expect(holder(ARDENNES)).toBe('GER');
    const month = TC.endMonth();
    expect(holder(ARDENNES)).toBe('GER');
    expect(named(ARDENNES)).toEqual(['IX Corps', 'V Corps', 'XXI Corps']);
    expect(ring(month.headlines)).toEqual([]);
  }, 300000);
});

describe('a month on, round a town he has not taken', () => {
  it('says the siege would be raised, counts what his map only reports as reported, and offers no guard that would not hold', () => {
    // Sedan with everyone, as above, and the month's end: May 1940, three corps in the lines round Sedan, the town still French.
    fresh();
    TC.attack(TC.previewAttack(idsAt(ARDENNES), SEDAN, true)!.ids, SEDAN);
    TC.endMonth();
    expect([TC.view().date, holder(SEDAN), named(SEDAN)]).toEqual(['May 1940', 'FRA', ['IX Corps', 'V Corps', 'XXI Corps']]);
    const g = table();
    const going = corpsOf(g, idsAt(SEDAN));
    const place = leftEmpty(g, 'GER', going, g.regions[NAMUR]).places[0];
    expect([place.region, place.siege, place.stay.length, place.cut]).toEqual([SEDAN, true, 0, true]);
    // What stands beside the lines: corps he sees, and corps his map only reports, said apart.
    expect(place.reported).toBeGreaterThan(0);
    expect(place.foes).toBeGreaterThan(place.reported);
    const where = place.from.map((j) => g.regions[j].name);
    const row = TC.previewAttack(idsAt(SEDAN), NAMUR, true)!.empties!;
    expect(row.red).toBe(true);
    // (the places as English says them, "in the Ardennes", as every page does: src/campaign/towns.ts, placesSaid)
    expect(row.text).toBe(placesSaid(g, `If this attack wins, it takes the last of your army from the lines round Sedan: the siege is raised, and ${place.foes} enemy corps stand beside it, at ${where.slice(0, -1).join(', ')} and ${where[where.length - 1]}, ${place.reported} of them by reports nobody has confirmed. With that ground lost, the troops that take Namur have no road back.`).replace(', Ardennes', ', the Ardennes'));
    expect([row.label, row.ids]).toEqual(['', []]);
    expect(row.guard).toBe('No guard you could leave would hold the lines round Sedan: the enemy beside them outweighs everything you have there together.');
  }, 300000);
});

describe('a line on every card is read on none', () => {
  it('keeps quiet where it is amber and no guard would do: Luxembourg, outweighed with the attack or without it', () => {
    fresh();
    const LUXEMBOURG = at('Luxembourg'), VERDUN = at('Verdun');
    const card = TC.previewAttack(idsAt(LUXEMBOURG), VERDUN, true)!;
    const g = table(), going = corpsOf(g, card.attackers.map((a) => a.id));
    expect(going.length).toBeGreaterThan(0);
    // The reading itself still finds the place: Luxembourg would stand empty with the French at Sedan beside it, and no road closes.
    const found = leftEmpty(g, 'GER', going, g.regions[VERDUN]);
    expect(found.places.map((p) => [p.region, p.stay.length, p.cut, p.strands, p.from])).toEqual([[LUXEMBOURG, 0, false, null, [SEDAN]]]);
    expect(found.cutTogether).toBe(false);
    // The card says nothing of it: there is no road to lose and no guard to leave, and the row stood on every card of the front.
    expect(card.empties ?? null).toBe(null);
    // Where a road would close it still speaks, guard or none (Antwerp, above), and where there is a guard to leave (Ardennes).
    expect(TC.previewAttack(idsAt(ANTWERP), FLANDERS, true)!.empties!.red).toBe(true);
    expect(TC.previewAttack(idsAt(ARDENNES), NAMUR, true)!.empties!.label).toBe('LEAVE A GUARD AT ARDENNES');
  }, 300000);
});

describe('the picture steps for the Mac', () => {
  const notes = readFileSync(`${feel}leftempty.steps.txt`, 'utf8') as string;
  const steps = notes.split('\n').filter((l) => l.trim() && !l.startsWith('#'));
  /** The notes as one line of words, so a sentence broken over two comment lines is found. */
  const told = notes.split('\n').filter((l) => l.startsWith('#')).map((l) => l.replace(/^#\s?/, '').trim()).join(' ');

  it('open both cards from the saved war, press the guard, and send nothing', () => {
    expect(steps).toEqual([
      'load\tleftempty-ger-apr1940.save.json', 'look-at\tAntwerp near', 'select-unit\tX Corps', 'order-province\tFlanders', 'close',
      'look-at\tArdennes near', 'select-unit\tXXI Corps', 'order-province\tSedan', 'press\tLEAVE A GUARD AT ARDENNES', 'close',
    ]);
    expect(steps.some((s) => s.startsWith('end-month'))).toBe(false);
  });

  it('ask of each picture the sentences the rules send for that card', () => {
    fresh();
    const flanders = TC.previewAttack(idsAt(ANTWERP), FLANDERS, true)!;
    expect(told).toContain(`"${flanders.chanceWords}"`);
    expect(told).toContain(`"${flanders.empties!.text}"`);
    expect(told).toContain(`"${flanders.empties!.guard}"`);
    const sedan = TC.previewAttack(idsAt(ARDENNES), SEDAN, true)!;
    expect(told).toContain(`"${sedan.chanceWords}"`);
    expect(told).toContain(`"${sedan.empties!.text}"`);
    // (Which two corps stay depends on which he has first in hand; the notes ask for two names and the sentence after them.)
    expect(told).toContain(`"...${sedan.empties!.guard.slice(sedan.empties!.guard.indexOf(' would stay in the Ardennes'))}"`);
    expect(steps).toContain(`press\t${sedan.empties!.label}`);
    expect(told).toContain(`"${TC.previewAttack(sedan.empties!.ids, SEDAN, false)!.chanceWords}"`);
    // Both armies are taken up by a corps that stands there, and the save beside the steps is the war this file reads.
    expect(named(ANTWERP)).toContain('X Corps');
    expect(named(ARDENNES)).toContain('XXI Corps');
  });
});

describe('the 3D card shows what the rules send, and holds none of the words', () => {
  const root = 'unreal/TheaterCommand/Source/TheaterCommand/Campaign/';
  const src = (p: string): string => readFileSync(root + p, 'utf8') as string;
  const hud = src('CampaignHUD.cpp'), controller = src('CampaignPlayerController.cpp'), controllerH = src('CampaignPlayerController.h');
  const session = src('CampaignSession.cpp'), viewH = src('CampaignView.h');
  const between = (text: string, from: string, to: string): string => {
    const a = text.indexOf(from);
    const b = text.indexOf(to, a + from.length);
    expect(a, from).toBeGreaterThan(-1);
    expect(b, to).toBeGreaterThan(a);
    return text.slice(a, b);
  };
  const count = (text: string, piece: string): number => text.split(piece).length - 1;

  it('reads the row as it comes: text, tone, guard, the button\'s words and who would go', () => {
    const read = between(session, 'TryGetObjectField(TEXT("empties"), LeftEmptyRow)', '\n\t\t}\n');
    for (const line of [
      '(*LeftEmptyRow)->TryGetStringField(TEXT("text"), Out.Empties);', '(*LeftEmptyRow)->TryGetBoolField(TEXT("red"), Out.bEmptiesRed);',
      '(*LeftEmptyRow)->TryGetStringField(TEXT("guard"), Out.EmptiesGuard);', '(*LeftEmptyRow)->TryGetStringField(TEXT("label"), Out.EmptiesLabel);',
      'ReadIds(*LeftEmptyRow, TEXT("ids"), Out.GuardIds);',
    ]) expect(read).toContain(line);
    for (const field of ['FString Empties;', 'bool bEmptiesRed = false;', 'FString EmptiesGuard;', 'FString EmptiesLabel;', 'TArray<int32> GuardIds;']) expect(viewH).toContain(field);
    for (const field of ['FText Empties;', 'bool bEmptiesRed = false;', 'FText EmptiesGuard;', 'FText EmptiesLabel;', 'TArray<int32> GuardIds;']) expect(controllerH).toContain(field);
    const open = between(controller, 'void ACampaignPlayerController::OpenFaceOff(int32 RegionId, bool bOpening, const FAttackPreview* Given)', '\n}\n');
    for (const line of [
      'FaceOff.Empties = FText::FromString(Preview.Empties);', 'FaceOff.bEmptiesRed = Preview.bEmptiesRed;', 'FaceOff.EmptiesGuard = FText::FromString(Preview.EmptiesGuard);',
      'FaceOff.EmptiesLabel = FText::FromString(Preview.EmptiesLabel);', 'FaceOff.GuardIds = Preview.GuardIds;',
    ]) expect(open).toContain(line);
    // (A card opened afresh starts clean: no row is carried over from the card before.)
    expect(open).toContain('FaceOff = FFaceOff();');
  });

  it('draws it red or amber by the rules\' word, with the button only where they name a guard', () => {
    const row = between(hud, 'What this attack\n', '// (Version 64) Soften the line first');
    expect(row).toContain('F && !F->bResolved && !F->Empties.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed');
    expect(row).toContain('return FSlateColor(F && F->bEmptiesRed ? Alarm : McAmber);');
    expect(row).toContain('return F ? F->Empties : FText::GetEmpty();');
    expect(row).toContain('return F ? F->EmptiesGuard : FText::GetEmpty();');
    expect(row).toContain('return F && F->GuardIds.Num() > 0 ? EVisibility::Visible : EVisibility::Collapsed;');
    expect(row).toContain('return F ? F->EmptiesLabel : FText::GetEmpty();');
    expect(row).toContain('Controller->LeaveGuard();');
    // The words are the rules': the screen's file names no province, no count and no button of its own.
    for (const word of ['LEAVE A GUARD', 'LEAVE GUARDS', 'empties', 'no road back', 'enemy corps stand']) expect(count(hud, word), word).toBe(0);
    // It stands after SEND EVERYONE and before SOFTEN THE LINE FIRST, on the card that carries the order.
    expect(hud.indexOf('Controller->SendEveryone();')).toBeLessThan(hud.indexOf('Controller->LeaveGuard();'));
    expect(hud.indexOf('Controller->LeaveGuard();')).toBeLessThan(hud.indexOf('SOFTEN THE LINE FIRST'));
    expect(count(hud, 'Controller->LeaveGuard();')).toBe(1);
  });

  it('the press keeps his hand for a called-off attack and reads the card again without widening it', () => {
    expect(controllerH).toContain('void LeaveGuard();');
    const press = between(controller, 'void ACampaignPlayerController::LeaveGuard()', '\n}\n');
    expect(press).toContain('if (!FaceOff.bVisible || FaceOff.bResolved || IsAnswering() || FaceOff.GuardIds.Num() == 0)');
    expect(press).toContain('PickedBeforeMass = PickedCorps;');
    expect(press).toContain('const TArray<int32> GoWithoutGuard = FaceOff.GuardIds;');
    expect(press).toContain('PickedCorps = GoWithoutGuard;');
    // (bOpening left false, as SEND EVERYONE leaves it: the staff must not bring the guard straight back.)
    expect(press).toContain('OpenFaceOff(GuardedRegion);');
    expect(press).not.toContain('true');
  });

  it('new names shadow nothing in their files (the Mac builds with -Wshadow -Werror)', () => {
    const press = between(controller, 'void ACampaignPlayerController::LeaveGuard()', '\n}\n');
    const rest = controller.replace(press, '');
    for (const name of ['GuardedRegion', 'GoWithoutGuard']) expect(new RegExp('\\b' + name + '\\b').test(rest), name).toBe(false);
    const read = between(session, '// (Release 2, leftempty.ts; the campaign playtest of 24 December 2026) What the attack would leave empty behind', '\n\t\t}\n');
    expect(new RegExp('\\bLeftEmptyRow\\b').test(session.replace(read, ''))).toBe(false);
    // The screen's row declares nothing but each lambda's own F, as every row of the card does.
    const row = between(hud, 'What this attack\n', '// (Version 64) Soften the line first');
    expect(count(row, 'const FFaceOff* F = Face();')).toBe(6);
    expect(count(row, 'const ')).toBe(6);
    expect(/\b(?:auto|int32|float|double|bool|FText|FString|FLinearColor|TArray<[^>]+>)\s+[A-Za-z_]+\s*[=;({]/.test(row)).toBe(false);
  });
});
