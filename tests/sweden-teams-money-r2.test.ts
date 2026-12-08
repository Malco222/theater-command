// Brian, 8 December 2026, playing the 3D game as Sweden: "I wasn't able to pick 2 research options. I also couldnt build
// any units". Both were the rules working as built, with the screens not saying why:
//  1. A smaller country's second research team is its secret service's, and works the Intelligence branch alone (rider
//     b542). The browser's tree said so; the 3D tree counted it with the others, and every other row said "Every research
//     team is busy" while the header showed a team idle. Now the row and the tree's note say which team is free and what
//     it can take.
//  2. Sweden at peace earns about 554 a month and begins with one month's earnings; the cheapest corps costs 1,800. The
//     build screens said how far short the treasury was; they now say how many months of saving that is.
//  3. Brian's "yes" (8 December 2026) to the neutrals' war sales (bargains.ts, his yes of 22 November): on in the 3D
//     ship list, with its own switch in Options. Sweden sells its ore to Germany and earns about 900 a month.
import { describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { startOpen } from '../src/campaign/staff';
import { startResearch, whyNotResearch } from '../src/campaign/tech';
import { bargainRules } from '../src/campaign/bargains';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Node { id: string; branch: string; state: string; can: boolean; why: string }
const node = (id: string): Node => (TC().tech().nodes as Node[]).find((n) => n.id === id)!;

describe('a smaller country\'s secret service team, on the 3D research tree', () => {
  it('says which team is the secret service\'s, which is idle, and what the free one can take', () => {
    TC().start({ human: 'SWE', view: 'grand', world: true, from: 1 });
    const t0 = TC().tech();
    expect(t0.ok).toBe(true);
    expect(t0.teams).toBe(2);
    expect(t0.spyTeams).toBe(1);
    expect(t0.spyNote).toBe("One of your 2 research teams is the secret service's own: it works only on the Intelligence branch.");

    // One project for the ordinary team: the other rows name the free team and its branch, not "every team is busy".
    expect(TC().techStart('tanks').ok).toBe(true);
    const t1 = TC().tech();
    expect(t1.idle).toBe(1);
    expect(t1.free).toBe(0);
    expect(t1.spyFree).toBe(1);
    expect(t1.spyNote).toMatch(/It is the team standing idle: give it a project from the Intelligence branch\.$/);
    const motor = node('motor');
    expect(motor.can).toBe(false);
    expect(motor.why).toBe("Your one research team is busy. The secret service's team is free, but it works only on the Intelligence branch: give it a project there. For this one, wait for a research team to finish, or stop a project.");
    const agents = node('agents');
    expect(agents.branch).toBe('intel');
    expect(agents.can).toBe(true);

    // The secret service's team at work too: now every team is busy, and the rows say so as before.
    expect(TC().techStart('agents').ok).toBe(true);
    const t2 = TC().tech();
    expect(t2.idle).toBe(0);
    expect(t2.spyNote).toBe("One of your 2 research teams is the secret service's own: it works only on the Intelligence branch.");
    expect(node('motor').why).toBe('Every research team is busy. Wait for one to finish, or stop a project.');
  });

  it('leaves a great power\'s words as they were: it has no secret service team', () => {
    const g = startOpen(createGame(3, 'GER'));
    const ready = ['institutes', 'motor', 'smg', 'heavyguns'].filter((id) => whyNotResearch(g, 'GER', id) === null);
    let started = 0;
    for (const id of ready) if (startResearch(g, 'GER', id)) started++;
    expect(started).toBeGreaterThan(0);
    const left = ['staff', 'depth', 'sonar', 'fleetsubs'].map((id) => whyNotResearch(g, 'GER', id)).filter((w) => w && /busy/.test(w));
    expect(left.length).toBeGreaterThan(0);
    for (const w of left) expect(w).toBe('Every research team is busy. Wait for one to finish, or stop a project.');
  });
});

describe('an order the treasury cannot pay for yet says how many months of saving it is', () => {
  it('Sweden in September 1939: short, what is held, the month\'s earnings and the months', () => {
    TC().start({ human: 'SWE', view: 'grand', world: true, from: 1 });
    const a = TC().arsenal(-1);
    const net = Math.round(TC().ledger().net);
    expect(net).toBeGreaterThan(0);
    const short = (a.offers as { key: string; cost: number; why: string }[]).filter((o) => /short: the treasury holds/.test(o.why));
    expect(short.map((o) => o.key)).toEqual(expect.arrayContaining(['corps:inf', 'corps:eng']));
    for (const o of short) {
      const m = /^([\d,]+) short: the treasury holds ([\d,]+)\. It gains about ([\d,]+) a month, so this is (a month|(\d+) months) of saving away\.$/.exec(o.why);
      expect(m, o.why).not.toBeNull();
      const gap = Number(m![1].replace(/,/g, '')), have = Number(m![2].replace(/,/g, '')), gain = Number(m![3].replace(/,/g, ''));
      expect(gap).toBe(o.cost - have);
      expect(Math.abs(gain - net)).toBeLessThanOrEqual(1);
      expect(m![5] ? Number(m![5]) : 1).toBe(Math.ceil(gap / gain));
    }
    // The engineers: 1,800 against 553 held and about 554 a month.
    expect(short.find((o) => o.key === 'corps:eng')!.why).toMatch(/so this is 3 months of saving away\.$/);
  });
});

describe('the town plan says how many months of saving a building is (Brian: "i didnt see any options to further build new buildings in stockholm")', () => {
  it('Stockholm in September 1939: every building is short, and each says by how much and for how long', () => {
    TC().start({ human: 'SWE', view: 'grand', world: true, from: 1 });
    const page = TC().page('town:126', -1) as { sections: { heading: string; rows: { title: string; buttons: { label: string; ok: boolean; tip: string }[] }[] }[] };
    const offers = page.sections.find((x) => x.heading === 'WHAT CAN BE BUILT HERE')!.rows;
    expect(offers.length).toBeGreaterThan(0);
    for (const r of offers) {
      const b = r.buttons.find((x) => x.label === 'BUILD')!;
      expect(b.ok, r.title).toBe(false);
      expect(b.tip, r.title).toMatch(/^[\d,]+ short: the treasury holds 553\. It gains about [\d,]+ a month, so this is (a month|\d+ months) of saving away\.$/);
    }
    expect(offers.find((r) => r.title.startsWith('Commerce'))!.buttons[0].tip).toMatch(/^347 short: the treasury holds 553\. .* so this is a month of saving away\.$/);
    // The same on the page of the best place for each kind of building.
    const towns = TC().page('towns', -1) as { sections: { rows: { buttons: { label: string; tip: string }[] }[] }[] };
    for (const r of towns.sections[0].rows) expect(r.buttons.find((x) => x.label === 'BUILD')!.tip).toMatch(/short: the treasury holds 553\. It gains about/);
    // A month later the treasury covers every one of them.
    TC().endMonth();
    const later = (TC().page('town:126', -1) as typeof page).sections.find((x) => x.heading === 'WHAT CAN BE BUILT HERE')!.rows;
    for (const r of later) expect(r.buttons.find((x) => x.label === 'BUILD')!.ok, r.title).toBe(true);
  });
});

describe('the neutrals\' war sales, on in the 3D ship list with a switch in Options', () => {
  it('pays Sweden for its ore from the first month, and the player\'s off stays off', () => {
    TC().start({ human: 'SWE', view: 'grand', world: true, from: 1 });
    const read = (): Game => loadGame((TC().save() as { text: string }).text)!;
    const peace = (TC().ledger() as { net: number }).net;
    expect(bargainRules(read())).toBe(false);
    expect(TC().r2Ship(['bargainsrule'])).not.toBeNull();
    expect(bargainRules(read())).toBe(true);
    const sales = (TC().ledger() as { net: number }).net;
    expect(sales).toBeGreaterThan(peace + 250);
    // Engineers or a fighter wing (1,800) in November 1939, two months sooner than without.
    TC().endMonth(); TC().endMonth();
    expect((TC().arsenal(-1) as { offers: { key: string; why?: string }[] }).offers.some((o) => o.key === 'corps:eng' && !o.why)).toBe(true);

    const off = TC().act('bargainsrule:off') as { ok: boolean; note: string; view: { bargains: boolean } };
    expect(off.ok).toBe(true);
    expect(off.view.bargains).toBe(false);
    expect(off.note).toMatch(/^Neutral war sales are off/);
    expect(TC().r2Ship(['bargainsrule'])).toBeNull();
    expect(bargainRules(read())).toBe(false);
    const on = TC().act('bargainsrule:on') as { ok: boolean; view: { bargains: boolean } };
    expect(on.ok).toBe(true);
    expect(on.view.bargains).toBe(true);
  });

  it('the Options row, the view field and the ship list name the same switch', () => {
    const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string);
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("bargains"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("bargainsrule"\), true,/);
    const pc = src('Campaign/CampaignPlayerController.cpp');
    expect(pc).toContain('Add(TEXT("bargainsrule"), TEXT("Neutral war sales")');
    expect(pc).toContain('Id == TEXT("bargainsrule") ? Now.bBargains');
    expect(pc).toContain('|| Id == TEXT("bargainsrule"))');
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("bargains"), Out.bBargains)');
  });
});
