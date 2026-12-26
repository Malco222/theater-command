// The picture steps of the third round after the campaign feel playtest (Tools/map_feel/feel3.steps.txt): every
// sentence that file tells the Mac's reader to look for is asked of the rules here, on the four saved wars that lie
// beside the file and on the start its last scene makes (the wider chart, seed 1, the rows that ship on). So a change
// of words, or a rules change that moves a scene, is seen here before a Mac run is read against a stale file. Nothing
// of how it looks can be pinned here.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp: without them the list has no row for
// the towns that can build, so its standing jobs fold differently from what the Mac shows)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read('../unreal/TheaterCommand/Tools/map_feel/feel3.steps.txt');
/** The file's notes as one line of text, so that a sentence folded over two lines is still found. */
const notes = steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' ').replace(/\s+/g, ' ');
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
function load(name: string): void { TC().load(read(`../unreal/TheaterCommand/Tools/map_feel/${name}.save.json`)); TC().r2Ship(SHIP); }
const todo = (): string[] => TC().view().todo.map((t: { t: string }) => t.t);
const says = (sentence: string): void => { expect(notes).toContain(sentence.replace(/\s+/g, ' ')); };
/** One press of RUN QUIET MONTHS, as the 3D game runs it: months ended until something needs him. */
function quiet(): { line: string; list: string[]; months: number } {
  TC().quietBegin();
  let need: { stop: boolean; full: boolean };
  for (;;) { const out = TC().endMonth(); need = TC().needsYou(); if (out.fallen || need.stop || need.full) break; }
  return TC().quietEnd(need.stop ? 'need' : 'most');
}

describe('the third round\'s picture steps say what the rules give', () => {
  it('starts its five scenes as written', () => {
    const lines = steps.split('\n').filter((l) => l && !l.startsWith('#'));
    expect(lines.filter((l) => /^(start|load)\t/.test(l))).toEqual(['load\tfeel3-sov-may1940.save.json', 'load\tfeel3-sov-dec1941.save.json', 'load\tfeel3-uk-nov1940.save.json', 'load\tfeel3-uk-jan1946.save.json', 'start\tUK 1939-09 seed 1']);
    expect(lines).toHaveLength(32);
    expect(SHIP).toContain('annexasksrule');
  });

  it('the Soviet Union, May 1940: the month ends with two questions and nothing done; one yes, one no', () => {
    load('feel3-sov-may1940');
    expect(TC().view().date).toBe('May 1940');
    expect(TC().view().round.bright).toBe(0); // (no army waits: the step ends the month with one press)
    expect(todo()).toEqual(['A DIRECTIVE IS DUE NEXT MONTH', 'NEXT AIM: NEW RESEARCH', '2 RESEARCH TEAMS ARE IDLE', 'NOTHING IS ON ORDER', '2 STANDING JOBS']);
    says('A DIRECTIVE IS DUE NEXT MONTH, NEXT AIM: NEW RESEARCH, 2 RESEARCH TEAMS ARE IDLE, NOTHING IS ON ORDER, 2 STANDING JOBS');
    const out = TC().endMonth();
    expect(out.view.date).toBe('June 1940');
    const g = loadGame(TC().save().text)!;
    for (const nm of ['Estonia', 'Latvia', 'Lithuania', 'Bessarabia']) expect(g.byName[nm].ctrl).not.toBe('SOV');
    expect(todo()[1]).toBe('2 QUESTIONS FROM YOUR CABINET');
    expect(todo()[1]).toHaveLength(29);
    expect(out.view.todo[1].tone).toBeUndefined();
    const cards = out.announce.filter((c: { title: string }) => c.title === 'YOUR CABINET ASKS');
    expect(cards).toHaveLength(2);
    // (own cards of a great power come first as banners; a banner's line is the card's first sentence)
    expect(out.announce.map((c: { title: string }) => c.title)).toEqual(['DENMARK HAS FALLEN', 'YOUR CABINET ASKS', 'YOUR CABINET ASKS']);
    for (const c of cards) {
      expect(c.kicker).toBe('The war cabinet \u00B7 June 1940');
      says(c.text); says(c.more); says(`"${c.facts[0].label}", "${c.facts[0].value}"`);
      says(`"${c.text.slice(0, c.text.indexOf('. ') + 1)}"`);
    }
    says('"The war cabinet \u00B7 June 1940"');
    expect((out.newsreel?.cards ?? []).some((c: { title: string }) => c.title === 'YOUR CABINET ASKS')).toBe(false);
    let page = TC().page('annex');
    expect([page.title, page.headline, page.note]).toEqual(['QUESTIONS FROM YOUR CABINET', 'The war cabinet asks two things of you.', 'Nothing happens unless you say so. A question stands for as long as it can be done, and one never answered is a no.']);
    says(`"${page.headline}"`); says(`"${page.note}"`);
    const [baltic, bess] = page.sections[0].rows;
    expect([baltic.title, bess.title]).toEqual(['Estonia, Latvia and Lithuania', 'Bessarabia and Bukovina']);
    expect([baltic.tones, bess.tones]).toEqual([['green', 'green', 'green', 'green', 'amber'], ['green', 'green', 'amber', 'amber']]);
    says(`"${baltic.lines[0]}"`); says(`"${baltic.lines[3]}"`); says(`"${baltic.lines[4]}"`); says(`"${bess.lines[2]}"`);
    expect(baltic.buttons.map((b: { label: string; danger?: boolean }) => [b.label, !!b.danger])).toEqual([['SEND THE TROOPS IN', true], ['LEAVE THEM BE', false]]);
    const yes = TC().act('annex:yes:baltic');
    expect(yes.note).toBe('Our troops entered Estonia, Latvia and Lithuania.');
    says(`"${yes.note}"`);
    page = TC().page('annex');
    expect([page.title, page.headline, page.sections[0].rows.map((r: { title: string }) => r.title)]).toEqual(['A QUESTION FROM YOUR CABINET', 'The war cabinet asks whether to demand Bessarabia and Bukovina from Romania.', ['Bessarabia and Bukovina']]);
    says(`"${page.headline}"`);
    const no = TC().act('annex:no:bessarabia');
    expect(no.note).toBe('We let the hour pass: our troops do not enter Bessarabia and Bukovina.');
    says(`"${no.note}"`);
    expect(TC().page('annex').ok).toBe(false);
    // (the directive asked for 98 divisions; with the three countries' own there are 99, and an order that is met has no row since 26 December 2026)
    expect(todo()).toEqual(['NEXT AIM: NEW RESEARCH', '2 RESEARCH TEAMS ARE IDLE', '4 MINISTRIES STAND EMPTY', 'NOTHING IS ON ORDER', '2 STANDING JOBS']);
    says('NEXT AIM: NEW RESEARCH, 2 RESEARCH TEAMS ARE IDLE, 4 MINISTRIES STAND EMPTY, NOTHING IS ON ORDER, 2 STANDING JOBS');
    const after = loadGame(TC().save().text)!;
    expect(['Estonia', 'Latvia', 'Lithuania', 'Bessarabia'].map((nm) => after.byName[nm].ctrl)).toEqual(['SOV', 'SOV', 'SOV', 'ROM']);
    // (the switch's row on OPTIONS: its name and the beginning of its words, from the 3D game's own source)
    const pc = read('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
    expect(pc).toContain('Add(TEXT("annexasksrule"), TEXT("The cabinet asks first"), TEXT("Where the course of the war would hand your country land you gave no order for, such as the Baltic states to the Soviet Union, your war cabinet asks you first:');
    says('"The cabinet asks first"');
    says('"Where the course of the war would hand your country land you gave no order for, such as the Baltic states to the Soviet Union, your war cabinet asks you first: ..."');
  }, 120000);

  it('the Soviet Union, December 1941: four alarm lines, and a month\'s card that leads with the town lost', () => {
    load('feel3-sov-dec1941');
    const v = TC().view();
    expect(v.date).toBe('December 1941');
    // (armies wait: the steps press END THE MONTH twice; 23 since find 10 of the playtest of 24 December 2026: Kharkov's has nothing worth doing)
    expect(v.round.bright).toBe(23);
    says('23 armies wait');
    expect(v.alarms.map((a: { case: string }) => a.case)).toEqual(['stands', 'stands', 'stands', 'more']);
    for (const l of v.alarms[0].lines) says(l);
    says(`"${v.alarms[1].lines[0]}"`); says(`"${v.alarms[2].lines[0]}"`);
    for (const l of v.alarms[3].lines) says(l);
    // (no alarm asks for an attack its own card gives less than an even chance: the weak help is told to stay)
    for (const a of v.alarms.slice(0, 3)) for (const l of a.lines as string[]) if (/too weak/.test(l)) expect(l).toContain('Keep it at ');
    const out = TC().endMonth();
    expect(out.view.date).toBe('January 1942');
    const lead = out.month.lead;
    expect([lead.headline, lead.stamp, lead.line]).toEqual(['Tula is lost', 'LOST', 'Its 2 factories are lost to you.']);
    says('"Tula is lost"'); says(`"${lead.line}"`);
    // (the button that unfolds every row, pressed in step 019: the 3D game presses it by these words)
    // (19 with the fourth round: Stalino's two raids and the two sinkings in the Black Sea are one row each. 21 with the
    // fifth: "Take back Odessa" is set aside for the great front, and "Free the Soviet Union" is set, a line each. 18
    // with the seventh: the raids on the fieldworks at Novgorod, Moscow, Tula and Kursk, told as raids on their rail yards
    // until then, are one row.)
    expect(out.month.count).toBe('ALL 18 REPORTS');
    const rows = out.month.rows as { place: string; tag: string; text: string; figures: { value: string; label: string }[] }[];
    const at = (place: string): typeof rows => rows.filter((r) => r.place === place);
    expect(at('Tula')).toEqual([]);
    expect(at('Tula rail yard')).toEqual([]);
    expect(at('Four provinces').map((r) => [r.tag, r.text])).toEqual([['HIT', 'Their bombers broke up the fieldworks at Novgorod, Moscow, Tula and Kursk.']]);
    expect(at('Novgorod').map((r) => [r.tag, r.text, r.figures[0].value])).toEqual([['LOST', 'The line broke: 126,890 men taken prisoner.', '178,080']]);
    says('"Novgorod", LOST, "The line broke: 126,890 men taken prisoner."'); says('178,080 men lost');
    expect(at('Karelia').map((r) => [r.tag, r.text])).toEqual([['WON', 'Starved out after a siege of 2 months, Viipuri surrenders to Soviet forces.']]);
    says('"Karelia", WON, "Starved out after a siege of 2 months, Viipuri surrenders to Soviet forces."');
    expect(out.view.alarms).toHaveLength(4);
    expect(out.view.alarms[3].lines[0].startsWith('29 more places on your home ground')).toBe(true);
    says('"29 more places on your home ground"');
    // (the words the step file presses are the words on the button)
    expect(steps.split('\n')).toContain(`press\t${out.month.count}`);
  }, 120000);

  it('Britain, November 1940: Cairo threatened leads the list in amber, and the aim is a campaign', () => {
    load('feel3-uk-nov1940');
    const v = TC().view();
    expect(v.date).toBe('November 1940');
    expect(v.todo.slice(0, 2).map((t: { t: string; tone?: number }) => [t.t, t.tone])).toEqual([['CAIRO IS THREATENED', 1], ['NEXT AIM: CLEAR NORTH AFRICA', undefined]]);
    says(`"${v.todo[0].tip}"`);
    const entry = TC().page('goals').sections.find((s: { heading: string }) => s.heading.startsWith('NEXT AIM'));
    expect(entry.heading).toBe('NEXT AIM  \u00B7  CLEAR NORTH AFRICA');
    says('"NEXT AIM \u00B7 CLEAR NORTH AFRICA"');
    expect(entry.text.split('\n')).toHaveLength(3);
    for (const line of entry.text.split('\n')) says(`"${line}"`);
    expect(entry.rows[0].title).toBe('\u25CB  No enemy province left in North Africa');
    expect(entry.rows[0].lines).toEqual(['19 provinces there are still in enemy hands. The nearest to take is Mersa Matruh.']);
    says(`"${entry.rows[0].lines[0]}"`);
    expect(entry.rows[0].buttons.map((b: { label: string }) => b.label)).toEqual(['GO THERE']);
  }, 60000);

  it('Britain, January 1946: the list\'s first row is the end of the war, and it opens the last act', () => {
    load('feel3-uk-jan1946');
    const v = TC().view();
    expect([v.todo[0].t, v.todo[0].tone, v.todo[0].k]).toEqual(['THE WAR IS DECIDED: CHOOSE ITS END', 1, 'page:lastact']);
    expect(v.todo[0].t).toHaveLength(34);
    says(`"${v.todo[0].tip}"`);
    const page = TC().page('lastact');
    expect([page.title, page.headline]).toEqual(['THE LAST ACT', 'The war is decided']);
    says('the page THE LAST ACT, headed "The war is decided"');
  }, 60000);

  it('Britain, September 1939: the run stops for the first raid on London, then passes two months of raids and a fight at sea', () => {
    const door = TC().starts() as { level: string; depth: string; history: number };
    TC().start({ human: 'UK', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: SHIP });
    TC().r2Ship(SHIP);
    expect(todo()[0]).toBe('NEXT AIM: A FOOTHOLD OVER THE SEA');
    const first = quiet();
    expect([first.months, first.line, first.list]).toEqual([1, 'One month passed: it is now October 1939. Stopped because: Enemy aircraft raided London, your capital, for the first time in this war.', []]);
    says(`"${first.line}"`);
    const second = quiet();
    expect(second.months).toBe(2);
    expect(second.line).toBe('Two quiet months passed: it is now December 1939. Stopped because: Your ships fought in the North Sea: the German battleship Gneisenau went down.');
    says(`"${second.line}"`);
    expect(second.list).toEqual(['The treasury went from 3,407 to 6,598.', 'London was raided in October 1939: no aircraft lost, 2 shot down. Your own aircraft went out three times: 10 aircraft lost, 4 shot down. Your ships fought once in the North Sea: one ship lost, six sunk.', 'November 1939: 3 corps wait for ships (MOVE THE ARMY ships them out).']);
    for (const l of second.list) says(`"${l}"`);
  }, 120000);
});
