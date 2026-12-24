// What a landing, a sailing and a march of months leave behind, and the way over water (release 2; the Pacific playtest
// of 24 December 2026, its asks 1 and 8: A53, J19, J32, J27).
//
// "Guam fell four months after I took its infantry for Marcus Island. Guam kept a guard post of 750 men." The attack card
// had said since round one what an attack leaves empty (leftempty.ts leftEmpty); nothing said it of troops that go away
// over the water or on a march of months. And a march refused for want of a road never said that ships go there. Now:
//
// 1. The landing's card says it in amber under its headline, the tray's foot says it BY SEA (a sailing has no card, and
//    goes at the second click), and a march of more than a month says it in its plan and in the note after the order.
// 2. It names what stays, what the place is to him and who could come for it, as his own side sees; and, where one of
//    several could stay and the rest still have better than an even chance, which.
// 3. It is silent where a real unit stays, where nobody could come, for a march of a month, and of the enemy a landing
//    goes to meet.
// 4. A march refused at the water says that the way is by sea, and the order that does it.
// 5. It is words only: asking writes nothing in the war.
// The wars are started as the 3D game starts them on the whole-world map; nothing in them was set by hand.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

// @ts-ignore (node's own module: the last test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { beforeAll, describe, expect, it } from 'vitest';
import { leftBehind, POST_MOST, realUnit } from '../src/campaign/leftempty';
import { sightOf } from '../src/campaign/intel';
import { loadGame } from '../src/campaign/save';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Plan = { ok: boolean; why: string; verdict: string; under: string; underTone: string; lines: string[] };
type TCApi = {
  starts: () => { level: number; depth: number }; start: (o: object) => unknown; load: (t: string) => unknown; save: () => { text: string };
  reach: (ids: number[]) => unknown; railReach: (ids: number[]) => unknown; seaReach: (ids: number[]) => { ports: number[]; beaches: number[] }; gateLeft: (ids: number[]) => { line: string };
  landingPlan: (ids: number[], to: number) => Plan; marchPlan: (ids: number[], to: number) => { ok: boolean; now: boolean; months: number; line: string };
  approach: (ids: number[], to: number) => { ok: boolean; none: string }; move: (ids: number[], to: number) => { moved: unknown[]; note: string }; bySeaWhy: (ids: number[], to: number) => { why: string };
};
const TC = (globalThis as unknown as { TC: TCApi }).TC;

let g: Game;
/** A war of the grand campaign on the whole-world map, as the door starts it. */
function start(human: string, from?: number): string {
  const door = TC.starts();
  TC.start({ human, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, ...(from ? { from } : {}) });
  const text = TC.save().text;
  g = loadGame(text)!;
  return text;
}
const at = (name: string): number => g.regions.find((r) => r.name === name)!.id;
const all = (name: string): Corps[] => g.regions[at(name)].units.filter((c) => c.nat === g.human && !c.dead);
const one = (place: string, name: RegExp): number => all(place).find((c) => name.test(c.name))!.id;
/** The foot of the army's tray with BY SEA pressed: the 3D game asks where ships could take the hand, and then for the foot. */
const foot = (ids: number[]): string => { TC.seaReach(ids); return TC.gateLeft(ids).line; };

const HAICHOW = 'nobody stays to hold it. Haichow is your harbour, and a Chinese corps stands beside it, at Yencheng.';
const POST = 'only a guard post of 2,625 men stays. Haichow is your harbour, and a Chinese corps stands beside it, at Yencheng.';

describe('Japan, September 1939: her garrisons on the coast of China', () => {
  let war = '';
  beforeAll(() => { war = start('JAP'); }, 120000);

  it('BY SEA, the foot of the tray says what the sailing leaves; asked of a march or a train it says nothing', () => {
    TC.load(war);
    const army = one('Haichow', /^12th Army/), post = one('Haichow', /^Haichow garrison/);
    expect([realUnit(g.corps.find((c) => c.id === army)!), realUnit(g.corps.find((c) => c.id === post)!), POST_MOST]).toEqual([true, false, 0.2]);
    expect(foot([army])).toBe(`If it sails, it takes the last real unit out of Haichow: ${POST}`);
    expect(foot([army, post])).toBe(`If they sail, they take the last real unit out of Haichow: ${HAICHOW}`);
    // The post is no real unit: taking it leaves the army there.
    expect(foot([post])).toBe('');
    // Another order in hand: the foot is not about ships.
    TC.seaReach([army]);
    TC.reach([army]);
    expect(TC.gateLeft([army]).line).toBe('');
    TC.seaReach([army]);
    TC.railReach([army]);
    expect(TC.gateLeft([army]).line).toBe('');
    // Another army picked up: nothing until its own seas are asked.
    TC.seaReach([army]);
    expect(TC.gateLeft([one('Hangchow', /^13th Army/)]).line).toBe('');
  }, 60000);

  it('names the corps that could stay, the lightest that will do, and is silent once it does', () => {
    TC.load(war);
    const army = one('Hangchow', /^13th Army/), guard = one('Hangchow', /^Hangchow garrison/);
    const said = 'the last real unit out of Hangchow: nobody stays to hold it. Hangchow is your harbour, and a Chinese corps stands beside it, at Ningpo. Hangchow garrison (13th Army garrison units) could stay to guard it';
    expect(foot([army, guard])).toBe(`If they sail, they take ${said}.`);
    expect(foot([army])).toBe('');
    expect(foot([guard])).toBe('');
    const card = TC.landingPlan([army, guard], at('Foochow'));
    expect([card.ok, card.underTone, card.under]).toEqual([true, 'amber', `This takes ${said}: the landing is still all but certain without it.`]);
    expect(TC.landingPlan([army], at('Foochow')).under).toBe('');
  }, 60000);

  it('the landing\'s card says it in amber under the headline, and never of the enemy it goes to meet', () => {
    TC.load(war);
    const army = one('Haichow', /^12th Army/);
    const card = TC.landingPlan([army], at('Foochow'));
    expect([card.ok, card.verdict, card.underTone, card.under]).toEqual([true, 'Victory is all but certain', 'amber', `This takes the last real unit out of Haichow: ${POST}`]);
    expect(card.lines).not.toContain('WHAT YOU LEAVE BEHIND'); // (once on the card)
    // Yencheng itself: the one Chinese army beside Haichow is the one this landing attacks.
    const there = TC.landingPlan([army], at('Yencheng'));
    expect([there.ok, there.under]).toEqual([true, '']);
    expect(there.lines).not.toContain('WHAT YOU LEAVE BEHIND');
  }, 60000);

  it('a march of months says it in its plan and in the note after the order; a march of this month does not', () => {
    TC.load(war);
    const army = one('Haichow', /^12th Army/), post = one('Haichow', /^Haichow garrison/), leaves = `This takes the last real unit out of Haichow: ${POST}`;
    const near = TC.marchPlan([army], at('Peiping')), far = TC.marchPlan([army], at('Mukden'));
    expect([near.ok, near.now, near.line]).toEqual([true, true, '']);
    expect([far.ok, far.months, far.line]).toEqual([true, 2, `12th Army (Shantung) marches here over about 2 months, going on by itself as each month opens. ${leaves}`]);
    expect(TC.marchPlan([army, post], at('Mukden')).line).toMatch(new RegExp(`This takes the last real unit out of Haichow: ${HAICHOW}$`));
    expect(TC.marchPlan([post], at('Mukden')).line).not.toMatch(/real unit/);
    const sent = TC.move([army], at('Mukden'));
    expect(sent.note.endsWith(leaves)).toBe(true);
    TC.load(war);
    expect(TC.move([army], at('Peiping')).note).not.toMatch(/real unit/);
  }, 60000);

  it('a march refused at the water says that the way is by sea, and the order that does it', () => {
    TC.load(war);
    const army = one('Hangchow', /^13th Army/), TOKYO = at('Tokyo');
    expect(TC.bySeaWhy([army], TOKYO).why).toBe('');
    // A corps with a move left: the pointer's reason (the Pacific's own words for it, joined on 24 December 2026).
    expect(TC.approach([army], TOKYO).none).toBe("Tokyo lies across the water. Press BY SEA on the army's card, then right-click Tokyo again.");
    // Where a road leads there, no word of ships.
    expect(TC.approach([army], at('Mukden')).none).not.toMatch(/by sea/i);
    // From Tokyo to a town inland: the harbour to sail to is one BY SEA lights for this corps, and the march goes on from there.
    const guards = one('Tokyo', /^Imperial Guards/), none = TC.approach([guards], at('Mukden')).none;
    expect(g.regions[at('Mukden')].port).toBe(false);
    expect(none).toMatch(/^No road of your side's leads to Mukden\. The way there is by sea: press BY SEA in the army's tray, then right-click \w+, and march on from there\.$/);
    expect(TC.seaReach([guards]).ports).toContain(at(/right-click (\w+),/.exec(none)![1]));
    // A corps whose month is spent was told the march's refusal and then the button to press. Since the campaign playtest of
    // the same day (find 11, "Overseas takes two orders and a month's wait per army") the order itself is taken, and its line
    // says the whole way: from a harbour by ship next month, and from beside one by road to it first.
    const gone = (place: string, name: RegExp, to: string): number => { TC.load(war); const id = one(place, name); expect(TC.move([id], at(to)).moved.length).toBe(1); return id; };
    expect(TC.marchPlan([gone('Hangchow', /^13th Army/, 'Tsingtao')], TOKYO)).toMatchObject({ ok: true, line: 'By ship from Tsingtao to Tokyo next month: about a month.' });
    expect(TC.marchPlan([gone('Haichow', /^12th Army/, 'Peiping')], TOKYO)).toMatchObject({ ok: true, line: 'By road to Tientsin, there in a month, then by ship to Tokyo: about 2 months.' });
  }, 60000);

  it('is words only: every one of these askings leaves the war as it was, to the byte of its save', () => {
    TC.load(war);
    const before = TC.save().text;
    for (const place of ['Haichow', 'Hangchow', 'Tokyo']) {
      const ids = all(place).map((c) => c.id);
      foot(ids);
      for (const b of TC.seaReach(ids).beaches) TC.landingPlan(ids, b);
      for (const to of ['Mukden', 'Seoul', 'Tokyo', 'Palau', 'Hangchow']) { TC.marchPlan(ids, at(to)); TC.approach(ids, at(to)); }
    }
    expect(TC.save().text === before).toBe(true);
  }, 60000);

  it('is silent of a place nobody could come for: China has no ships for Tokyo', () => {
    TC.load(war);
    const guards = all('Tokyo');
    expect(guards.some(realUnit)).toBe(true);
    expect(leftBehind(g, 'JAP', guards)).toBe(null);
    expect(foot(guards.map((c) => c.id))).toBe('');
  }, 60000);
});

describe('Britain, August 1940: over the sea, by what his side can see', () => {
  let war = '';
  beforeAll(() => { war = start('UK', 12); }, 120000);

  it('an enemy harbour within the reach of a landing is named, and that he cannot see into it', () => {
    TC.load(war);
    const seen = sightOf(g, 'UK'), corps = all('Palestine'), RHODES = at('Rhodes');
    expect([corps.length, g.regions[RHODES].ctrl, !!seen[RHODES]]).toEqual([1, 'ITA', false]);
    expect(foot([corps[0].id])).toBe('If it sails, it takes the last real unit out of Palestine: nobody stays to hold it. Palestine is your harbour, and the harbour of Rhodes, two seas away, is Italian: you cannot see what stands there.');
    // With Rhodes in his sight the troops there are counted, or, with none there, it is no threat.
    const eyes = seen.slice();
    eyes[RHODES] = 1;
    const x = leftBehind(g, 'UK', corps, -1, eyes), troops = g.regions[RHODES].units.filter((u) => !u.dead && u.nat === 'ITA' && u.kind !== 'fort').length;
    if (troops) expect(x!.comer).toMatchObject({ how: 'port', at: RHODES, dark: false });
    else expect(x === null || (x.comer as { at?: number }).at !== RHODES).toBe(true);
  }, 60000);

  it('where the lines under the headline are red, it is a block of its own in the text, after the fight for the beach', () => {
    TC.load(war);
    const ids = all('Palestine').map((c) => c.id), card = TC.landingPlan(ids, at('Apulia')), said = card.lines.indexOf('WHAT YOU LEAVE BEHIND');
    expect([card.ok, card.underTone]).toEqual([true, 'red']);
    expect(card.under).not.toMatch(/real unit/);
    expect(card.lines.slice(0, 3)).toEqual(['THE FIGHT FOR THE BEACH', '\u00B7 The coast is undefended', '']);
    expect(card.lines.slice(said, said + 3)).toEqual(['WHAT YOU LEAVE BEHIND', '\u00B7 This takes the last real unit out of Palestine: nobody stays to hold it. Palestine is your harbour, and the harbour of Rhodes, two seas away, is Italian: you cannot see what stands there.', '']);
    expect(said).toBe(3);
  }, 60000);

  it('a corps no ship can take is told why; one beside a harbour whose sea is open is sent there first', () => {
    TC.load(war);
    const london = one('London', /^London District/), north = one('Yorkshire', /^Northern Command/), HOME = at('Alexandria');
    // (The rules' own reason, the one BY SEA itself gives for that harbour.)
    expect(TC.bySeaWhy([london], HOME).why).toBe('The enemy holds the sea between.');
    expect(TC.approach([london], HOME).none).toBe("No road of your side's leads to Alexandria. The way there is by sea, but no ship can take London District now. The enemy holds the sea between.");
    expect(TC.approach([north], HOME).none).toBe("No road of your side's leads to Alexandria. The way there is by sea: march to Lancashire, the harbour next door, then press BY SEA in the army's tray.");
  }, 60000);
});

describe('where the 3D game shows the words (its sources, read as the Mac\'s build will compile them)', () => {
  it('puts the tray\'s foot before its hint, asked after the seas are; and the pointer gives a refusal\'s own reason', () => {
    const code = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp', 'utf8') as string;
    expect(code).toContain('const FString Left = Rules->GateLeft(PickedCorps);');
    expect(code).toContain('Tray.Hint = FText::FromString(Left + TEXT(" ") + Tray.Hint.ToString());');
    const seas = code.indexOf('Session->SeaReach(PickedCorps, Ports, Beaches);');
    expect(seas).toBeGreaterThan(0);
    expect(code.indexOf('SetPending(INDEX_NONE); // sets the line that says what to do next', seas)).toBeGreaterThan(seas);
    expect(code).toContain('Road.None.IsEmpty() ? WhyNoAttackOn(TipRegion) : Road.None');
    expect(code).toContain('Notify(Plan.None, 11.0);');
  });
});
