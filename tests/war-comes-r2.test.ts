// The war comes to him (war-comes.ts): the second night of whole campaigns, 26 December 2026. Germany's war on Norway, Spain,
// Romania and France had no card, and a League partner's war was the player's own before anybody had told him who his
// partners were. Played through the 3D game's own doorway.
import { describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as Record<string, unknown>).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { declareWar, setWar } from '../src/campaign/game';
import { enrol } from '../src/campaign/league';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { setGoodName } from '../src/campaign/goodname';
import { leagueCards, warBefore, warComesCard } from '../unreal/TheaterCommand/Rules/war-comes';

type Bridge = Record<string, (...args: unknown[]) => unknown>;
const TC = (): Bridge => (globalThis as unknown as { TC: Bridge }).TC;
const start = (human: string): string => {
  const door = TC().starts() as { level: string; depth: string; history: string };
  TC().start({ human, view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: [] });
  return (TC().save() as { text: string }).text;
};
const NOR = start('NOR'), ESP = start('ESP'), USA = start('USA');
const war = (text: string): Game => loadGame(text) as Game;
/** The month's cards after this was done in it. */
const after = (g: Game, me: string, deed: (g: Game) => void) => {
  const was = warBefore(g, me), h0 = g.headlines.length;
  deed(g);
  return { card: warComesCard(g, me, was, g.headlines.slice(h0), g.turn), joined: leagueCards(g, me, was, g.turn) };
};

describe('a war that comes to him', () => {
  it('names the enemy, why, where its ground lies from his, and both armies', () => {
    const { card } = after(war(NOR), 'NOR', (g) => declareWar(g, 'GER', 'NOR'));
    expect(card).toMatchObject({ nat: 'GER', title: 'GERMANY IS AT WAR WITH YOU', good: false });
    expect(card!.kicker).toMatch(/^The war comes to you/);
    expect(card!.text).toMatch(/^Germany has declared war on Norway\. (No |Its ground touches yours)/);
    expect(card!.facts.map((f) => f.label)).toEqual(["Germany's army", 'Your army']);
    expect(card!.facts[0].value).toMatch(/^\d+ divisions$/);
  });
  it('says what it took of his in the weeks since', () => {
    const { card } = after(war(NOR), 'NOR', (g) => {
      declareWar(g, 'GER', 'NOR');
      const lost = g.regions.find((r) => r.owner === 'NOR' && !r.overseas && r.id !== g.nations.NOR.capital)!;
      lost.ctrl = 'GER';
    });
    expect(card!.text).toMatch(/ Its armies have crossed your border: .+ is in its hands/);
    expect(card!.more).toMatch(/^Leave no town on that border empty\./);
  });
  it('has the League as its reason where a member was attacked, and its members beside him', () => {
    const g = war(ESP);
    for (const id of ['ESP', 'POR', 'DEN']) enrol(g, g.nations[id]);
    const { card } = after(g, 'ESP', (x) => declareWar(x, 'GER', 'DEN'));
    expect(card!.text).toMatch(/^Germany's war on Denmark is war on Spain too\. Under the League/);
    expect(card!.text).toMatch(/Portugal/);
    expect(card!.text).toMatch(/fight it beside you\./);
  });
  it('is one card for a month with several enemies, led by the strongest', () => {
    const { card } = after(war(NOR), 'NOR', (g) => { declareWar(g, 'SWE', 'NOR'); declareWar(g, 'GER', 'NOR'); });
    expect(card!.nat).toBe('GER');
    expect(card!.text).toMatch(/Sweden is at war with you from this month too\./);
  });
  it('is led by the great power that began it, and names what it took over the sea (America, February 1942)', () => {
    const { card } = after(war(USA), 'USA', (g) => {
      declareWar(g, 'JAP', 'USA'); declareWar(g, 'USA', 'GER'); declareWar(g, 'USA', 'ITA');
      for (const name of ['Guam', 'Wake']) g.byName[name].ctrl = 'JAP';
    });
    expect(card).toMatchObject({ nat: 'JAP', title: 'JAPAN IS AT WAR WITH YOU' });
    expect(card!.text).toMatch(/^Japan has declared war on the United States\./);
    expect(card!.text).toMatch(/ Germany and Italy are at war with you from this month too\. Japan has already taken (Guam and Wake|Wake and Guam)( Island)? from you\./);
  });
  it('is silent in a month that brings none, and about a small far country that only follows its friends', () => {
    expect(after(war(NOR), 'NOR', () => {}).card).toBeNull();
    const g = war(NOR), was = warBefore(g, 'NOR');
    setWar(g, 'NEP', 'NOR');
    g.corps.filter((c) => c.nat === 'NEP').forEach((c) => { c.divs = 0.1; });
    expect(warComesCard(g, 'NOR', was, [], g.turn)).toBeNull();
  });
  // (The late wars' third round, 26 December 2026: Germany read POLAND IS AT WAR WITH YOU, and then POLAND IS FREE.)
  it('is silent about a country that was gone and is free again: its own card says that it returns to the war', () => {
    const g = war(NOR);
    g.nations.DEN.alive = false;
    const was = warBefore(g, 'NOR');
    g.nations.DEN.alive = true;
    setWar(g, 'DEN', 'NOR');
    expect(g.nations.NOR.atWar).toContain('DEN');
    expect(warComesCard(g, 'NOR', was, [], g.turn)).toBeNull();
    // and names it beside no other
    declareWar(g, 'GER', 'NOR');
    const card = warComesCard(g, 'NOR', was, g.headlines, g.turn)!;
    expect(card.nat).toBe('GER');
    expect(card.text).not.toMatch(/Denmark[^.]* at war with you/);
  });
  it('writes nothing in the save', () => {
    const g = war(NOR), was = warBefore(g, 'NOR');
    declareWar(g, 'GER', 'NOR');
    const text = saveGame(g);
    warComesCard(g, 'NOR', was, g.headlines, g.turn);
    leagueCards(g, 'NOR', was, g.turn);
    expect(saveGame(g)).toBe(text);
  });
});

describe('a country that joins his League', () => {
  it('has a card that says what its place in the League asks of him', () => {
    const g = war(ESP);
    for (const id of ['ESP', 'POR']) enrol(g, g.nations[id]);
    const { joined } = after(g, 'ESP', (x) => enrol(x, x.nations.DEN));
    expect(joined).toHaveLength(1);
    expect(joined[0]).toMatchObject({ nat: 'DEN', title: 'DENMARK JOINS YOUR LEAGUE', facts: [{ label: 'Members now', value: '3' }, { label: 'Their divisions together' }] });
    expect(joined[0].text).toMatch(/From today an attack on Denmark is an attack on you/);
    expect(joined[0].text).toMatch(/Germany stands beside it with \d+ divisions in all, and is at war already\./);
    expect(joined[0].more).toMatch(/^Denmark brings .+\. The League stands under YOUR COUNTRY'S PATH in DIPLOMACY\.$/);
  });
  it('names the way out where there is one (the row "Your word follows you")', () => {
    const g = war(ESP);
    g.human = 'ESP';
    for (const id of ['ESP', 'POR']) enrol(g, g.nations[id]);
    expect(setGoodName(g, true)).toBe(true);
    const { joined } = after(g, 'ESP', (x) => enrol(x, x.nations.DEN));
    expect(joined[0].more).toMatch(/ The way out of it is there too, under WHERE YOU STAND: 3 months' notice\.$/);
  });
  it('has none while he is in no League, nor for those that stood in it before', () => {
    const g = war(ESP);
    expect(after(g, 'ESP', (x) => { enrol(x, x.nations.POR); enrol(x, x.nations.DEN); }).joined).toEqual([]);
    enrol(g, g.nations.ESP);
    expect(after(g, 'ESP', () => {}).joined).toEqual([]);
  });
});
