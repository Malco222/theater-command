// Release 2: what the player's own orders bring stands on the attack card without a press, and an army that can only go
// by sea is told so. Both were found on the pictures his MacBook Air took on 23 and 24 December 2026.
//
// 1. A ticket of more than eight lines opens folded to its main lines (WriteTicket, CampaignPlayerController.cpp). The
//    lines of radio silence and its surprise, of an attack under a storm and of what the prisoners say were not among
//    them, so the card never showed that the month's waiting had paid. The C++ picks a line by its label, so the labels
//    are held to the very words the rules write.
// 2. A right-click on a coast across the water said "They cannot get there this month." while BY SEA on the army's bar
//    would have taken them there. The new line stands only where the rules' own list by sea holds the place.
import { describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const read = (f: string): string => readFileSync(new URL(`../${f}`, import.meta.url), 'utf8') as string;
const pc = read('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp');
type Corps = { id: number; nat: string; reg: number; garrison?: boolean };
const TC = (globalThis as unknown as { TC: {
  starts: () => { level: string; depth: string };
  start: (o: Record<string, unknown>) => unknown;
  view: () => { human: string; corps: Corps[] };
  seaReach: (ids: number[]) => { ports: number[]; beaches: number[] };
  bySeaWhy: (ids: number[], to: number) => { why: string };
} }).TC;

describe('a long attack card opens on the lines that answer the player\'s own orders', () => {
  const key = [...(/static const TCHAR\* const Key\[\] = \{([^}]*)\}/.exec(pc)?.[1] ?? '').matchAll(/TEXT\("([^"]+)"\)/g)].map((m) => m[1]);
  it.each([
    ['Radio silence', 'src/campaign/radiosilence.ts'], ['Surprise', 'src/campaign/radiosilence.ts'], ['No surprise yet', 'src/campaign/radiosilence.ts'],
    ['Under the storm', 'src/campaign/game.ts'], ['Prisoners talk', 'src/campaign/spychecks.ts'],
  ])('%s', (label, file) => {
    expect(read(file)).toContain(`label: '${label}'`);
    expect(key).toContain(label);
  });
  it('and still on the lines it opened on before', () => {
    expect(key.slice(0, 8)).toEqual(['Forces', 'Troops', 'Dug in', 'Supply', 'Earlier attacks', 'Weight of attack', 'Your habit', 'Expected']);
  });
});

describe('an army that can only go by sea is told so', () => {
  it('the place is asked first and the whole list by sea has the last word', () => {
    const at = pc.indexOf('They cannot march there this month. By sea they can: press BY SEA');
    expect(at).toBeGreaterThan(0);
    const before = pc.slice(at - 700, at);
    expect(before).toContain('Session->WhyNotBySea(PickedCorps, RegionId).IsEmpty()');
    expect(before).toContain('Ports.Contains(RegionId) || Beaches.Contains(RegionId)');
    // (The button's own words.)
    expect(read('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignHUD.cpp')).toContain('OrderButton(TEXT("BY SEA")');
  });
  it('the rules have nothing against any place on that list', () => {
    const door = TC.starts();
    TC.start({ human: 'UK', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth });
    const mine = TC.view().corps.filter((c) => c.nat === 'UK' && !c.garrison);
    const sails = mine.map((c) => ({ c, by: TC.seaReach([c.id]) })).find((x) => x.by.ports.length + x.by.beaches.length > 0)!;
    expect(sails).toBeDefined();
    for (const to of [...sails.by.ports, ...sails.by.beaches]) expect(TC.bySeaWhy([sails.c.id], to).why).toBe('');
  });
});
