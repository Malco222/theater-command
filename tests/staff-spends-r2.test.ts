// Release 2: A STAFF THAT SPENDS (src/campaign/staffspends.ts, behind 'staffspendsrule'). The campaign playtest of
// 24 December 2026, third round, find 2: handing recruitment and the towns to the staff is the cure for the chores, and
// the staff hoarded: Romania at the default share of 50% ordered its first corps after fourteen months, and held 60,905
// unspent after seventy-two.
//
// What is pinned here, through the doorway the 3D game uses: a war nobody plays is the same save with the rule and
// without it; with the rule on and every desk in the player's own hands his war differs by the rule's own flags alone; a
// small country's staff raises its first corps within the year's half, at the size the money allows, builds in the
// towns with what is left and lets no money pile up; one line a month says what was spent and what is left, and its
// figure of what is left is the treasury's; the share he sets is a share of what comes in, and the rest of that is there
// for him; with recruitment alone on the staff's desk no town is built in; a great country's staff goes on buying corps
// of full size; and the staff's page, its buttons and the month's card say so.
//
// Not pinned: how whole wars go (the measures are in the find's report), and the 3D game's own row for the switch.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { DEPTH } from '../src/campaign/depth';
import { BUDGET, income, specOf, upkeepTotal } from '../src/campaign/economy';
import { staffShort } from '../src/campaign/monthcard';
import { loadGame, saveGame } from '../src/campaign/save';
import { setStaffSpends, spendsNow, staffMay, staffReserve, staffSpendsOn } from '../src/campaign/staffspends';
import type { Build, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Said { ok: boolean; note: string }
interface Page { sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: { label: string; tip: string }[] }[] }[] }
const text = (): string => (TC().save() as { text: string }).text;
const game = (): Game => loadGame(text())! as Game;
const act = (a: string): Said => TC().act(a) as Said;
const endMonth = (): { month?: { staff: { text: string; tip: string }[] } } => TC().endMonth() as { month?: { staff: { text: string; tip: string }[] } };
const page = (): Page => TC().page('staff') as Page;
const shown = (pp: number): number => Math.floor(pp * BUDGET.scale + 1e-6);

// The switches the 3D game ships ON (Release2Ship.cpp), with the rule's own word and without it.
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
const WITHOUT: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true' && m[2] !== 'staffspendsrule') WITHOUT.push(m[2]);
const WITH = [...WITHOUT, 'staffspendsrule'];

function start(human: string | null, ship: string[] = WITH): void {
  const door = TC().starts() as { level: string; depth: string };
  TC().start({ human, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, ship });
  TC().r2Ship(ship);
}
const fresh = (g: Game, nat: string, what: string): Build[] => g.nations[nat].queue.filter((b) => b.what === what && b.ordered === g.turn);
/** The staff's line of this month's news at recruitment's desk or the towns'. */
const line = (g: Game): string[] => g.headlines.filter((h) => h.turn === g.turn && (h.desk === 'build' || h.desk === 'towns')).map((h) => h.text);

describe('the switch', () => {
  it('a war nobody plays is the same save with the rule on the list and without it', () => {
    const saves: string[][] = [];
    for (const ship of [WITH, WITHOUT]) {
      start(null, ship);
      const mine = [text()];
      for (let i = 0; i < 3; i++) { endMonth(); mine.push(text()); }
      const asked = act('staffspendsrule:on');
      expect(asked.ok).toBe(false);
      expect(asked.note).toBe('Only the staff of a player of the grand campaign spends by this rule.');
      mine.push(text());
      saves.push(mine);
    }
    expect(saves[0]).toEqual(saves[1]);
    expect(saves[0][3]).not.toMatch(/spend:|staffspends/);
  }, 240000);

  it('with his desks in his own hands, and with the towns alone handed over, his war differs by the rule\'s own flags and nothing else', () => {
    for (const desk of ['', 'desk:towns:staff']) {
      const wars: Game[] = [];
      for (const ship of [WITH, WITHOUT]) {
        start('ROM', ship);
        if (desk) expect(act(desk).ok).toBe(true);
        for (let i = 0; i < 3; i++) endMonth();
        wars.push(game());
      }
      const [on, off] = wars;
      expect(Object.keys(on.flags).filter((k) => /spend/.test(k)).sort()).toEqual(['r2:staffspendsrule', 'spend:on']);
      expect(spendsNow(on, 'ROM')).toBe(false);
      delete on.flags['spend:on']; delete on.flags['r2:staffspendsrule'];
      expect(saveGame(on)).toBe(saveGame(off));
    }
  }, 240000);

  it('switched off, it leaves no flag in the save, and the staff\'s page has its old words', () => {
    start('ROM');
    act('desk:build:staff'); act('desk:towns:staff');
    expect((TC().view() as { staffSpends: boolean }).staffSpends).toBe(true);
    const off = act('staffspendsrule:off');
    expect(off.ok).toBe(true);
    expect(off.note).toBe('Your staff spends a share of the treasury as it stands, buys corps of full size only, and builds in your towns with a tenth of the income.');
    expect(Object.keys(game().flags).filter((k) => k.startsWith('spend:'))).toEqual([]);
    expect(page().sections.find((x) => x.heading === 'WHAT YOUR STAFF MAY SPEND')!.text).toMatch(/^Your staff may spend 50% of the treasury in a month on what it builds\. /);
    expect(act('staffspendsrule:on').note).toMatch(/ It begins next month\.$/);
    expect(staffSpendsOn(game())).toBe(true);
  }, 60000);
});

describe('a small country with recruitment and towns on the staff\'s desk, at the default share', () => {
  it('raises its first corps within half a year, builds with the rest, lets no money pile up, and says each month what it did', () => {
    start('ROM');
    act('desk:build:staff'); act('desk:towns:staff');
    let corps = 0, built = 0, quiet = 0, most = 0;
    const said: string[] = [];
    for (let i = 0; i < 12; i++) {
      const g = game(), n = g.nations.ROM, now = fresh(g, 'ROM', 'corps'), towns = fresh(g, 'ROM', 'civic');
      // One line a month at most, and only of a month in which something was done.
      const told = line(g);
      expect(told.length).toBeLessThanOrEqual(1);
      if (now.length || towns.length) {
        expect(told[0]).toMatch(/^Your staff spent [\d,]+: .+\. [\d,]+ kept back\./);
        // What is left, as it says it, is what the treasury holds.
        expect(Number(/([\d,]+) kept back/.exec(told[0])![1].replace(/,/g, ''))).toBe(shown(n.pp));
        said.push(told[0]); quiet = 0;
      } else quiet++;
      if (!corps && now.length) expect(i).toBeLessThan(6);
      corps += now.length; built += towns.length; most = Math.max(most, n.pp);
      expect(n.pp).toBeGreaterThanOrEqual(0);
      // Never long idle once the first money is there: it saves two months at most for a corps.
      if (i > 5) expect(quiet).toBeLessThanOrEqual(3);
      endMonth();
    }
    // (With Quick building, which ships on since 24 December 2026, more of its money goes to troops: it can raise them.)
    expect(corps).toBeGreaterThan(0);
    expect(built).toBeGreaterThan(2);
    expect(corps + built).toBeGreaterThan(6);
    // The dearest thing it ever saves for is a corps of full size, over its reserve and the player's own half of the month.
    const g = game();
    expect(most).toBeLessThanOrEqual(specOf(g, 'inf')!.cost + staffReserve(g, 'ROM') + 2 * income(g, 'ROM'));
    // The first of them is smaller than the usual corps, and is called what it is.
    expect(said.some((t) => /an infantry corps of (one|two) divisions? at Bucharest/.test(t))).toBe(true);
    expect(said.some((t) => /a market hall/.test(t))).toBe(true);
  }, 240000);

  it('builds nothing where only recruitment is the staff\'s, and leaves the rest in the treasury', () => {
    start('ROM');
    act('desk:build:staff'); act('desk:towns:own');
    let corps = 0;
    for (let i = 0; i < 9; i++) {
      const g = game();
      corps += fresh(g, 'ROM', 'corps').length;
      expect(g.nations.ROM.queue.filter((b) => b.what === 'civic').length).toBe(0);
      endMonth();
    }
    expect(corps).toBeGreaterThan(0);
  }, 240000);
});

describe('the share he sets', () => {
  it('is a share of what comes in: the rest of the month is his, and what lies over the reserve from before goes to work', () => {
    start('ROM');
    act('desk:build:staff'); act('desk:towns:staff');
    const g = game(), n = g.nations.ROM;
    const gain = income(g, 'ROM') - upkeepTotal(g, 'ROM'), keep = staffReserve(g, 'ROM');
    expect(gain).toBeGreaterThan(0);
    for (const cap of DEPTH.cap.steps) {
      g.flags['dk:cap'] = cap;
      // A treasury at its reserve before the month: the share of the month, no more.
      n.pp = keep + gain;
      expect(staffMay(g, 'ROM')).toBeCloseTo(gain * cap / 100, 6);
      // Money left from before, over the reserve: all of it as well, and his own part of the month stays.
      n.pp = keep + gain + 100;
      expect(staffMay(g, 'ROM')).toBeCloseTo(100 + gain * cap / 100, 6);
      expect(n.pp - staffMay(g, 'ROM')).toBeCloseTo(keep + gain * (1 - cap / 100), 6);
      // It never takes the treasury under its reserve, not even out of the month's own money.
      n.pp = keep + 1;
      expect(staffMay(g, 'ROM')).toBeCloseTo(Math.min(1, gain * cap / 100), 6);
      n.pp = keep - 1;
      expect(staffMay(g, 'ROM')).toBe(0);
      // In debt: nothing.
      n.pp = -5;
      expect(staffMay(g, 'ROM')).toBe(0);
    }
    // Where he runs his towns himself, what he saves is touched by the share alone.
    g.flags['dk:cap'] = 25; g.flags['dk:towns'] = 0;
    n.pp = keep + gain + 100;
    expect(staffMay(g, 'ROM')).toBeCloseTo((100 + gain) / 4, 6);
  }, 60000);

  it('the staff\'s page says so, and so do its buttons and what a press answers', () => {
    start('ROM');
    act('desk:build:staff'); act('desk:towns:staff');
    const at = (): Page['sections'][number] => page().sections.find((x) => x.heading === 'WHAT YOUR STAFF MAY SPEND')!;
    const keep = shown(staffReserve(game(), 'ROM')).toLocaleString('en-US');
    expect(at().text.replace(keep, 'KEEP')).toMatch(/^Your staff may spend 50% of what comes in each month, once the forces are paid for, and what lies in the treasury from earlier months over a reserve of KEEP, which it never touches\. The other 50% is left to you for the month\. [\d,]+ is left of this month's allowance\.$/);
    expect(at().rows[0].title).toBe("The staff's share");
    expect(at().rows[0].buttons.find((b) => b.label === '75%')!.tip).toBe('Let the staff spend up to 75% of what comes in each month, and what is left over from earlier months, down to its reserve.');
    expect(act('cap:100').note).toBe('Your staff may spend up to 100% of what comes in each month, and what is left over from earlier months, down to its reserve.');
    expect(at().text.replace(keep, 'KEEP')).toMatch(/^Your staff may spend 100% of what comes in each month, once the forces are paid for, and what lies in the treasury from earlier months over a reserve of KEEP, which it never touches\. [\d,]+ is left/);
    const desk = page().sections.find((x) => x.heading === 'THE SIX DESKS')!.rows.find((r) => r.title.startsWith('Recruitment'))!;
    expect(desk.lines[0]).toMatch(/ orders aircraft\. It spends the share of the month's money you allow it, raises a smaller corps where a full one is out of reach, and lets no money pile up beyond a reserve\.$/);
  }, 60000);
});

describe('saving for a corps of full size', () => {
  it('ends after two months, where the money laid by is eaten up: then it raises a smaller one', () => {
    start('ROM');
    act('desk:build:staff'); act('desk:towns:staff');
    const seen: string[] = [];
    for (let i = 0; i < 4 && !seen.some((x) => x.startsWith('corps')); i++) {
      // Every month the treasury stands where a corps of full size is two months away: two months' gain short.
      const was = game();
      was.nations.ROM.pp = staffReserve(was, 'ROM') + specOf(was, 'inf')!.cost - 2 * (income(was, 'ROM') - upkeepTotal(was, 'ROM'));
      expect((TC().load(saveGame(was)) as { ok?: boolean } | null)?.ok).not.toBe(false);
      endMonth();
      const g = game(), corps = fresh(g, 'ROM', 'corps');
      seen.push(corps.length ? `corps of ${corps[0].divs}` : `saving ${g.flags['spend:near']}`);
    }
    expect(seen).toEqual(['saving 2', 'saving 2', expect.stringMatching(/^corps of [12]$/)]); // (three divisions are a whole one)
  }, 240000);
});

describe('a great country', () => {
  it('goes on raising corps of full size', () => {
    start('GER');
    act('desk:build:staff'); act('desk:towns:staff');
    let corps = 0;
    for (let i = 0; i < 6; i++) {
      const g = game();
      for (const b of fresh(g, 'GER', 'corps')) if (b.kind !== 'mg' && b.kind !== 'mor' && b.kind !== 'eng' && !b.elite && b.cadre === undefined) { corps++; expect(b.divs).toBe(specOf(g, b.kind!)!.divs); }
      expect(line(g).length).toBeLessThanOrEqual(1);
      endMonth();
    }
    expect(corps).toBeGreaterThan(0);
  }, 240000);
});

describe('the month\'s card', () => {
  it('gives the line whole in the 3D game, and in fewer words where the room is short', () => {
    const t = 'Your staff spent 4,200: an infantry corps at Bucharest and two market halls. 3,100 kept back.';
    expect(staffShort('build', t, Infinity)).toBe('Build: 4,200 spent on an infantry corps at Bucharest and two market halls; 3,100 kept back');
    expect(staffShort('build', t)).toBe('Build: 4,200 spent, 3,100 kept back');
    expect(staffShort('build', 'Your staff spent 500 in your towns. 3,100 kept back.', Infinity)).toBe('Build: 500 spent on your towns; 3,100 kept back');
  });
});

it('the rule is refused outside a grand campaign with a player', () => {
  start(null);
  expect(setStaffSpends(game(), true)).toBe(false);
}, 60000);

it('the rule has its row on OPTIONS as well as on the ship list', () => {
  const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/Campaign/${f}`, import.meta.url), 'utf8') as string;
  const controller = src('CampaignPlayerController.cpp');
  expect(controller).toMatch(/Add\(TEXT\("staffspendsrule"\), TEXT\("The staff spends"\), TEXT\("With recruitment on your staff's desk [^"]+"\),\s+Now\.bStaffSpends \? TEXT\("ON"\) : TEXT\("OFF"\), Now\.bStaffSpends\);/);
  expect(controller).toContain('Id == TEXT("staffspendsrule") || ');
  expect(controller).toContain('Id == TEXT("staffspendsrule") ? Now.bStaffSpends : ');
  expect(src('CampaignSession.cpp')).toContain('Object->TryGetBoolField(TEXT("staffSpends"), Out.bStaffSpends);');
  expect(src('CampaignView.h')).toMatch(/\tbool bStaffSpends = false;/);
  expect(src('CampaignOptionShelves.h')).toContain('{ TEXT("staffspendsrule"), TEXT("war") }');
  expect(cpp).toMatch(/\{ TEXT\("staffspends"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("staffspendsrule"\), true,/);
});
