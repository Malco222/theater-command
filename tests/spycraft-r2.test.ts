// Spycraft (release 2; Brian, 9 December 2026 17:59Z: yes to three spy ideas, Night drop, Cover stories and Radio
// hunters), each behind its own switch in the campaign (spycraft.ts). Off, every war plays out as before.
import { afterEach, describe, expect, it } from 'vitest';
import { createGame, setWar } from '../src/campaign/game';
import { INTEL, caughtChance, corpsKnown, intelTick, reconnoitre, sendAgent, spyRoom, whyNotMission, whyNotSend, setMission, booksOf } from '../src/campaign/intel';
import {
  SPYCRAFT, buildVans, computerVans, coverOf, dropAgent, dropCost, dropOn, dropReach, hasVans, huntBoost, radioOf, setCoverRule, setDropRule, setRadio,
  setRadioRule, takeCover, whyNotCover, whyNotDrop, whyNotVans,
} from '../src/campaign/spycraft';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import type { Agent, Game, Mission } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

const free = (seed = 7, human: string | null = 'UK'): Game => startOpen(createGame(seed, human));
const keep = structuredClone({ enemy: INTEL.enemy, missions: INTEL.missions });
afterEach(() => {
  Object.assign(INTEL.enemy, structuredClone(keep.enemy));
  Object.assign(INTEL.missions, structuredClone(keep.missions));
});
const plant = (g: Game, at: string, mission: Mission = 'watch', nat = 'UK'): Agent => {
  const a: Agent = { id: g.intel.next++, nat, name: `Test ${g.intel.next}`, xp: 0, reg: g.byName[at].id, ready: g.turn, mission, born: g.turn - 5 };
  g.intel.agents.push(a);
  return a;
};
const allOn = (g: Game): void => { setDropRule(g, true); setCoverRule(g, true); setRadioRule(g, true); };
const rich = (g: Game, nat = 'UK'): void => { g.nations[nat].pp = 500; };

describe('the switches', () => {
  it('are off in a new campaign and leave the old chances alone; each is kept with the save', () => {
    const g = free();
    expect(dropOn(g)).toBe(false);
    const a = plant(g, 'Ruhr');
    const before = caughtChance(g, a);
    a.cover = 'diplomat'; a.radio = 'rarely'; a.drop = g.turn;
    expect(caughtChance(g, a)).toBe(before);
    expect(coverOf(g, a)).toBe('plain');
    expect(radioOf(g, a)).toBe('often');
    allOn(g);
    const back = loadGame(saveGame(g))!;
    expect(dropOn(back)).toBe(true);
    expect(coverOf(back, back.intel.agents[0])).toBe('diplomat');
    setDropRule(back, false);
    expect(dropOn(back)).toBe(false);
  });
  it('take only in the grand campaign (the secret war is its own)', () => {
    const g = createGame(7, 'UK');
    expect(setDropRule(g, true)).toBe(false);
    expect(dropOn(g)).toBe(false);
  });
});

describe('night drop', () => {
  it('parachutes the agent onto enemy ground within a bomber\'s reach: at work this month, for the price', () => {
    const g = free(); allOn(g); rich(g);
    const a = plant(g, 'London', 'guard');
    const ruhr = g.byName.Ruhr.id;
    expect(whyNotDrop(g, 'UK', a.id, ruhr)).toBeNull();
    const pp = g.nations.UK.pp;
    expect(dropAgent(g, 'UK', a.id, ruhr)).toBe(true);
    expect(g.nations.UK.pp).toBe(pp - SPYCRAFT.drop.cost);
    expect(a.reg).toBe(ruhr);
    expect(a.ready).toBe(g.turn);
    // By road the same agent would be at work next month.
    const b = plant(g, 'London', 'guard');
    sendAgent(g, 'UK', b.id, ruhr);
    expect(b.ready).toBe(g.turn + INTEL.agents.travel);
    // The landing is the danger.
    const walked = caughtChance(g, b);
    expect(caughtChance(g, a)).toBeCloseTo(walked + SPYCRAFT.drop.risk, 6);
    // ...and the agent cannot hop on at once.
    expect(whyNotSend(g, 'UK', a.id, g.byName.Hamburg.id)).toMatch(/arrived/);
  });
  it('is refused on his own side\'s ground, beyond the bombers\' reach and without the money', () => {
    const g = free(); allOn(g); rich(g);
    const a = plant(g, 'London', 'guard');
    expect(whyNotDrop(g, 'UK', a.id, g.byName.Paris.id)).toMatch(/own side/);
    const far = dropReach(g, 'UK', g.byName.Moscow.id);
    expect(far.from).toBe(-1);
    expect(whyNotDrop(g, 'UK', a.id, g.byName.Moscow.id)).toMatch(/reach/);
    g.nations.UK.pp = 0;
    expect(whyNotDrop(g, 'UK', a.id, g.byName.Ruhr.id)).toMatch(new RegExp(dropCost().toLocaleString('en-US')));
    setDropRule(g, false);
    rich(g);
    expect(whyNotDrop(g, 'UK', a.id, g.byName.Ruhr.id)).toMatch(/switched off/);
  });
  it('counts the landing in the first month only', () => {
    const g = free(); allOn(g); rich(g);
    const a = plant(g, 'London', 'guard');
    dropAgent(g, 'UK', a.id, g.byName.Ruhr.id);
    INTEL.missions.watch.caught = 0;
    INTEL.enemy.chance = 0;
    expect(caughtChance(g, a)).toBeCloseTo(SPYCRAFT.drop.risk, 6);
    g.turn++;
    // The month's draw still counts the landing (the drop month and the one after), then it is forgotten.
    expect(caughtChance(g, a)).toBeCloseTo(SPYCRAFT.drop.risk, 6);
    // (With nothing but the landing to fear, the draw is the landing's alone; seed 7 lets this agent through.)
    intelTick(g, 'UK');
    expect(g.intel.agents.includes(a)).toBe(true);
    expect(a.drop).toBeUndefined();
    expect(a.came).toBeUndefined();
    expect(caughtChance(g, a)).toBe(0);
  });
});

describe('cover stories', () => {
  it('a diplomat is caught half as often at peace, expelled rather than lost, and keeps clean hands', () => {
    const g = free(); allOn(g);
    const a = plant(g, 'Stockholm');
    const plain = caughtChance(g, a);
    expect(takeCover(g, 'UK', a.id, 'diplomat')).toBe(true);
    // Abroad at work, the new cover takes a month.
    expect(a.ready).toBe(g.turn + SPYCRAFT.cover.settle);
    expect(whyNotCover(g, 'UK', a.id, 'journalist')).toMatch(/settling/);
    a.ready = g.turn; delete a.recover;
    expect(caughtChance(g, a)).toBeCloseTo(plain * SPYCRAFT.cover.diplomat.caught, 6);
    expect(whyNotMission(g, 'UK', a.id, 'factory')).toMatch(/clean hands/);
    // Caught at peace: sent home, not lost.
    INTEL.missions.watch.caught = 0.95;
    g.turn++;
    intelTick(g, 'UK');
    expect(g.intel.agents.includes(a)).toBe(true);
    expect(g.regions[a.reg].ctrl).toBe('UK');
    expect(g.intel.notes.some((n) => n.what === 'expelled')).toBe(true);
  });
  it('at war the embassies are shut: a diplomat is as exposed as anyone', () => {
    const g = free(); allOn(g);
    const a = plant(g, 'Ruhr');
    const plain = caughtChance(g, a);
    a.cover = 'diplomat';
    expect(caughtChance(g, a)).toBeCloseTo(plain, 6);
    expect(whyNotMission(g, 'UK', a.id, 'factory')).toBeNull();
  });
  it('a journalist reaches a country at peace the same month, and asks too many questions', () => {
    const g = free(); allOn(g);
    const a = plant(g, 'London', 'guard');
    takeCover(g, 'UK', a.id, 'journalist');
    expect(a.ready).toBe(g.turn); // at home, a cover is taken at once
    sendAgent(g, 'UK', a.id, g.byName.Stockholm.id);
    expect(a.ready).toBe(g.turn);
    const b = plant(g, 'Stockholm');
    expect(caughtChance(g, a)).toBeCloseTo(caughtChance(g, b) * SPYCRAFT.cover.journalist.caught, 6);
    // To a country at war, the road as before.
    const c = plant(g, 'London', 'guard');
    takeCover(g, 'UK', c.id, 'journalist');
    sendAgent(g, 'UK', c.id, g.byName.Ruhr.id);
    expect(c.ready).toBe(g.turn + INTEL.agents.travel);
  });
  it('a businessman reads the books in any town with industry, and is suspect at war', () => {
    const g = free(); allOn(g);
    const a = plant(g, 'Ruhr');
    expect(whyNotMission(g, 'UK', a.id, 'books')).toMatch(/businessman/);
    const plain = caughtChance(g, a, 'books');
    a.cover = 'business';
    expect(whyNotMission(g, 'UK', a.id, 'books')).toBeNull();
    expect(caughtChance(g, a, 'books')).toBeCloseTo(plain * SPYCRAFT.cover.business.war, 6);
    setMission(g, 'UK', a.id, 'books');
    expect(booksOf(g, 'GER')).not.toBeNull();
    // Off, the books are kept in the capital again.
    setCoverRule(g, false);
    expect(whyNotMission(g, 'UK', a.id, 'books')).not.toBeNull();
  });
});

describe('radio hunters', () => {
  it('reporting rarely is safer, but the armies in view are last month\'s news', () => {
    const g = free(); allOn(g);
    const at = g.regions.find((r) => r.ctrl === 'GER' && r.units.some((c) => !c.dead && c.nat === 'GER'))!;
    const a = plant(g, at.name);
    const often = caughtChance(g, a);
    expect(setRadio(g, 'UK', a.id, 'rarely')).toBe(true);
    expect(caughtChance(g, a)).toBeCloseTo(often * SPYCRAFT.radio.rarely, 6);
    g.intel.known = {};
    reconnoitre(g);
    const foe = g.regions[a.reg].units.find((c) => !c.dead && c.nat === 'GER')!;
    expect(foe).toBeDefined();
    expect(corpsKnown(g, foe).age).toBe(1);
    setRadio(g, 'UK', a.id, 'often');
    g.intel.known = {};
    reconnoitre(g);
    expect(corpsKnown(g, foe).age).toBe(0);
  });
  it('vans make a busy transmitter easy to find, and help the hunters at home', () => {
    const g = free(); allOn(g);
    const a = plant(g, 'Ruhr');
    const often = caughtChance(g, a);
    g.flags['vans:GER'] = g.turn;
    expect(hasVans(g, 'GER')).toBe(true);
    expect(caughtChance(g, a)).toBeCloseTo(Math.min(0.95, often * SPYCRAFT.radio.vans.often), 6);
    setRadio(g, 'UK', a.id, 'rarely');
    expect(caughtChance(g, a)).toBeCloseTo(often * SPYCRAFT.radio.rarely * SPYCRAFT.radio.vans.rarely, 6);
    expect(huntBoost(g, 'UK')).toBe(1);
    g.nations.UK.pp = 0;
    expect(whyNotVans(g, 'UK')).toMatch(/treasury/);
    rich(g);
    expect(buildVans(g, 'UK')).toBe(true);
    expect(huntBoost(g, 'UK')).toBe(SPYCRAFT.radio.vans.hunt);
    expect(whyNotVans(g, 'UK')).toMatch(/already/);
  });
  it('an enemy at war builds its vans once it meets his agents', () => {
    const g = free(); allOn(g);
    g.nations.GER.pp = 500;
    computerVans(g, 'UK');
    expect(hasVans(g, 'GER')).toBe(false);
    plant(g, 'Ruhr');
    computerVans(g, 'UK');
    expect(hasVans(g, 'GER')).toBe(true);
    expect(g.intel.notes.some((n) => n.what === 'vans')).toBe(true);
    // Never a country at peace with him.
    g.nations.SWE.pp = 500;
    plant(g, 'Stockholm');
    computerVans(g, 'UK');
    expect(hasVans(g, 'SWE')).toBe(false);
  });
});

describe('the 3D bridge', () => {
  it('switches each from Options, and the secret service shows them', () => {
    const tc = TC();
    tc.start({ human: 'UK', view: 'grand', world: true, from: 1, seed: 7 });
    tc.r2Ship(['spydroprule', 'spycoverrule', 'spyradiorule']);
    let v = tc.view();
    expect([v.spyDrop, v.spyCover, v.spyRadio]).toEqual([true, true, true]);
    const off = tc.act('spydroprule:off');
    expect(off.ok).toBe(true);
    expect(off.view.spyDrop).toBe(false);
    // Turned off by hand, the ship list leaves it off.
    expect(tc.r2Ship(['spydroprule'])).toBeNull();
    expect(tc.view().spyDrop).toBe(false);
    tc.act('spydroprule:on');
    v = tc.view();
    expect(v.spyDrop).toBe(true);
    const ruhr = 6;
    const page = tc.page('spies', ruhr);
    const text = JSON.stringify(page);
    expect(text).toMatch(/DROP ON RUHR BY NIGHT/);
    expect(text).toMatch(/RADIO-DETECTION VANS/);
    expect(text).toMatch(/Cover: none/);
    const agent = v.agents[0];
    const why = tc.agentWhy(agent.id, ruhr);
    expect(why.dropOn).toBe(true);
    expect(why.dropCost).toBe(dropCost());
    expect(agent.covers.map((c: { id: string }) => c.id)).toEqual(['plain', 'diplomat', 'journalist', 'business']);
    expect(agent.radios.map((c: { id: string }) => c.id)).toEqual(['often', 'rarely']);
    const took = tc.act(`spy:cover:${agent.id}:journalist`);
    expect(took.ok).toBe(true);
    expect(tc.view().agents[0].cover).toBe('journalist');
  });
});

describe('with every switch off', () => {
  it('a year of the secret war plays out exactly as it did', () => {
    const play = (on: boolean): string => {
      const g = free(11, 'UK');
      if (on) { allOn(g); setDropRule(g, false); setCoverRule(g, false); setRadioRule(g, false); }
      plant(g, 'Ruhr'); plant(g, 'Berlin', 'books'); plant(g, 'Stockholm');
      INTEL.enemy.chance = 0.5;
      for (let m = 0; m < 12; m++) { g.turn++; intelTick(g, 'UK'); reconnoitre(g); }
      return saveGame(g);
    };
    expect(play(true)).toBe(play(false));
  });
});

describe('the 3D game is wired for all three', () => {
  it('ships each ON in release 2, with its Options row, its view field and the agent card\'s chips', () => {
    const src = (f: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${f}`, import.meta.url), 'utf8');
    const ship = src('Release2Ship.cpp'), pc = src('Campaign/CampaignPlayerController.cpp'), cs = src('Campaign/CampaignSession.cpp'), hud = src('Campaign/CampaignHUD.cpp');
    for (const [row, id, field, flag] of [['spydrop', 'spydroprule', 'spyDrop', 'bSpyDrop'], ['spycover', 'spycoverrule', 'spyCover', 'bSpyCover'], ['spyradio', 'spyradiorule', 'spyRadio', 'bSpyRadio']]) {
      expect(ship).toMatch(new RegExp(`\\{ TEXT\\("${row}"\\), EKind::CampaignRule, TEXT\\(""\\), TEXT\\(""\\), TEXT\\("${id}"\\), true,`));
      expect(pc).toContain(`Add(TEXT("${id}")`);
      expect(pc).toContain(`Id == TEXT("${id}")`);
      expect(cs).toContain(`TryGetBoolField(TEXT("${field}"), Out.${flag})`);
    }
    expect(cs).toContain('ReadCraft(TEXT("covers"), Agent.Covers)');
    expect(pc).toContain('FString::Printf(TEXT("spy:drop:%d"), AgentInHand)');
    expect(hud).toContain('LayCraft(');
  });
});
