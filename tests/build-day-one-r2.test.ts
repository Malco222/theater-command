// THE BUILD BOARD WITH NOTHING IN REACH (release 2; the campaign playtest of 24 December 2026, find 10: "Finland 24
// BUILD cards, none lit, first building 2 months off, first division 8. Greece 235 money, cheapest 480"). The board
// says at its head, once, what comes into reach first and when, by this month's income; that thing stands first and is
// marked; and nothing on the to-do list sends him to buy what he cannot pay for. Display only.
// @ts-ignore (node's own module: the test reads the 3D game's ship list from the tree)
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Build { label: string; cost: number; ok: boolean; why: string; act: string }
interface Town { region: number; town: string; size: string; best: Build | null; more: Build[] }
interface Board { money: number; net: number; towns: Town[]; raise: (Build & { key: string })[]; tiles: { k: string; sub: string }[]; staff: { line: string } }
interface Page { headline: string; sections: { heading: string; text: string }[]; home: Board }
interface View { todo: { k: string; t: string; tip: string }[] }

// The switches the 3D game ships ON (Release2Ship.cpp): a campaign there is started, and then these are set.
const SHIP = [...(readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8') as string)
  .matchAll(/EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), true/g)].map((m) => m[1]);
const begin = (human: string): void => { TC().start({ human, seed: 7, view: 'grand' }); TC().r2Ship(SHIP); };
const page = (): Page => TC().page('home') as Page;
const todo = (): View['todo'] => (TC().view() as View).todo;
const lit = (h: Board): Build[] => [...h.towns.flatMap((t) => [t.best, ...t.more].filter((b): b is Build => !!b)), ...h.raise].filter((b) => b.ok);
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown };

beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; });

describe('the BUILD board on day one', () => {
  for (const [human, head, said] of [
    ['FIN', '189 to spend: the first order is 2 months off', 'Nothing here can be paid for yet. At 189 a month, the first thing in reach is cooperative farms at Rovaniemi, for 480, in 2 months; the first corps, an infantry corps of 1 division, for 1,600, in 8.'],
    ['GRE', '235 to spend: the first order is 2 months off', 'Nothing here can be paid for yet. At 235 a month, the first thing in reach is cooperative farms at Salonika, for 480, in 2 months; the first corps, an infantry corps of 1 division, for 1,600, in 6.'],
  ] as const) {
    it(`${human}, September 1939: the head says what comes first and when, and it comes true`, () => {
      begin(human);
      const saved = (TC().save() as { text: string }).text;
      const p = page(), h = p.home;
      expect(lit(h)).toEqual([]);
      expect(p.headline).toBe(head);
      expect(h.staff.line.startsWith(`${said} You raise the forces`)).toBe(true);
      expect(h.staff.line.split('Nothing here can be paid for yet').length).toBe(2);
      expect(p.sections.find((x) => x.heading === 'TOWNS THAT CAN TAKE A BUILDING')!.text).toBe(said);
      // The town of the nearest thing stands first, with that thing as its building, marked; every town is still there once.
      const first = h.towns[0], plain = TC().homeFront() as Board;
      expect(first.size).toMatch(/, first in reach$/);
      expect(said).toContain(`${first.best!.label.toLowerCase()} at ${first.town}`);
      expect(first.best!.cost).toBe(Math.min(...h.towns.flatMap((t) => [t.best!, ...t.more]).map((b) => b.cost)));
      expect(h.towns.map((t) => t.region).sort()).toEqual(plain.towns.map((t) => t.region).sort());
      expect(h.towns.slice(1).some((t) => /first in reach/.test(t.size))).toBe(false);
      expect(h.tiles.find((t) => t.k === 'towns')!.sub).toMatch(/^\d+ wait for money/);
      // Looking writes nothing.
      expect((TC().save() as { text: string }).text).toBe(saved);
      // Nothing on the list sends him to buy while nothing can be bought, this month or the next.
      const buys = () => todo().filter((t) => t.k === 'arsenal' || t.k === 'page:home');
      expect(buys()).toEqual([]);
      TC().endMonth();
      expect(lit(page().home)).toEqual([]);
      expect(page().headline).toMatch(/: the first order is a month off$/);
      expect(page().home.staff.line).toMatch(/in 1 month;.* Bids stand for your (Finnish|Greek) exports: choosing a buyer would bring it nearer\. You raise/);
      expect(buys()).toEqual([]);
      // The month it named: the card is lit, and the head is the board's own again.
      TC().endMonth();
      const then = page();
      const card = then.home.towns.flatMap((t) => [t.best, ...t.more]).find((b) => b?.act === first.best!.act)!;
      expect(card.ok).toBe(true);
      expect(then.headline).toMatch(/^[\d,]+ to spend, and \d+ towns can take a building$/);
      expect(then.home.staff.line).toMatch(/^You raise the forces/);
      expect((TC().act(card.act) as { ok: boolean }).ok).toBe(true);
    });
  }

  it('a country with money keeps the board as it was', () => {
    begin('GER');
    const p = page();
    expect(p.headline).toMatch(/ to spend, and \d+ towns can take a building$/);
    expect(p.home).toEqual(TC().homeFront());
  });
});
