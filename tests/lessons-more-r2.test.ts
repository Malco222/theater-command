// The guided start's December pass: the four staff notes after FIRST COMMAND's ten (goals, a town, an agent, a report
// that may be false), the Guide's fifth group and its switch in an ordinary war, and the 3D game's lines that carry them.
// src/campaign/lessons.ts, data/campaign/lessons.json, unreal/TheaterCommand/Rules/campaign-bridge.ts.
// @ts-nocheck
import { readFileSync } from 'node:fs';
import { beforeEach, describe, expect, it } from 'vitest';
import { CLOSING, LESSONS, MORE, MORE_LABEL, currentMore, moreDeed, readNotebook, showAgain, waitingCount } from '../src/campaign/lessons';
import { loadGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const TC = () => (globalThis as any).TC;
const read = (path: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${path}`, import.meta.url), 'utf8');
/** The rules a war of his is played with: the ship list's own rows that are on. */
const SHIP: string[] = [];
for (const m of read('Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

const game = () => loadGame(TC().save().text)!;
const TEN = LESSONS.map((l) => l.id);
const note = () => TC().lessonNow({}).note;
const words = (t: string): number => t.trim().split(/\s+/).length;
/** FIRST COMMAND, as its door opens it, with the ten done and the closing note closed. */
function begin(months: number, done: string[] = [...TEN, CLOSING.id], first = true): void {
  TC().notebook({ on: true, set: false, done, later: [], tips: ['kept', 'cut'] });
  TC().start({ human: 'GER', view: 'grand', seed: 7, world: true, level: 'cadet', depth: 'field', first, ship: SHIP });
  TC().r2Ship(SHIP);
  if (first) TC().notebook({ on: true, set: false, done, later: [], tips: ['kept', 'cut'] }); // (the door's own "all ten again" taken back: this war is past them)
  for (let k = 0; k < months; k++) TC().endMonth();
}

beforeEach(() => { (globalThis as any).TC_HOME_FRONT = 1; (globalThis as any).TC_BUILD_DOOR = 1; });

describe('the four notes after the ten', () => {
  it('are four, in their own count, 30 words at most, one deed each and no red word', () => {
    expect(MORE.map((l) => l.id)).toEqual(['goals', 'town', 'agent', 'report']);
    expect(MORE.map((l) => l.n)).toEqual([1, 2, 3, 4]);
    expect(LESSONS).toHaveLength(10);
    for (const l of MORE) {
      expect(words(l.text), l.id).toBeLessThanOrEqual(30);
      expect(l.deed.length, l.id).toBeGreaterThan(5);
      expect(l.text).not.toMatch(/[\u2013\u2014]|!/);
      expect(LESSONS.some((t) => t.id === l.id)).toBe(false);
    }
    // (later in the war than the ten, a month between each)
    expect(MORE.map((l) => l.months)).toEqual([4, 5, 6, 7]);
  });

  it('wait for the ten and their closing note, and come one a month in their order', () => {
    begin(4);
    const g = game(), all = () => true;
    const book = (done: string[]) => readNotebook({ on: true, done });
    expect(currentMore(g, book(TEN), all)).toBeNull();
    // (With one of the ten still open they wait for their months alone: lessons-newcomer-r2.test.ts.)
    g.turn -= 1;
    expect(currentMore(g, book(TEN.slice(1)), all)).toBeNull();
    g.turn += 1;
    expect(currentMore(g, book(TEN.slice(1)), all)?.id).toBe('goals');
    const b = book([...TEN, CLOSING.id]);
    expect(currentMore(g, b, all)?.id).toBe('goals');
    expect(currentMore(g, b, (due) => due === 'town')).toBeNull(); // (its months have not gone by)
    expect(currentMore(g, b, all, g.turn)).toBeNull(); // (one was closed this month)
    g.turn += 3;
    expect(moreDeed(g, b, 'goals')?.id).toBe('goals');
    expect(moreDeed(g, b, 'goals')).toBeNull();
    expect(currentMore(g, b, all, g.turn - 1)?.id).toBe('town');
    // (done before its note came: it earns its stamp and its note never comes)
    expect(moreDeed(g, b, 'agent')?.id).toBe('agent');
    expect(moreDeed(g, b, 'town')?.id).toBe('town');
    expect(currentMore(g, b, all)?.id).toBe('report');
  });

  it('keeps what was done in the notebook, and shows one again without undoing the ten', () => {
    const b = readNotebook({ on: true, done: [...TEN, CLOSING.id, 'goals', 'nonsense'], later: ['town'] });
    expect(b.done).toContain('goals');
    expect(b.done).not.toContain('nonsense');
    expect(waitingCount(b)).toBe(1);
    showAgain(b, 'goals');
    expect(b.done).toEqual([...TEN, CLOSING.id]);
    showAgain(b, TEN[2]);
    expect(b.done).not.toContain(CLOSING.id);
  });
});

describe('through the 3D game\'s doorway, in FIRST COMMAND', () => {
  it('goals: its note comes in the fifth month, and opening GOALS is its deed', () => {
    begin(3);
    expect(note()).toBeNull();
    TC().endMonth();
    expect(note()).toMatchObject({ kind: 'lesson', id: 'goals', n: 1, of: 4, due: 'goals' });
    expect(TC().page('goals', -1).sections.length).toBeGreaterThan(1);
    const after = TC().lessonNow({});
    expect(after.stamped).toEqual(['goals']);
    expect(after.note).toBeNull();
    // the next month brings the next
    TC().endMonth();
    expect(note()).toMatchObject({ id: 'town', n: 2, of: 4 });
  }, 120000);

  it('a town: one building ordered on THE HOME FRONT, though the staff runs the desk', () => {
    begin(5, [...TEN, CLOSING.id, 'goals']);
    expect(note()?.id).toBe('town');
    const ready = TC().page('home', -1).home.towns.find((t: any) => t.best?.ok);
    expect(ready).toBeTruthy();
    expect(TC().act(ready.best.act).ok).toBe(true);
    expect(TC().lessonNow({}).stamped).toEqual(['town']);
    // (a corps raised is lesson 10's deed, and no town's)
    begin(5, [...TEN, CLOSING.id, 'goals']);
    const raise = TC().page('home', -1).home.raise.find((r: any) => r.ok);
    TC().act(raise.act);
    expect(TC().lessonNow({}).stamped).toEqual([]);
  }, 120000);

  it('an agent: sent on the map, from the province the note names', () => {
    begin(6, [...TEN, CLOSING.id, 'goals', 'town']);
    let n = note();
    if (!n) { expect(TC().act('spy:recruit').ok).toBe(true); TC().endMonth(); n = note(); }
    expect(n).toMatchObject({ id: 'agent', n: 3, of: 4 });
    const s = game(), a = s.intel.agents.find((x: any) => x.nat === 'GER' && x.reg === n.region)!;
    expect(a).toBeTruthy();
    const sent = s.regions[a.reg].nb.some((to: number) => TC().act(`spy:send:${a.id}`, to).ok);
    expect(sent).toBe(true);
    expect(TC().lessonNow({}).stamped).toEqual(['agent']);
  }, 120000);

  it('a report: one line photographed or a patrol sent, once there is one to check', () => {
    begin(7, [...TEN, CLOSING.id, 'goals', 'town', 'agent']);
    // An agent to the enemy's ground, so that the report has a line to check.
    let n = note();
    for (let k = 0; k < 6 && !n; k++) {
      const s = game();
      for (const a of s.intel.agents.filter((x: any) => x.nat === 'GER')) {
        const foe = s.regions.find((r: any) => s.nations.GER.atWar.includes(r.ctrl) && r.units.length > 0 && r.nb.some((b: number) => s.regions[b].ctrl === 'GER'));
        if (foe) TC().act(`spy:send:${a.id}`, foe.id);
      }
      if (!s.intel.agents.some((x: any) => x.nat === 'GER')) TC().act('spy:recruit');
      TC().endMonth();
      n = note();
    }
    expect(n).toMatchObject({ id: 'report', n: 4, of: 4 });
    const page = TC().page('spyreport', -1);
    const can = page.sections.flatMap((x: any) => x.rows ?? []).flatMap((r: any) => r.buttons ?? []).find((b: any) => b.ok && /^spyrep:(photo|patrol):/.test(b.act));
    expect(can).toBeTruthy();
    expect(TC().act(can.act).ok).toBe(true);
    expect(TC().lessonNow({}).stamped).toEqual(['report']);
    // that was the last: nothing more comes
    TC().endMonth();
    expect(note()).toBeNull();
  }, 200000);

  it('LATER puts one away for the Guide, and a note asked for by name comes back at once', () => {
    begin(4);
    expect(note()?.id).toBe('goals');
    expect(TC().lessonAct('later').note).toBeNull();
    const rows = () => TC().guide({}).groups.at(-1);
    expect(rows().label).toBe(MORE_LABEL);
    expect(rows().rows.map((r: any) => r.state)).toEqual(['now', 'later', 'later', 'later']);
    expect(TC().guide({}).waiting).toBe(1);
    // A line still to come can be read where it stands in the Guide (the screens' check, 26 December 2026: with the notes
    // off, or before their moment, how to attack could be read nowhere). The one that waits brings its note instead.
    const all = TC().guide({}).groups.flatMap((x: any) => x.rows);
    for (const r of all) expect(typeof r.text, r.id).toBe(r.state === 'now' ? 'undefined' : 'string');
    expect(all.filter((r: any) => r.text && r.text.length < 40)).toEqual([]);
    expect(TC().guide({}).state).toMatch(/Press a line to read it\.$/);
    TC().lessonAct('back:goals');
    expect(note()?.id).toBe('goals');
    TC().page('goals', -1);
    expect(rows().rows[0].state).toBe('done');
    TC().lessonAct('again:goals');
    expect(note()?.id).toBe('goals');
  }, 120000);

  it('the closing note has its month to itself', () => {
    begin(5, TEN);
    expect(note()?.kind).toBe('closing');
    TC().lessonAct('close');
    expect(note()).toBeNull();
    TC().endMonth();
    expect(note()?.id).toBe('goals');
  }, 120000);
});

describe('the Guide', () => {
  it('lists the ten and the four in five groups', () => {
    begin(0, []);
    const guide = TC().guide({});
    expect(guide.groups).toHaveLength(5);
    expect(guide.groups.flatMap((x: any) => x.rows).map((r: any) => r.id)).toEqual([...TEN, 'goals', 'town', 'agent', 'report']);
    expect(guide.head).toBe('The ten lessons, and four more');
    expect(guide.on).toBe(true);
  }, 60000);

  it('its switch works in an ordinary war: off as it comes, on once he says so, and off again', () => {
    begin(0, [], false);
    const on = () => [TC().guide({}).on, TC().lessonNow({}).on];
    expect(on()).toEqual([false, false]);
    TC().lessonAct('on');
    expect(on()).toEqual([true, true]);
    expect(note()?.id ?? TC().lessonNow({}).laid?.id).toBeTruthy();
    TC().lessonAct('off');
    expect(on()).toEqual([false, false]);
    // (a note asked for by name turns them on again)
    TC().lessonAct('again:march');
    expect(on()).toEqual([true, true]);
  }, 60000);

  it('the practice battle\'s ask brings switched-off notes back in FIRST COMMAND, and none into an ordinary war', () => {
    begin(0, [], false);
    TC().lessonAct('off');
    TC().lessonAct('field');
    expect(TC().guide({}).on).toBe(false);
    begin(0, []);
    TC().lessonAct('off');
    expect(TC().guide({}).on).toBe(false);
    TC().lessonAct('field');
    expect(TC().guide({}).on).toBe(true);
    // (and notes he keeps on in every war stay so)
    begin(0, [], false);
    TC().lessonAct('on');
    TC().lessonAct('field');
    expect(TC().guide({}).on).toBe(true);
  }, 60000);

  it('a player who had the notes off has them in FIRST COMMAND, and in no war after it until he says so', () => {
    TC().notebook({ on: false, set: true, done: [], later: [], tips: [] });
    TC().start({ human: 'GER', view: 'grand', seed: 7, world: true, level: 'cadet', depth: 'field', first: true });
    expect(TC().guide({}).on).toBe(true);
    TC().start({ human: 'GER', view: 'grand', seed: 7, world: true, level: 'cadet', depth: 'field' });
    expect(TC().guide({}).on).toBe(false);
  }, 60000);
});

describe('the 3D game\'s lines', () => {
  const pc = read('Campaign/CampaignPlayerController.cpp'), hud = read('Campaign/CampaignHUD.cpp');
  it('point each note at a thing the screen has by that name', () => {
    for (const name of ['goals', 'spies', 'slimmenu', 'townbuild', 'arsenal', 'order']) {
      expect(hud, name).toContain(`Aimed(TEXT("${name}"),`);
      expect(pc, name).toContain(`TEXT("${name}")`);
    }
    expect(pc).toContain('OnScreen(TEXT("act:open:spyreport"))');
  });
  it('lesson 10 says its second words on THE HOME FRONT, and is asked again when that opens or shuts', () => {
    expect(pc).toContain('SetLessonPageOpen(bArsenalOpen || (IsBuildDoorStyle() && IsHomeFrontOpen()))');
    expect(pc).toContain('(IsHomeFrontOpen() ? 16u : 0u)');
  });
  it('the picture steps\' notebook is one with the ten and their closing note done, and the step player knows its presses', () => {
    const kept = JSON.parse(readFileSync(new URL('../unreal/TheaterCommand/Tools/field_notes/guide-notebook.json', import.meta.url), 'utf8'));
    expect(readNotebook(kept).done).toEqual([...TEN, CLOSING.id]);
    const player = read('Campaign/CampaignStepPlayer.cpp');
    for (const verb of ['guide', 'note']) expect(player).toContain(`Verb == TEXT("${verb}")`);
    expect(player).toContain('Page == TEXT("lessons")');
  });
  it('How to play has goals, spies and towns on their own, and keeps the switched sentences beside their sections', () => {
    const page = pc.slice(pc.indexOf('::OpenHowToPlay()'), pc.indexOf('::CloseDocument()'));
    const order = ['WHAT WINNING MEANS', 'MOVING AN ARMY', 'ATTACKING', 'WAR AND PEACE', 'YOUR SPIES', 'THE FOG OF WAR AND THE LAST ACT', 'YOUR TOWNS', 'OIL AND SUPPLIES', 'FINDING YOUR WAY ABOUT'].map((h) => page.indexOf(`TEXT("${h}")`));
    expect(order.every((x) => x > 0)).toBe(true);
    expect([...order].sort((a, b) => a - b)).toEqual(order);
    expect(page.slice(order[1], order[2])).toContain('IsHoldOrderStyle()');
    // (Read by its headings since 26 December 2026: twenty sections stood under one another, 2,400 words of typed text.)
    expect(page).toContain('Guide.bByHeading = true;');
    expect(hud).toContain('PageHeading == Nth');
    expect(page).not.toContain('DIPLOMACY has a door to THE SECRET SERVICE');
  });
});
