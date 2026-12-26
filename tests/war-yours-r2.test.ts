// Release 2: a war that is the player's to join (unreal/TheaterCommand/Rules/war-yours.ts).
//
// A dominion led by the computer follows its mother country into each new war; one in a player's hands goes only when
// its player says so. The Pacific thread's Australia played by hand, 26 December 2026: Japan struck Britain in December
// 1941, Canada, South Africa, Nepal and New Zealand went with her, and nothing told Australia's player that his country
// had not. Fifteen months on it still sat out the Pacific. The card that says so is pinned here, and that it comes for a
// great power's war only, once, and never for a war he may not make.
import { vi, beforeAll, describe, expect, it } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });
import { atWar, declareWar, setWar } from '../src/campaign/game';
import { japanWarLeads } from '../src/campaign/pacific';
import { loadGame } from '../src/campaign/save';
import { motherOf } from '../src/campaign/world';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { ledBefore, warYoursCard, warYoursRow } from '../unreal/TheaterCommand/Rules/war-yours';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Card { title: string; text: string; kicker?: string; more?: string; facts?: { label: string; value: string }[]; good: boolean }
interface Page { sections: { heading: string; rows: { title: string; lines: string[] }[] }[] }

let base: Game;
/** The first day of the whole world with Australia in the player's hands. */
const game = (): Game => structuredClone(base);

beforeAll(() => {
  TC().start({ human: 'AUS', view: 'grand', seed: 7, world: true });
  base = loadGame((TC().save() as { text: string }).text)! as Game;
}, 180000);

describe('a war that is his to join', () => {
  it('reads whom a country in his hands would follow: its mother country in every war, the Pacific ties against Japan', () => {
    const g = game();
    expect(motherOf(g, 'AUS')).toBe('UK');
    expect(motherOf(g, 'UK')).toBeNull();
    expect(japanWarLeads(g, 'AUS')).toEqual(['UK']);
    // (America stands in no alliance in September 1939: Britain's war with Japan is not yet one it would follow.)
    expect(japanWarLeads(g, 'USA')).toEqual([]);
    expect(japanWarLeads(g, 'JAP')).toEqual([]);
    expect([...ledBefore(g, 'AUS').keys()]).toEqual(['UK']);
    expect(ledBefore(g, null).size).toBe(0);
  });

  it('tells Australia the month Japan goes to war with Britain that it is still at peace, who went, and where he says so', () => {
    const g = game(), was = ledBefore(g, 'AUS');
    expect(warYoursCard(g, 'AUS', was, [], g.turn)).toBeNull();
    setWar(g, 'JAP', 'UK'); setWar(g, 'JAP', 'NZL'); setWar(g, 'JAP', 'CAN'); setWar(g, 'THA', 'UK');
    const news = [{ kind: 'war', text: 'Japan declares war on the United Kingdom. Its blow falls on Malaya.', turn: g.turn, week: 1 }] as unknown as Game['headlines'];
    const card = warYoursCard(g, 'AUS', was, news, g.turn)! as Card;
    expect(card.title).toBe('YOU ARE STILL AT PEACE WITH JAPAN');
    expect(card.kicker).toMatch(/^A war that is yours to join \u00B7 /);
    expect(card.text).toMatch(/^Japan has declared war on Britain\. /);
    expect(card.text).toContain('Canada and New Zealand fight Japan beside Britain.');
    expect(card.text).toContain('Australia is in your hands, and goes to a new war only when you say so: you are still at peace with Japan.');
    expect(card.text).toMatch(/The same holds for Britain's war with Thailand, which began this month too\.$/);
    expect(card.more).toBe('To stand with Britain, declare war on Japan in DIPLOMACY. Until you do, or Japan does, neither of you attacks the other.');
    expect(card.facts!.map((f) => f.label)).toEqual(["Japan's army", 'Your army']);
    expect(card.good).toBe(false);
    expect(JSON.stringify(card)).not.toMatch(/undefined|NaN|\[object/);
    // Nothing is written: the war is still his to declare.
    expect(atWar(g, 'AUS', 'JAP')).toBe(false);
    // A month on the war is not new, and the card is not shown again.
    expect(warYoursCard(g, 'AUS', ledBefore(g, 'AUS'), [], g.turn + 1)).toBeNull();
  });

  it('is no card once he is in that war himself, nor for a small war of the mother country alone', () => {
    const g = game(), was = ledBefore(g, 'AUS');
    setWar(g, 'JAP', 'UK'); setWar(g, 'JAP', 'AUS');
    expect(warYoursCard(g, 'AUS', was, [], g.turn)).toBeNull();
    const h = game(), was2 = ledBefore(h, 'AUS');
    setWar(h, 'THA', 'UK');
    expect(warYoursCard(h, 'AUS', was2, [], h.turn)).toBeNull();
  });

  // (The campaign's eighth batch, 26 December 2026: the card is read once, and the war went on for fifteen months.)
  it('stays on the list for six months after the card, says who and since when, and goes once he has joined', () => {
    const g = game();
    expect(warYoursRow(g, 'AUS')).toBeNull();
    declareWar(g, 'JAP', 'UK'); if (!atWar(g, 'JAP', 'CAN')) setWar(g, 'JAP', 'CAN');
    const row = warYoursRow(g, 'AUS')!;
    expect(row.t).toBe("JOIN BRITAIN'S WAR WITH JAPAN?");
    expect(row.t.length).toBeLessThanOrEqual(34);
    expect(row.tip).toMatch(/^Britain has been at war with Japan since September 1939, with .*Canada.* beside it\. Australia goes only when you say so: click to open DIPLOMACY, and declare war on Japan there\. You can also stay out of it\.$/);
    g.turn += 6; expect(warYoursRow(g, 'AUS')).not.toBeNull();
    g.turn += 1; expect(warYoursRow(g, 'AUS')).toBeNull();
    g.turn -= 7; setWar(g, 'JAP', 'AUS'); expect(warYoursRow(g, 'AUS')).toBeNull();
    // a small country's war alone is no row, and nobody leads Britain
    const h = game(); declareWar(h, 'THA', 'UK');
    expect(warYoursRow(h, 'AUS')).toBeNull();
    expect(warYoursRow(h, 'UK')).toBeNull();
  });

  it('comes on the month\'s cards through the doorway, once: Italy against Britain, by the book in June 1940', () => {
    TC().start({ human: 'AUS', view: 'grand', seed: 7, world: true, history: 1 });
    let seen: Card | undefined, after = -1;
    for (let m = 0; m < 14 && after < 1; m++) {
      const e = TC().endMonth() as { announce: Card[] };
      const mine = e.announce.filter((c) => /^A war that is yours to join/.test(c.kicker ?? ''));
      if (seen) { expect(mine.length).toBe(0); after++; }
      else if (mine.length) {
        seen = mine[0]; after = 0;
        const row = (TC().view() as { todo: { k: string; t: string }[] }).todo.find((x) => x.t.startsWith('JOIN '));
        expect(row).toMatchObject({ k: 'diplomacy', t: "JOIN BRITAIN'S WAR WITH ITALY?" });
      }
    }
    expect(seen).toBeTruthy();
    expect(seen!.title).toBe('YOU ARE STILL AT PEACE WITH ITALY');
    expect(seen!.text).toContain('Australia is in your hands, and goes to a new war only when you say so: you are still at peace with Italy.');
    const g = loadGame((TC().save() as { text: string }).text)! as Game;
    expect(atWar(g, 'UK', 'ITA')).toBe(true);
    expect(atWar(g, 'AUS', 'ITA')).toBe(false);
    // The objectives page says of a place its campaign asks for, in the hands of a country he is at peace with, whose war it is to start.
    const said = JSON.stringify(TC().page('goals') as Page);
    expect(said).toContain('In the hands of Japan, and you are at peace with it: it must be under your own flag. That war is yours to start, in DIPLOMACY.');
  }, 300000);
});
