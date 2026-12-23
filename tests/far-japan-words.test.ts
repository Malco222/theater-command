// Japan's words (the Japan playtest of 15 December 2026, findings 12 and 13): a unit named in the plural takes "have"
// ("16th Army troops (landing with the 2nd Division) have arrived in Tokyo", "Mobile Fleet carrier fighters have
// driven the enemy's fighters from the sky"); one ally is not "the strongest of them"; and the briefing counts his
// armies as YOUR FORCES lists them. Words only.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import { createGame, pluralName } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { citation } from '../src/campaign/stories';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Award, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

let g: Game;
beforeAll(() => {
  g = startOpen(createGame(17, 'JAP'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  TC().load(saveGame(g));
}, 120000);

describe('a unit named in the plural', () => {
  it('is told apart from one unit', () => {
    expect(pluralName('16th Army troops (landing with the 2nd Division)')).toBe(true);
    expect(pluralName('Mobile Fleet carrier fighters')).toBe(true);
    expect(pluralName('Afrika Korps')).toBe(false);
    expect(pluralName('I Corps')).toBe(false);
    expect(pluralName('2nd Division')).toBe(false);
    expect(pluralName('Kwantung Army (with the 1st Division)')).toBe(false);
  });

  it("takes 'have' in a citation", () => {
    const a = { id: 1, hon: 'skies', nat: 'JAP', kind: 'air', unit: 0, name: 'Mobile Fleet carrier fighters', turn: 3, at: g.byName.Shangjao.id, seen: false } as unknown as Award;
    const text = citation(g, a);
    expect(text).toMatch(/^Mobile Fleet carrier fighters have /);
  });
});

describe('the briefing', () => {
  it('one ally is not "the strongest of them"', () => {
    const cards = TC().briefing().cards as { title: string; text: string }[];
    const allies = cards.find((c) => c.title === 'YOUR ALLIES')!;
    expect(allies.text).toMatch(/^Manchukuo stands with you, with (?:1 division|(?!1 )[\d,]+ divisions)\.$/);
  });

  it('counts his armies as YOUR FORCES does', () => {
    const cards = TC().briefing().cards as { title: string; text: string }[];
    const lead = cards.map((c) => c.text).find((t) => / armies/.test(t))!;
    const said = Number(/ in ([\d,]+) arm(?:y|ies)/.exec(lead)![1].replace(/,/g, ''));
    const page = TC().page('forces') as { headline: string };
    expect(Number(/^(\d+) arm/.exec(page.headline)![1])).toBe(said);
  });
});
