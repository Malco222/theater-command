// Release 2: the staff does not take the army that holds the capital into an attack by itself.
//
// Found 22 December 2026 while testing the warning rows, and in the game as shipped. An attack card opens on the best
// attack to be had: "The staff has brought in every corps the roads will carry" (Version 63, openingForce). Every
// corps that fights follows up onto the ground it wins. So with one enemy corps at Oltenia and a stronger one at
// Ploiesti, both beside Bucharest, a press on the warning row's own advice ("Nearest help: 4th Army at Transylvania
// ... Right-click Oltenia to send it") opened a card with the army in Bucharest on it, the attack won, both armies
// marched into Oltenia, and the capital stood empty beside the army at Ploiesti.
//
// 1. Where its going would leave the city open to an enemy army he can see (seat.ts seatLeftOpen: one beside the city
//    other than at the target, or one two marches off on an open road), the staff leaves the capital's army out of
//    the force it brings in. The card opens with the rest.
// 2. The card says so where it says what was brought in, and the offer to send everyone says what that would do.
// 3. It goes on his own order as before: picked by hand, or by "send everyone".
// 4. Nothing else changes: with no such enemy the card opens as it did, and a scripted campaign's cards are as they were.
import { describe, expect, it } from 'vitest';
import { homeAlarms, openRoad } from '../src/campaign/danger';
import { addCorps, atWar, createGame, ensureSupply, setWar } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { seatLeftOpen } from '../src/campaign/seat';
import { startOpen } from '../src/campaign/staff';
import { attackOutlook, beginHuman, humanUp, openingForce, orderAttack, seatHeldBack, stepAI, verdictOf } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Card { ids: number[]; pickedIds: number[]; opened: string; mass: string; massIds: number[]; tone: string; lines: { label: string; value?: string; effect?: string }[]; attackers: { id: number }[] }
const seatLine = (c: Card) => c.lines.find((l) => l.label === 'Your capital');
const at = (g: Game, name: string): Region => g.byName[name];
/**
 * Romania's own month at war with Yugoslavia, every corps of both struck off, then: Yugoslav armies on Romanian ground
 * (province, divisions) and Romania's own (name, province, divisions). Oltenia and Ploiesti both lie beside Bucharest;
 * Transylvania and the Banat lie beside Oltenia and not beside the city; Moldavia lies beside Ploiesti alone.
 */
const staged = (foes: [string, number][], mine: [string, string, number][]): Game => {
  const g = startOpen(createGame(7, 'ROM'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, 'ROM', 'YUG')) setWar(g, 'ROM', 'YUG');
  for (const c of [...g.corps]) if (c.nat === 'ROM' || c.nat === 'YUG') { const r = g.regions[c.reg]; c.dead = true; r.units = r.units.filter((u) => u !== c); if (r.garr) r.garr = r.garr.filter((u) => u !== c); }
  for (const [where, divs] of foes) { at(g, where).ctrl = 'YUG'; addCorps(g, 'YUG', 'Test Army', 'inf', divs, where, {}); }
  for (const [name, where, divs] of mine) addCorps(g, 'ROM', name, 'inf', divs, where, {});
  ensureSupply(g);
  return g;
};
const army = (g: Game, name: string): Corps => g.corps.find((c) => !c.dead && c.nat === 'ROM' && c.name === name)!;
const names = (cs: Corps[]): string[] => cs.map((c) => c.name).sort();
/** The trap as found: an enemy corps at Oltenia, a stronger one at Ploiesti, the army in Bucharest and a small one at Transylvania. */
const trap = (more: [string, string, number][] = []): Game => staged([['Oltenia', 3], ['Ploiesti', 6]], [['3rd Army', 'Bucharest', 6], ['4th Army', 'Transylvania', 2], ...more]);
const card = (g: Game, picked: string[], to: string, open = true): Card => {
  TC.load(saveGame(g));
  return TC.previewAttack(picked.map((n) => army(g, n).id), at(g, to).id, open) as Card;
};

describe('the rule: the staff leaves the capital\'s army at home where its going would open the city', () => {
  it('the map is as these tests take it', () => {
    const g = staged([], []);
    const nb = (a: string, b: string): boolean => at(g, a).nb.includes(at(g, b).id);
    expect(g.nations.ROM.capital).toBe(at(g, 'Bucharest').id);
    expect(nb('Bucharest', 'Oltenia') && nb('Bucharest', 'Ploiesti') && nb('Oltenia', 'Transylvania') && nb('Oltenia', 'Banat') && nb('Ploiesti', 'Moldavia')).toBe(true);
    expect(nb('Bucharest', 'Transylvania') || nb('Bucharest', 'Banat') || nb('Bucharest', 'Moldavia') || nb('Oltenia', 'Moldavia')).toBe(false);
  });

  it('another enemy army beside the city: the card opens without the army in Bucharest', () => {
    const g = trap();
    const picked = [army(g, '4th Army')];
    const back = seatHeldBack(g, picked, at(g, 'Oltenia'))!;
    expect(names(back.corps)).toEqual(['3rd Army']);
    expect(back.why).toEqual({ beside: at(g, 'Ploiesti').id });
    expect(openingForce(g, picked, at(g, 'Oltenia'))).toEqual({ corps: picked, widened: false });
    // The other corps in reach are brought in as ever.
    const h = trap([['5th Army', 'Banat', 3]]);
    const wide = openingForce(h, [army(h, '4th Army')], at(h, 'Oltenia'));
    expect(wide.widened).toBe(true);
    expect(names(wide.corps)).toEqual(['4th Army', '5th Army']);
  });

  it('that was the trap: with everyone sent the attack wins, every corps follows up, and Bucharest stands empty beside Ploiesti', () => {
    const g = trap();
    const everyone = [army(g, '3rd Army'), army(g, '4th Army')];
    expect(verdictOf(attackOutlook(g, everyone, at(g, 'Oltenia'))!).tone).toBe('win');
    const rep = orderAttack(g, everyone, at(g, 'Oltenia'))!;
    expect(rep.taken).toBe(true);
    expect(army(g, '3rd Army').reg).toBe(at(g, 'Oltenia').id);
    expect(at(g, 'Bucharest').units.filter((u) => !u.dead)).toEqual([]);
    expect(at(g, 'Ploiesti').units.some((u) => !u.dead && u.nat === 'YUG')).toBe(true);
  });

  it('with no other enemy near the city the staff brings it in, as before', () => {
    const g = staged([['Oltenia', 3]], [['3rd Army', 'Bucharest', 6], ['4th Army', 'Transylvania', 2]]);
    expect(seatHeldBack(g, [army(g, '4th Army')], at(g, 'Oltenia'))).toBeNull();
    const wide = openingForce(g, [army(g, '4th Army')], at(g, 'Oltenia'));
    expect(wide.widened).toBe(true);
    expect(names(wide.corps)).toEqual(['3rd Army', '4th Army']);
  });

  it('an enemy army two marches off on an open road holds it back too, but not one behind the target itself', () => {
    // Moldavia is two marches from Bucharest through Ploiesti, which nothing holds: with the army gone the road is open.
    const g = staged([['Oltenia', 3], ['Moldavia', 5]], [['3rd Army', 'Bucharest', 6], ['4th Army', 'Transylvania', 2]]);
    expect(openRoad(g, 'ROM')).toBeNull(); // (it is not open while the army stands in the city)
    const back = seatHeldBack(g, [army(g, '4th Army')], at(g, 'Oltenia'))!;
    expect(names(back.corps)).toEqual(['3rd Army']);
    expect(back.why.beside).toBeUndefined();
    expect(back.why.road).toMatchObject({ from: at(g, 'Moldavia').id, via: at(g, 'Ploiesti').id });
    expect(openingForce(g, [army(g, '4th Army')], at(g, 'Oltenia')).widened).toBe(false);
    // An enemy army behind Oltenia stands on the attack's own road: winning there puts the army in its way.
    const h = staged([['Oltenia', 3], ['Banat', 9]], [['3rd Army', 'Bucharest', 6], ['4th Army', 'Transylvania', 2]]);
    expect(seatHeldBack(h, [army(h, '4th Army')], at(h, 'Oltenia'))).toBeNull();
    expect(names(openingForce(h, [army(h, '4th Army')], at(h, 'Oltenia')).corps)).toEqual(['3rd Army', '4th Army']);
  });

  it('only an enemy he can see counts, only troops in the capital, and only in the grand campaign', () => {
    const g = trap();
    const seat = [army(g, '3rd Army')];
    expect(seatLeftOpen(g, 'ROM', seat, at(g, 'Oltenia'))).toEqual({ beside: at(g, 'Ploiesti').id });
    expect(seatLeftOpen(g, 'ROM', seat, at(g, 'Oltenia'), new Uint8Array(g.regions.length))).toBeNull(); // (the fog hides them all)
    expect(seatLeftOpen(g, 'ROM', [army(g, '4th Army')], at(g, 'Oltenia'))).toBeNull(); // (it does not stand in the city)
    expect(seatLeftOpen(g, 'ROM', seat, at(g, 'Ploiesti'))).toEqual({ beside: at(g, 'Oltenia').id }); // (each is the other's threat)
    g.flags.open = 0; // (a scripted campaign: its cards are as they were)
    expect(seatLeftOpen(g, 'ROM', seat, at(g, 'Oltenia'))).toBeNull();
    expect(seatHeldBack(g, [army(g, '4th Army')], at(g, 'Oltenia'))).toBeNull();
    expect(openingForce(g, [army(g, '4th Army')], at(g, 'Oltenia')).widened).toBe(true);
  });

  it('it goes on his own order: picked by hand it is on the card, and the staff still brings in the rest', () => {
    const g = trap();
    expect(seatHeldBack(g, [army(g, '3rd Army')], at(g, 'Oltenia'))).toBeNull(); // (nothing of the city's is left for the staff to add)
    const wide = openingForce(g, [army(g, '3rd Army')], at(g, 'Oltenia'));
    expect(names(wide.corps)).toEqual(['3rd Army', '4th Army']);
    // Two armies in the city and one of them picked: the staff does not add the other.
    const h = staged([['Oltenia', 3], ['Ploiesti', 6]], [['3rd Army', 'Bucharest', 6], ['6th Army', 'Bucharest', 4], ['4th Army', 'Transylvania', 2]]);
    const mine = openingForce(h, [army(h, '6th Army')], at(h, 'Oltenia'));
    expect(names(mine.corps)).toEqual(['4th Army', '6th Army']);
    expect(names(seatHeldBack(h, [army(h, '6th Army')], at(h, 'Oltenia'))!.corps)).toEqual(['3rd Army']);
  });

  it('asking writes nothing', () => {
    const g = trap();
    const before = saveGame(g);
    seatHeldBack(g, [army(g, '4th Army')], at(g, 'Oltenia'));
    openingForce(g, [army(g, '4th Army')], at(g, 'Oltenia'));
    expect(saveGame(g)).toBe(before);
  });
});

describe('the card says so', () => {
  it('opened by the row\'s own press, it shows the picked army alone, and the offer to send everyone says what that would do', () => {
    const g = trap();
    const c = card(g, ['4th Army'], 'Oltenia');
    expect(c.ids).toEqual([army(g, '4th Army').id]);
    expect(c.pickedIds).toEqual([]);
    expect(c.opened).toBe('');
    expect(c.tone).toBe('loss');
    expect(c.mass).toMatch(/^One more corps stands within reach\. Send everyone the roads will carry, 2 corps in all, and your chance goes from (about )?[\d\u2013]+% to (about )?[\d\u2013]+%\./);
    expect(c.mass.endsWith(' That would take your army out of Bucharest, your capital, while an enemy army stands at Ploiesti, beside the city.')).toBe(true);
    expect([...c.massIds].sort()).toEqual([army(g, '3rd Army').id, army(g, '4th Army').id].sort());
  });

  it('where the staff brings in the rest, its sentence names the army it left and why', () => {
    const g = trap([['5th Army', 'Banat', 3]]);
    const c = card(g, ['4th Army'], 'Oltenia');
    expect([...c.ids].sort()).toEqual([army(g, '4th Army').id, army(g, '5th Army').id].sort());
    expect(c.pickedIds).toEqual([army(g, '4th Army').id]);
    expect(c.opened.startsWith('The staff has brought in every corps the roads will carry, except your army in Bucharest: it holds your capital, and an enemy army stands at Ploiesti, beside the city. 2 corps go in at ')).toBe(true);
    expect(c.mass.endsWith(' That would take your army out of Bucharest, your capital, while an enemy army stands at Ploiesti, beside the city.')).toBe(true);
  });

  it('an army two marches off is named as that', () => {
    const g = staged([['Oltenia', 3], ['Moldavia', 5]], [['3rd Army', 'Bucharest', 6], ['4th Army', 'Transylvania', 2]]);
    const c = card(g, ['4th Army'], 'Oltenia');
    expect(c.ids).toEqual([army(g, '4th Army').id]);
    expect(c.mass.endsWith(' That would take your army out of Bucharest, your capital, while an enemy army in Moldavia is two marches from the city.')).toBe(true);
  });

  it('"send everyone" is his own order: the card then carries them all, and its ticket says what a win would do', () => {
    const g = trap();
    const first = card(g, ['4th Army'], 'Oltenia');
    expect(seatLine(first)).toBeUndefined(); // (the army stays: nothing to say on the ticket)
    const all = TC.previewAttack(first.massIds, at(g, 'Oltenia').id, false) as Card;
    expect([...all.ids].sort()).toEqual([army(g, '3rd Army').id, army(g, '4th Army').id].sort());
    expect(all.tone).toBe('win');
    expect(all.mass).toBe('');
    expect(seatLine(all)).toEqual({ label: 'Your capital', value: 'its army goes', effect: 'If this attack wins, the troops you send from Bucharest follow up into Oltenia, while an enemy army stands at Ploiesti, beside the city.' });
  });

  it('picked by hand, the same line stands on the ticket; with no such enemy, or for the pointer\'s glance at the odds, it does not', () => {
    const g = trap();
    const own = card(g, ['3rd Army'], 'Oltenia');
    expect(own.ids).toContain(army(g, '3rd Army').id);
    expect(seatLine(own)?.effect).toBe('If this attack wins, the troops you send from Bucharest follow up into Oltenia, while an enemy army stands at Ploiesti, beside the city.');
    const glance = TC.previewAttack([army(g, '3rd Army').id], at(g, 'Oltenia').id, false, true) as Card;
    expect(seatLine(glance)).toBeUndefined();
    // The open road two marches off, in its own words.
    const far = staged([['Oltenia', 3], ['Moldavia', 5]], [['3rd Army', 'Bucharest', 6], ['4th Army', 'Transylvania', 2]]);
    expect(seatLine(card(far, ['3rd Army'], 'Oltenia'))?.effect).toBe('If this attack wins, the troops you send from Bucharest follow up into Oltenia, while an enemy army in Moldavia is two marches from the city.');
    // Nobody else near the city: the ticket is as it was.
    const calm = staged([['Oltenia', 3]], [['3rd Army', 'Bucharest', 6], ['4th Army', 'Transylvania', 2]]);
    expect(seatLine(card(calm, ['3rd Army'], 'Oltenia'))).toBeUndefined();
    expect(seatLine(card(calm, ['4th Army'], 'Oltenia'))).toBeUndefined(); // (the staff brings the capital's army in, as before)
  });

  it('with no such enemy the card and its words are as they were', () => {
    const g = staged([['Oltenia', 3]], [['3rd Army', 'Bucharest', 6], ['4th Army', 'Transylvania', 2]]);
    const c = card(g, ['4th Army'], 'Oltenia');
    expect([...c.ids].sort()).toEqual([army(g, '3rd Army').id, army(g, '4th Army').id].sort());
    expect(c.opened.startsWith('The staff has brought in every corps the roads will carry. 2 corps go in at ')).toBe(true);
    expect(c.opened).not.toContain('capital');
    expect(c.mass).toBe('');
  });
});

describe('the front is too narrow for the army he picked', () => {
  // Found 23 December 2026 on the playtest's saved Moscow (September 1942, Yaroslavl): he picks the capital's whole
  // army, the staff brings in the corps of the other provinces, and the front takes eight of the nineteen. The card
  // asked what was held back of the corps that GO IN, so the four of Moscow's that wait behind the front counted as
  // left at home by the staff: "except your army in Moscow: it holds your capital", above a ticket that says "Your
  // capital: its army goes". The question is asked of the corps on the card, before the front thins them.
  /** Six small armies in Bucharest, all picked; one at Transylvania and one at the Banat for the staff to bring in. */
  const crowd = (): Game => staged([['Oltenia', 3], ['Ploiesti', 6]], [
    ...['1st', '2nd', '3rd', '6th', '7th', '8th'].map((n): [string, string, number] => [`${n} Army`, 'Bucharest', 1]),
    ['4th Army', 'Transylvania', 2], ['5th Army', 'Banat', 3],
  ]);
  const city = ['1st Army', '2nd Army', '3rd Army', '6th Army', '7th Army', '8th Army'];
  const front = (c: Card) => c.lines.find((l) => l.label === 'The front');

  it('the scene is as this test takes it: the staff widens his pick, and some of the capital\'s corps wait behind the front', () => {
    const g = crowd();
    expect(seatHeldBack(g, city.map((n) => army(g, n)), at(g, 'Oltenia'))).toBeNull(); // (he picked them all: nothing is left for the staff to hold back)
    const c = card(g, city, 'Oltenia');
    expect(c.pickedIds.length).toBe(6);
    expect(c.ids.length).toBe(8);
    expect(front(c)?.value).toMatch(/^\d of 8 corps go in$/);
    const going = Number(front(c)!.value![0]);
    expect(going).toBeLessThan(8);
  });

  it('the staff\'s sentence does not say it left the capital\'s army at home, and the ticket says that it goes', () => {
    const g = crowd();
    const c = card(g, city, 'Oltenia');
    expect(c.opened.startsWith('The staff has brought in every corps the roads will carry. ')).toBe(true);
    expect(c.opened).not.toContain('except');
    expect(c.opened).not.toContain('capital');
    expect(seatLine(c)?.effect).toBe('If this attack wins, the troops you send from Bucharest follow up into Oltenia, while an enemy army stands at Ploiesti, beside the city.');
    // Some of the six wait behind the front and stay in the city if it is won: the line's head says a part goes.
    const going = c.attackers.filter((a) => city.some((n) => army(g, n).id === a.id)).length;
    expect(going).toBeGreaterThan(0);
    expect(going).toBeLessThan(6);
    expect(seatLine(c)?.value).toBe('part of its army goes');
  });

  it('back on his own pick, the offer to send everyone does not warn of taking out an army that is on the card already', () => {
    const g = crowd();
    const first = card(g, city, 'Oltenia');
    const mine = TC.previewAttack(first.pickedIds, at(g, 'Oltenia').id, false) as Card;
    expect([...mine.ids].sort()).toEqual(city.map((n) => army(g, n).id).sort());
    expect(mine.mass).not.toContain('your capital');
    expect(seatLine(mine)).toBeDefined();
  });

  it('where he picked a part of the capital\'s army, the staff\'s sentence names the rest of it', () => {
    const g = crowd();
    const c = card(g, ['1st Army', '2nd Army'], 'Oltenia');
    expect(c.pickedIds.length).toBe(2);
    expect(names(seatHeldBack(g, [army(g, '1st Army'), army(g, '2nd Army')], at(g, 'Oltenia'))!.corps)).toEqual(['3rd Army', '6th Army', '7th Army', '8th Army']);
    expect(c.opened.startsWith('The staff has brought in every corps the roads will carry, except the rest of your army in Bucharest: it holds your capital, and an enemy army stands at Ploiesti, beside the city. ')).toBe(true);
    expect(seatLine(c)?.value).toBe('part of its army goes');
    // Back on his pick of two, the offer to send everyone says what it would do to the rest.
    const mine = TC.previewAttack(c.pickedIds, at(g, 'Oltenia').id, false) as Card;
    expect(mine.mass.endsWith(' That would take the rest of your army out of Bucharest, your capital, while an enemy army stands at Ploiesti, beside the city.')).toBe(true);
  });
});

describe('the warning row and the card agree', () => {
  it('the row no longer sends the small army into an attack only the capital\'s army could win', () => {
    const g = trap();
    const row = homeAlarms(g, 'ROM').find((a) => a.region === at(g, 'Oltenia').id)!;
    expect(row.help).toMatchObject({ region: at(g, 'Transylvania').id, to: at(g, 'Transylvania').id });
    expect(row.lines[2]).toBe('Nearest help: 4th Army at Transylvania, in reach this month but too weak to win there. Keep it at Transylvania, where the enemy can come next month.');
    expect(row.hand).toBe('4th Army is in hand. An attack on Oltenia would fail: keep it at Transylvania.');
    // And following the mended card keeps the city: the picked army's own attack, won or lost, leaves Bucharest held.
    orderAttack(g, openingForce(g, [army(g, '4th Army')], at(g, 'Oltenia')).corps, at(g, 'Oltenia'));
    expect(at(g, 'Bucharest').units.some((u) => !u.dead && u.name === '3rd Army')).toBe(true);
  });
});
