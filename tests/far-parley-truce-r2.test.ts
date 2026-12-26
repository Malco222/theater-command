// Peace by asking (release 2, src/campaign/parley.ts): the truce. After a peace the other country's staff makes no war
// on the player for twenty-four months, by any road. Every road by which the rules can put two countries at war is
// named here and the truce is held against it, each beside the same road with no truce standing, where the war does
// come: a staff's own declaration; the Pacific's tie that brings Britain and America in beside each other; the
// dominions and the Dutch who follow Britain against Japan, the day of the war and month by month; the League's
// members; a mother country standing by her dominion; a guarantee kept; a patron answering for its client state;
// history's events; a freed country's old wars and its liberator's; a war owed after a great power's fall; a spy
// caught at a great power's plans; a war an ally promised the player at the table; the Soviet staff's turn east after Germany is beaten; a claim marched for; and
// America's patience used up. Then the truce in real months of play, its end
// told when it has run, and the one thing that ends it early: the player's own declaration of war, on the country
// or on a client state tied to it.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readdirSync, readFileSync } from 'node:fs';
import { claimsMonth, readable } from '../src/campaign/claims';
import { closeDiplomacy, fireEvent, monthlyDiplomacy } from '../src/campaign/diplomacy';
import { clientMonth } from '../src/campaign/far';
import { finishMonthOpen } from '../src/campaign/finish';
import { atWar, bloc, capitulate, capture, createGame, declareWar, removeCorps, setWar, standsBy } from '../src/campaign/game';
import { HISTORY, setStop } from '../src/campaign/history';
import { INTEL, intelTick } from '../src/campaign/intel';
import { goesToWar } from '../src/campaign/joinwar';
import { liberate, rejoinWars } from '../src/campaign/liberation';
import { CLASSES } from '../src/campaign/navy';
import { pacificOpening } from '../src/campaign/pacific';
import { PARLEY, parleyAsk, parleyMonth, parleyView, parleyWarLine, setParley, truceBars, truceLeft } from '../src/campaign/parley';
import { setRoused } from '../src/campaign/roused';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, orderDeclare, stepAI } from '../src/campaign/turn';
import type { Agent, Game, Mission, Pledge } from '../src/campaign/types';
import { worldMonth } from '../src/campaign/world';

function month(g: Game): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
}
function seated(nat: string): Game {
  const g = startOpen(createGame(17, nat));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  setParley(g, true);
  beginHuman(g);
  return g;
}
const opening = (g: Game, n = 1): void => { for (let i = 0; i < n; i++) { g.turn++; parleyMonth(g); } };
/** A truce written as a peace writes it: the month it was signed, under the two countries' names in order. */
function truce(g: Game, a: string, b: string): void {
  g.flags[a < b ? `parley:truce:${a}:${b}` : `parley:truce:${b}:${a}`] = g.turn;
  expect(truceBars(g, a, b)).toBe(true);
}
function take(g: Game, names: string[], by: string): void {
  for (const name of names) {
    const r = g.byName[name];
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== by) removeCorps(g, c);
    capture(g, r, by);
  }
}
const said = (g: Game, re: RegExp, from = 0): number => g.headlines.slice(from).filter((h) => re.test(h.text) || re.test(h.head ?? '')).length;
const PACIFIC = ['Pearl Harbor', 'Honolulu', 'Wake', 'Guam', 'Lingayen', 'Manila', 'Bataan', 'Cebu', 'Davao'];

let japan: string, america: string, spain: string, peace: string;
beforeAll(() => {
  japan = saveGame(seated('JAP'));
  america = saveGame(seated('USA'));
  spain = saveGame(seated('ESP'));
  // Japan's war with America and Britain won in the Pacific, six months counted, and the peace asked for and signed.
  const g = loadGame(japan)!;
  declareWar(g, 'JAP', 'USA');
  declareWar(g, 'JAP', 'UK');
  for (const f of g.fleets) if (f.nat === 'USA') for (const k of CLASSES) f.ships[k] = Math.floor(f.ships[k] * 0.3);
  take(g, PACIFIC, 'JAP');
  opening(g, 6);
  expect(parleyAsk(g, 'USA').ok).toBe(true);
  peace = saveGame(g);
}, 300000);

/** The same game twice: with the truce standing, and with it struck. What a road does is read on both. */
function both(text: string, a: string, b: string, write = false): { held: Game; free: Game } {
  const held = loadGame(text)!, free = loadGame(text)!;
  if (write) truce(held, a, b);
  else { expect(truceBars(held, a, b)).toBe(true); delete free.flags[a < b ? `parley:truce:${a}:${b}` : `parley:truce:${b}:${a}`]; }
  expect(truceBars(free, a, b)).toBe(false);
  return { held, free };
}

describe('the truce stands against every road to war', () => {
  it('a staff\'s own declaration (its plans, a claim, a war owed: every road that ends in a declaration)', () => {
    const { held, free } = both(peace, 'JAP', 'USA');
    const before = saveGame(held);
    declareWar(held, 'USA', 'JAP');
    expect(atWar(held, 'USA', 'JAP')).toBe(false);
    // Nothing is said and nothing is moved: the declaration is not made.
    expect(saveGame(held)).toBe(before);
    declareWar(free, 'USA', 'JAP');
    expect(atWar(free, 'USA', 'JAP')).toBe(true);
    // A client state is read as its patron: America makes no war on Manchukuo, nor Manchukuo on America.
    declareWar(held, 'USA', 'MAN');
    declareWar(held, 'MAN', 'USA');
    expect(atWar(held, 'USA', 'MAN')).toBe(false);
    expect(saveGame(held)).toBe(before);
  });

  it('the Pacific\'s tie: America beside Britain against Japan', () => {
    const { held, free } = both(peace, 'JAP', 'USA');
    for (const g of [held, free]) {
      // America stands with the Allies, as it does once its patience is used up; Japan is at war with Britain.
      g.nations.USA.align = 'allies';
      expect(atWar(g, 'JAP', 'UK')).toBe(true);
      expect(bloc(g.nations.UK)).toBe('allies');
    }
    pacificOpening(held);
    expect(atWar(held, 'USA', 'JAP')).toBe(false);
    expect(said(held, /declares war on Japan/)).toBe(0);
    pacificOpening(free);
    expect(atWar(free, 'USA', 'JAP')).toBe(true);
  });

  it('the dominions and the Dutch who follow Britain against Japan, the day of the war and month by month', () => {
    const { held, free } = both(japan, 'JAP', 'AUS', true);
    const h0 = held.headlines.length;
    for (const g of [held, free]) declareWar(g, 'JAP', 'UK');
    // The day Britain is at war with Japan its dominions are too: all but the one that stands in a truce with Japan.
    expect(atWar(free, 'AUS', 'JAP')).toBe(true);
    expect(said(free, /Australia/, h0)).toBe(1);
    expect(atWar(held, 'NZL', 'JAP')).toBe(true);
    expect(atWar(held, 'AUS', 'JAP')).toBe(false);
    expect(said(held, /Australia/, h0)).toBe(0);
    // And as each month opens a dominion follows its mother country into every war she is in: not this one.
    held.turn++; worldMonth(held);
    expect(atWar(held, 'AUS', 'JAP')).toBe(false);
    expect(atWar(held, 'AUS', 'GER')).toBe(true);
    const late = loadGame(japan)!;
    setWar(late, 'JAP', 'UK');
    expect(atWar(late, 'AUS', 'JAP')).toBe(false);
    worldMonth(late);
    expect(atWar(late, 'AUS', 'JAP')).toBe(true);
  });

  it('the League: war on one member is war on all, but for a member in a truce with the attacker', () => {
    const { held, free } = both(japan, 'JAP', 'NOR', true);
    for (const g of [held, free]) {
      for (const id of ['SWE', 'NOR', 'DEN']) { expect(g.nations[id].alive, id).toBe(true); g.nations[id].league = true; }
      declareWar(g, 'JAP', 'SWE');
      expect(atWar(g, 'JAP', 'SWE')).toBe(true);
      expect(atWar(g, 'JAP', 'DEN')).toBe(true);
    }
    expect(atWar(free, 'NOR', 'JAP')).toBe(true);
    expect(atWar(held, 'NOR', 'JAP')).toBe(false);
    expect(held.headlines.some((h) => /The League stands by Sweden/.test(h.text) && !/Norway/.test(h.text))).toBe(true);
  });

  it('a mother country standing by her dominion makes no roll while her truce lasts', () => {
    const { held, free } = both(japan, 'JAP', 'UK', true);
    for (const g of [held, free]) declareWar(g, 'JAP', 'AUS');
    // With no truce she rolls: she comes in, or the news says she stays out; either way the roll is noted.
    expect(free.flags['domroll:JAP:AUS']).toBeDefined();
    expect(said(free, /stands by Australia|stays out of Australia's war/)).toBe(1);
    expect(held.flags['domroll:JAP:AUS']).toBeUndefined();
    expect(said(held, /stands by Australia|stays out of Australia's war/)).toBe(0);
    expect(atWar(held, 'UK', 'JAP')).toBe(false);
    // Asked again (a campaign's late roll, as a month ends): still none.
    expect(standsBy(held, 'JAP', 'AUS', held.turn)).toBe(false);
    expect(atWar(held, 'UK', 'JAP')).toBe(false);
  });

  it('a guarantee kept: Britain\'s to Greece', () => {
    const { held, free } = both(japan, 'JAP', 'UK', true);
    for (const g of [held, free]) declareWar(g, 'JAP', 'GRE');
    expect(atWar(free, 'UK', 'JAP')).toBe(true);
    expect(atWar(held, 'UK', 'JAP')).toBe(false);
    // (France's guarantee is its own, and it has no truce.)
    expect(atWar(held, 'FRA', 'JAP')).toBe(true);
    expect(held.headlines.some((h) => /Britain/.test(h.head ?? '') && /Greece/.test(h.head ?? ''))).toBe(false);
  });

  it('a patron answering for its client state', () => {
    // China at peace with Japan under a truce; a war on Manchukuo that China made stands in the book.
    const start = loadGame(japan)!;
    for (const [a, b] of [['JAP', 'CHN'], ['MAN', 'CHN']]) { start.nations[a].atWar = start.nations[a].atWar.filter((x) => x !== b); start.nations[b].atWar = start.nations[b].atWar.filter((x) => x !== a); }
    for (const k of Object.keys(start.flags)) if (k.startsWith('tie:') || k.startsWith('duty:')) delete start.flags[k];
    const { held, free } = both(saveGame(start), 'JAP', 'CHN', true);
    for (const g of [held, free]) {
      setWar(g, 'CHN', 'MAN');
      g.flags['war:CHN:MAN'] = g.turn;
      clientMonth(g);
    }
    expect(atWar(free, 'JAP', 'CHN')).toBe(true);
    expect(said(free, /war on Manchukuo is war on Japan/)).toBe(1);
    expect(atWar(held, 'JAP', 'CHN')).toBe(false);
    expect(said(held, /war on Manchukuo is war on Japan/)).toBe(0);
  });

  it('history\'s events: Turkey\'s declaration on Germany and Japan', () => {
    const { held, free } = both(japan, 'JAP', 'TUR', true);
    for (const g of [held, free]) expect(fireEvent(g, 'turkey-war-late')).toBe(true);
    expect(atWar(free, 'TUR', 'JAP')).toBe(true);
    expect(atWar(held, 'TUR', 'GER')).toBe(true);
    expect(atWar(held, 'TUR', 'JAP')).toBe(false);
    // An event whose only war the truce bars does not fire at all, and tells nothing.
    const only = loadGame(japan)!;
    truce(only, 'JAP', 'TUR');
    only.nations.TUR.align = 'allies';
    setWar(only, 'TUR', 'GER');
    const h0 = only.headlines.length;
    expect(fireEvent(only, 'turkey-war-late')).toBe(false);
    expect(only.headlines.length).toBe(h0);
    expect(atWar(only, 'TUR', 'JAP')).toBe(false);
  });

  it('a freed country\'s old wars, and its liberator\'s', () => {
    const { held, free } = both(japan, 'JAP', 'NED', true);
    for (const g of [held, free]) {
      setWar(g, 'JAP', 'UK');
      g.flags['fw:NED:JAP'] = 1; // (the Netherlands was at war with Japan when it fell: liberation.ts warsAtFall)
    }
    expect(rejoinWars(free, 'NED', 'UK')).toEqual(['JAP']);
    expect(atWar(free, 'NED', 'JAP')).toBe(true);
    expect(rejoinWars(held, 'NED', 'UK')).toEqual([]);
    expect(atWar(held, 'NED', 'JAP')).toBe(false);
    // Freed by Britain, it joins Britain's wars: Germany, and not the country it stands in a truce with.
    const pair = both(japan, 'JAP', 'NED', true);
    for (const g of [pair.held, pair.free]) {
      setWar(g, 'JAP', 'UK');
      setWar(g, 'GER', 'NED');
      capitulate(g, 'NED', 'GER');
      g.turn += 3;
      expect(liberate(g, 'NED', 'UK'), 'freed').toBe(true);
      expect(g.nations.NED.alive).toBe(true);
      expect(atWar(g, 'NED', 'GER')).toBe(true);
    }
    expect(atWar(pair.free, 'NED', 'JAP')).toBe(true);
    expect(atWar(pair.held, 'NED', 'JAP')).toBe(false);
  });

  it('a war owed after a great power\'s fall: the notice lapses and no war comes', () => {
    const { held, free } = both(peace, 'JAP', 'USA');
    for (const g of [held, free]) {
      g.nations.USA.align = 'allies';
      // (Notice given three years ago, long due: finish.ts.)
      g.flags['fin:USA:JAP'] = g.turn - 36;
      finishMonthOpen(g);
      expect(g.flags['fin:USA:JAP']).toBeUndefined();
    }
    expect(atWar(free, 'USA', 'JAP')).toBe(true);
    expect(atWar(held, 'USA', 'JAP')).toBe(false);
  });

  it('a spy caught at a great power\'s plans', () => {
    const plant = (g: Game, at: string, mission: Mission, nat: string): Agent => {
      const a: Agent = { id: g.intel.next++, nat, name: `Test ${g.intel.next}`, xp: 0, reg: g.byName[at].id, ready: g.turn, mission, born: g.turn };
      g.intel.agents.push(a);
      return a;
    };
    const was = { caught: INTEL.missions.bbPlans.caught, war: INTEL.caught.war };
    try {
      // (Every agent on this work is caught, and every catch is taken as a cause of war: the road at its widest.)
      INTEL.missions.bbPlans.caught = 1000;
      INTEL.caught.war = 1;
      const { held, free } = both(spain, 'ESP', 'JAP', true);
      for (const g of [held, free]) { plant(g, 'Tokyo', 'bbPlans', 'ESP'); intelTick(g, 'ESP'); }
      expect(atWar(free, 'JAP', 'ESP')).toBe(true);
      expect(said(free, /Japan declares war on Spain over the attempt on its plans/)).toBe(1);
      expect(said(held, /is caught at Tokyo/)).toBe(1);
      expect(atWar(held, 'JAP', 'ESP')).toBe(false);
      expect(said(held, /declares war/)).toBe(0);
    } finally { INTEL.missions.bbPlans.caught = was.caught; INTEL.caught.war = was.war; }
  });

  it('the Soviet staff\'s turn east, three months after Germany is beaten', () => {
    const { held, free } = both(japan, 'JAP', 'SOV', true);
    for (const g of [held, free]) {
      // Japan is at war with America, Germany was beaten three months ago, and the Soviet Union fights neither of Japan's enemies.
      setWar(g, 'JAP', 'USA');
      setWar(g, 'GER', 'UK');
      capitulate(g, 'GER', 'UK');
      expect(g.nations.GER.alive).toBe(false);
      g.turn += 3;
      expect(atWar(g, 'SOV', 'JAP')).toBe(false);
      pacificOpening(g);
    }
    expect(atWar(free, 'SOV', 'JAP')).toBe(true);
    expect(said(free, /turns east and declares war on Japan/)).toBe(1);
    // With the truce standing there is no war, and no news of one.
    expect(truceBars(held, 'SOV', 'JAP')).toBe(true);
    expect(atWar(held, 'SOV', 'JAP')).toBe(false);
    expect(said(held, /turns east/)).toBe(0);
  });

  it('a claim marched for: Greece\'s on Italy (no claim names Japan today, so this truce is written by hand)', () => {
    const a = HISTORY.ambitions.find((x) => x.id === 'epirus')!;
    expect([a.nat, a.on]).toEqual(['GRE', 'ITA']);
    // (Which claims are alive in a war is dealt from its seed: the first war in which this one is, at the fourth stop.)
    let text = '';
    for (let seed = 1; seed < 60 && !text; seed++) {
      const g = startOpen(createGame(seed, 'JAP'));
      expect(setStop(g, 4, true)).toBe(true);
      setParley(g, true);
      if (readable(g, a)) text = saveGame(g);
    }
    expect(text, 'a war with the claim alive').not.toBe('');
    const { held, free } = both(text, 'GRE', 'ITA', true);
    // Italy at war with Britain and its army gone from Albania: the claim is pressed, and then marched for.
    for (const g of [held, free]) {
      setWar(g, 'ITA', 'UK');
      for (const c of g.corps.filter((x) => x.nat === 'ITA' && g.regions[x.reg].name === 'Albania')) removeCorps(g, c);
    }
    let months = 0;
    for (; months < 30 && !atWar(free, 'GRE', 'ITA'); months++) { free.turn++; claimsMonth(free); }
    expect(atWar(free, 'GRE', 'ITA')).toBe(true);
    expect(said(free, /Greece marches for Northern Epirus/)).toBe(1);
    // The same months with the truce standing (kept standing: it is the road that is read here, not the truce's length).
    for (let k = 0; k < months + 6; k++) { held.turn++; truce(held, 'GRE', 'ITA'); claimsMonth(held); }
    expect(said(held, /Greece presses its claim/)).toBe(1);
    expect(atWar(held, 'GRE', 'ITA')).toBe(false);
    expect(said(held, /marches for/)).toBe(0);
    expect(held.flags[`amb:go:${a.id}`]).toBeUndefined();
    // (Nor has it taken a side: it stands where it stood.)
    expect(held.nations.GRE.align).toBe(loadGame(text)!.nations.GRE.align);
    expect(free.nations.GRE.align).toBe('allies_cobelligerent');
  });

  it('America\'s patience used up: it joins the Allies and is at war with the Axis, and not with Japan', () => {
    const { held, free } = both(peace, 'JAP', 'USA');
    for (const g of [held, free]) {
      setRoused(g, true);
      g.flags['roused:USA'] = 100; g.flags['roused:USA:full'] = g.turn; g.flags['roused:USA:at'] = 2;
      // (Japan stands beside the Axis, at war with Britain.)
      g.nations.JAP.align = 'axis_cobelligerent';
      closeDiplomacy(g);
      g.turn++;
      monthlyDiplomacy(g);
      g.turn++;
      monthlyDiplomacy(g);
      expect(bloc(g.nations.USA), 'America with the Allies').toBe('allies');
      expect(atWar(g, 'USA', 'GER')).toBe(true);
    }
    expect(atWar(free, 'USA', 'JAP')).toBe(true);
    expect(atWar(held, 'USA', 'JAP')).toBe(false);
    expect(truceBars(held, 'USA', 'JAP')).toBe(true);
  });

  it('a war an ally promised at the table: the month comes, and a truce signed since keeps it at home', () => {
    const { held, free } = both(peace, 'JAP', 'USA');
    const word = (g: Game): Pledge => ({ id: 1, by: 'USA', to: 'UK', kind: 'war', deal: 1, made: g.turn, first: g.turn, last: g.turn, enemy: 'JAP' });
    const before = saveGame(held);
    expect(goesToWar(held, word(held))).toBe(false);
    expect(atWar(held, 'USA', 'JAP')).toBe(false);
    // Nothing is said, and no offensive is opened for a war that has not come.
    expect(saveGame(held)).toBe(before);
    expect(goesToWar(free, word(free))).toBe(true);
    expect(atWar(free, 'USA', 'JAP')).toBe(true);
  });

  it('every place the rules make a war is on the list above', () => {
    // (A road added later fails here until the truce has been held against it too.)
    const dir = new URL('../src/campaign/', import.meta.url);
    const found: Record<string, number> = {};
    for (const f of (readdirSync(dir) as string[]).filter((x) => x.endsWith('.ts')).sort()) {
      const text = readFileSync(new URL(f, dir), 'utf8') as string;
      const n = (text.match(/\b(?:setWar|declareWar)\(g, /g) ?? []).length - (text.match(/export function (?:setWar|declareWar)\(g, /g) ?? []).length;
      if (n > 0) found[f] = n;
    }
    expect(found).toEqual({
      'ai.ts': 2, 'claims.ts': 2, 'diplomacy.ts': 2, 'domination.ts': 1, 'far.ts': 3, 'finish.ts': 1, 'game.ts': 8, 'guarantees.ts': 1, 'intel.ts': 1,
      'joinwar.ts': 1, 'liberation.ts': 2, 'pacific.ts': 3, 'roads.ts': 1, 'sandbox.ts': 1, 'turn.ts': 1, 'world.ts': 2,
    });
    // Each file that makes a war by a road of its own reads the truce there (ai.ts, turn.ts, whoever a player's broken word brings back once their own truces are struck, a claim's aid and the second
    // blow of Japan's war plans, roads.ts, and a war promised to a friend, joinwar.ts, go through declareWar, which reads it; the last act has no truces; the first
    // day's wars, sandbox.ts's among them, are set before anybody plays).
    for (const f of ['claims.ts', 'diplomacy.ts', 'far.ts', 'finish.ts', 'game.ts', 'guarantees.ts', 'intel.ts', 'liberation.ts', 'pacific.ts', 'world.ts']) {
      expect(readFileSync(new URL(f, dir), 'utf8') as string, f).toContain('truceBars(g, ');
    }
  });
});

describe('the truce in play', () => {
  it('holds for twenty-four months of a real war, is told when it has run, and bars nothing after', () => {
    const g = loadGame(peace)!;
    expect(truceLeft(g, 'JAP', 'USA')).toBe(24);
    const signed = g.flags['parley:truce:JAP:USA'];
    let months = 0;
    while (g.turn < signed + PARLEY.truce - 1) {
      month(g);
      months++;
      expect(atWar(g, 'JAP', 'USA'), `month ${months}`).toBe(false);
      expect(truceLeft(g, 'JAP', 'USA')).toBe(signed + 24 - g.turn);
      expect(truceBars(g, 'USA', 'JAP')).toBe(true);
    }
    expect(months).toBe(23);
    expect(parleyView(g)!.truces).toEqual([{ nat: 'USA', name: 'America', left: 1, of: 24, line: 'Truce with America: 1 of 24 months left. Its staff makes no war on you while it lasts. Declaring war on it ends the truce.' }]);
    expect(said(g, /truce/i)).toBe(0);
    const h0 = g.headlines.length;
    month(g);
    // The twenty-fourth month has run: the truce is over, and the news says so once.
    const over = g.headlines.slice(h0).filter((h) => /truce/i.test(h.text));
    expect(over).toHaveLength(1);
    expect(over[0]).toMatchObject({ nat: 'USA', head: 'The truce with America is over', text: 'The truce between Japan and America has run its 24 months. Either may go to war with the other again.' });
    expect(g.flags['parley:truce:JAP:USA']).toBeUndefined();
    expect(truceLeft(g, 'JAP', 'USA')).toBe(0);
    expect(truceBars(g, 'USA', 'JAP')).toBe(false);
    // Nothing bars a war between them now.
    if (!atWar(g, 'USA', 'JAP')) declareWar(g, 'USA', 'JAP');
    expect(atWar(g, 'USA', 'JAP')).toBe(true);
  }, 600000);
});

describe('the player ends it', () => {
  it('his own declaration of war ends the truce that day, and the news says who ended it', () => {
    const g = loadGame(peace)!;
    opening(g, 5);
    expect(parleyWarLine(g, 'JAP', 'USA')).toBe('You are in a truce with America, with 19 of its 24 months left. Declaring war ends it.');
    expect(parleyWarLine(g, 'JAP', 'UK')).toBeNull();
    expect(parleyWarLine(g, 'USA', 'JAP')).toBeNull(); // (the card is the player's)
    const h0 = g.headlines.length;
    expect(orderDeclare(g, 'USA')).toBe(true);
    expect(atWar(g, 'JAP', 'USA')).toBe(true);
    const told = g.headlines.slice(h0).map((h) => h.text);
    expect(told[0]).toBe('Japan breaks its truce with America.');
    expect(told).toContain('Japan declares war on the United States.');
    expect(g.flags['parley:truce:JAP:USA']).toBeUndefined();
    expect(parleyView(g)!.truces).toEqual([]);
    // America's staff is free again, and the war is read by the rule as any other.
    expect(truceBars(g, 'USA', 'JAP')).toBe(false);
    expect(parleyView(g)!.cards.map((c) => c.nat)).toContain('USA');
  });

  it('war on a client state tied to the other country ends it too', () => {
    const g = loadGame(america)!;
    truce(g, 'USA', 'JAP');
    expect(truceBars(g, 'USA', 'MAN')).toBe(true);
    expect(parleyWarLine(g, 'USA', 'MAN')).toBe('You are in a truce with Japan, with 24 of its 24 months left. Declaring war ends it.');
    const h0 = g.headlines.length;
    declareWar(g, 'USA', 'MAN');
    expect(g.headlines[h0].text).toBe('America breaks its truce with Japan.');
    expect(atWar(g, 'USA', 'MAN')).toBe(true);
    // War on Manchukuo is war on Japan, and nothing stands against it now.
    expect(atWar(g, 'USA', 'JAP')).toBe(true);
    expect(g.flags['parley:truce:JAP:USA']).toBeUndefined();
  });

  it('a truce that a war has ended by any other road is struck at the month\'s opening, quietly', () => {
    const g = loadGame(peace)!;
    setWar(g, 'JAP', 'USA');
    const h0 = g.headlines.length;
    opening(g);
    expect(g.flags['parley:truce:JAP:USA']).toBeUndefined();
    expect(g.headlines.length).toBe(h0);
  });
});
