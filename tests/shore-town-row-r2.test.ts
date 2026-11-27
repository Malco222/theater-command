// (Release 2; ruling 9 of the shore guns, the design director 26 November 2026 04:58Z, on Brian's 03:49Z: "battleships
// should be able to bombard coastal towns and troops near them".) The rules have always had three targets on a coast: the
// troops in the open, the defences of a held town and the city's works. The 3D's shell card and the fleet's page offered
// only two, so a coast lit red for its town alone opened a card with nothing on it. The card and the page now carry the
// town's own row, pressed as fleetshell:<fleet>:<region>:town. The fleet in hand also lists the coasts of its sea it
// cannot shell now, each with the rules' own sentence, which the map says in place of its general notice. It is the
// interface only: no switch, and nothing in the saved war changes until something is pressed.
import { describe, expect, it } from 'vitest';
import { allied, atWar, createGame } from '../src/campaign/game';
import { noEnemyThere, planBombard, whyNotBombard } from '../src/campaign/fleets';
import { zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { townHitText } from '../src/campaign/siege';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, orderBombard, orderFleet, orderSplit, previewBombard, stepAI } from '../src/campaign/turn';
import type { Fleet, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
type Hand = { coasts: number[]; noShell: { region: number; why: string }[] };
type Button = { label: string; act: string; ok: boolean; tip: string };
type Row = { title: string; lines: string[]; buttons: Button[] };
type Page = { id: string; note: string; sections: { heading: string; text: string; rows: Row[] }[] };
type Out = { ok: boolean; note: string; shell?: number };

/** A grand campaign with Britain at the table, played until she is at war with Germany and it is her month to give orders. */
function britain(seed = 3): Game {
  const g = startOpen(createGame(seed, 'UK'));
  for (let m = 0; m < 12; m++) {
    let guard = 0;
    while (!humanUp(g) && guard++ < 200) stepAI(g);
    beginHuman(g);
    if (g.nations.UK.atWar.length && g.nations.GER.atWar.includes('UK')) return g;
    endHuman(g);
  }
  throw new Error('Britain never went to war');
}

const named = (g: Game, name: string): Fleet => g.fleets.find((f) => f.name === name)!;

/** The Home Fleet on patrol in the North Sea, and a German coast there whose town alone can be shelled. */
function offTheTown(): { g: Game; home: Fleet; r: Region } {
  const g = britain();
  const home = named(g, 'Home Fleet');
  expect(orderFleet(g, home.id, zoneOf(g, 'nsea'), 'patrol')).toBe(true);
  const r = g.seas[home.zone].coast.map((id) => g.regions[id]).find((x) => {
    const can = planBombard(g, home, x, undefined, 'UK').can;
    return x.ctrl === 'GER' && can.town && !can.troops && !can.city;
  });
  if (!r) throw new Error('no coast held for its town alone');
  return { g, home, r };
}

const saved = (): string => (TC().save() as { text: string }).text;

describe('the town\'s defences on the shell card and the fleet\'s page', () => {
  it('a coast red for its town alone opens a card with the town\'s row, and its press shells the defences as the rules do', () => {
    const { g, home, r } = offTheTown();
    TC().load(saveGame(g));
    const before = saved();
    const hand = TC().fleetInHand(home.id) as Hand;
    expect(hand.coasts).toContain(r.id);
    const card = TC().page(`shell:${home.id}:${r.id}`) as Page;
    const rows = card.sections[0].rows;
    expect(rows.length).toBe(1);
    expect(rows[0].title).toBe('The town\'s defences');
    expect(rows[0].buttons).toEqual([expect.objectContaining({ act: `fleetshell:${home.id}:${r.id}:town`, ok: true })]);
    // its first line is the rules' own forecast for the town, said once
    const plan = previewBombard(loadGame(before)!, home.id, r.id, 'town')!;
    const forecast = townHitText(g, r, plan.town!, 'shells', false);
    expect(rows[0].lines[0]).toBe(forecast);
    expect(rows[0].lines.filter((l) => l.includes(forecast)).length).toBe(1);
    expect(rows[0].lines.some((l) => l.startsWith('Readiness:'))).toBe(true);
    expect(card.note).toMatch(/the defences of its town/);
    // the press: the rules' bombardment of the town, the same as the rules give it on the same war
    const out = TC().act(`fleetshell:${home.id}:${r.id}:town`) as Out;
    expect(out.ok).toBe(true);
    expect(out.shell).toBe(r.id);
    const same = loadGame(before)!;
    const rep = orderBombard(same, home.id, r.id, 'town')!;
    expect(out.note).toBe(rep.result);
    const after = loadGame(saved())!;
    const last = after.shoreReports[after.shoreReports.length - 1];
    expect(last).toMatchObject({ what: 'town', region: r.id, nat: 'UK' });
    expect(last.works).toBe(rep.works);
    expect(after.flags[`breach:${r.id}`]).toBe(same.flags[`breach:${r.id}`]);
    expect(after.flags[`breach:${r.id}`] ?? 0).toBeGreaterThan(0);
    // and once its guns have spoken, the card says so, as it did
    const again = TC().page(`shell:${home.id}:${r.id}`) as Page;
    expect(again.sections[0].rows.length).toBe(0);
    expect(again.sections[0].text).toMatch(/Its guns have spoken this month/);
  });

  it('the fleet\'s page offers the town\'s defences on a coast where the rules say the town can be shelled, and only there', () => {
    const { g, home, r } = offTheTown();
    TC().load(saveGame(g));
    const page = TC().page(`fleet:${home.id}`) as Page;
    const coasts = page.sections.find((x) => x.heading === 'COASTS TO SHELL')!;
    expect(coasts.rows.length).toBe((TC().fleetInHand(home.id) as Hand).coasts.length);
    let towns = 0;
    for (const row of coasts.rows) {
      const there = g.regions.find((x) => x.name === row.title)!;
      const can = previewBombard(g, home.id, there.id, 'town')!.can.town;
      const town = row.buttons.find((b) => b.act === `fleetshell:${home.id}:${there.id}:town`);
      expect(!!town).toBe(can);
      if (town) {
        towns++;
        expect(town.ok).toBe(true);
        expect(town.label).toBe('SHELL THE DEFENCES');
      }
      // every coast on the page has a target that can be pressed
      expect(row.buttons.some((b) => b.ok)).toBe(true);
    }
    expect(towns).toBeGreaterThan(0);
    const row = coasts.rows.find((x) => x.title === r.name)!;
    expect(row.buttons.map((b) => [b.label, b.ok])).toEqual([['SHELL THE TROOPS', false], ['SHELL THE DEFENCES', true], ['SHELL THE CITY', false]]);
    expect(row.lines.some((l) => /works/.test(l))).toBe(true);
    const out = TC().act(`fleetshell:${home.id}:${r.id}:town`) as Out;
    expect(out.ok).toBe(true);
  });

  it('a target the rules do not know is refused, and is never taken for the city', () => {
    const { g, home } = offTheTown();
    const works = g.seas[home.zone].coast.map((id) => g.regions[id]).find((x) => x.ctrl === 'GER' && previewBombard(g, home.id, x.id, 'city')!.can.city)!;
    TC().load(saveGame(g));
    const before = saved();
    const out = TC().act(`fleetshell:${home.id}:${works.id}:docks`) as Out;
    expect(out.ok).toBe(false);
    expect(out.note).toBe('The coast cannot be shelled now.');
    expect(saved()).toBe(before);
  });
});

describe('the coasts a fleet in hand cannot shell, with the rules\' reason', () => {
  it('lists every coast of its sea it cannot shell, each with whyNotBombard\'s sentence; its own side\'s quiet coasts say no enemy is there', () => {
    const { g, home } = offTheTown();
    TC().load(saveGame(g));
    const hand = TC().fleetInHand(home.id) as Hand;
    const sea = g.seas[home.zone].coast;
    const told = new Map(hand.noShell.map((x) => [x.region, x.why]));
    for (const id of sea) {
      const r = g.regions[id];
      const why = whyNotBombard(g, home, r, undefined, 'UK');
      const quiet = allied(g, 'UK', r.ctrl) && !r.units.some((u) => !u.dead && atWar(g, 'UK', u.nat));
      if (why === null) {
        expect(hand.coasts).toContain(id);
        expect(told.has(id)).toBe(false);
      } else if (quiet) {
        // (the design director's item 9, 26 November 2026 17:57Z: his own side's coast with no enemy on it says so)
        expect(told.get(id)).toBe(noEnemyThere(r));
        expect(told.get(id)).toBe(why);
      } else {
        expect(told.get(id)).toBe(why);
      }
    }
    // nothing off its sea, and no coast both offered and refused
    for (const x of hand.noShell) {
      expect(sea).toContain(x.region);
      expect(hand.coasts).not.toContain(x.region);
    }
    // a neutral's coast is refused in the rules' words ("The enemy does not hold ...", the UI director's mark of 25
    // November); Britain's own say that no enemy is there
    expect([...told.values()].some((w) => /^The enemy does not hold .*\.$/.test(w))).toBe(true);
    expect(hand.noShell.filter((x) => g.regions[x.region].ctrl === 'UK').map((x) => x.why)).toContainEqual(expect.stringMatching(/is not in enemy hands, and no enemy troops stand there\.$/));
  });

  it('says why: in harbour, too few heavy guns, its guns already spoken', () => {
    const { g, home, r } = offTheTown();
    // a squadron of cruisers and destroyers split off at sea: too light to shell
    const light = orderSplit(g, home.id, { ca: 2, dd: 4 });
    expect(light).toBeGreaterThan(0);
    const text = saveGame(g);
    TC().load(text);
    const why = (TC().fleetInHand(light) as Hand).noShell.find((x) => x.region === r.id)?.why;
    expect(why).toMatch(/too few heavy guns/);
    expect((TC().fleetInHand(light) as Hand).coasts).toEqual([]);
    // its card, opened anyway (the lit ships of a tray once the rest are split off), gives that reason, not a general line
    const card = TC().page(`shell:${light}:${r.id}`) as Page;
    expect(card.sections[0].rows.length).toBe(0);
    expect(card.sections[0].text).toBe(why);
    // once the Home Fleet has fired, every enemy coast of its sea says its guns have spoken
    expect((TC().act(`fleetshell:${home.id}:${r.id}:town`) as Out).ok).toBe(true);
    const fired = TC().fleetInHand(home.id) as Hand;
    expect(fired.coasts).toEqual([]);
    const enemy = fired.noShell.filter((x) => atWar(g, 'UK', g.regions[x.region].ctrl));
    expect(enemy.length).toBeGreaterThan(0);
    for (const x of enemy) expect(x.why).toMatch(/already shelled a coast this month/);
    // in harbour: send it to sea first
    const war = loadGame(text)!;
    const port = named(war, 'Home Fleet');
    expect(orderFleet(war, port.id, port.home, 'port')).toBe(true);
    TC().load(saveGame(war));
    const moored = TC().fleetInHand(port.id) as Hand;
    expect(moored.coasts).toEqual([]);
    const off = moored.noShell.filter((x) => atWar(war, 'UK', war.regions[x.region].ctrl));
    expect(off.length).toBeGreaterThan(0);
    for (const x of off) expect(x.why).toMatch(/is in harbour/);
  });

  it('reading the fleet in hand, its page and the shell card changes nothing in the saved war', () => {
    const { g, home, r } = offTheTown();
    TC().load(saveGame(g));
    const before = saved();
    for (const f of g.fleets.filter((x) => x.nat === 'UK')) {
      const hand = TC().fleetInHand(f.id) as Hand | null;
      TC().page(`fleet:${f.id}`);
      for (const c of [...(hand?.coasts ?? []), ...(hand?.noShell ?? []).map((x) => x.region)]) TC().page(`shell:${f.id}:${c}`);
    }
    TC().page(`shell:${home.id}:${r.id}`);
    expect(saved()).toBe(before);
  });
});

describe('no coast lit red opens an empty card', () => {
  it('for every fleet of five seats, every coast it is offered has a card with a target that can be pressed', () => {
    let coasts = 0, townOnly = 0;
    for (const [nat, seed] of [['UK', 3], ['GER', 3], ['ITA', 5], ['UK', 7], ['SOV', 3]] as const) {
      const g = startOpen(createGame(seed, nat));
      for (let m = 0; m < 4; m++) {
        let guard = 0;
        while (!humanUp(g) && guard++ < 200) stepAI(g);
        beginHuman(g);
        if (m < 3) endHuman(g);
      }
      TC().load(saveGame(g));
      const before = saved();
      for (const f of g.fleets.filter((x) => x.nat === nat)) {
        const hand = TC().fleetInHand(f.id) as Hand | null;
        for (const c of hand?.coasts ?? []) {
          coasts++;
          const rows = (TC().page(`shell:${f.id}:${c}`) as Page).sections[0].rows;
          expect(rows.length).toBeGreaterThan(0);
          expect(rows.every((x) => x.buttons.every((b) => b.ok))).toBe(true);
          if (rows.length === 1 && rows[0].title === 'The town\'s defences') townOnly++;
        }
      }
      expect(saved()).toBe(before);
    }
    expect(coasts).toBeGreaterThan(0);
    expect(townOnly).toBeGreaterThan(0);
  }, 120_000);
});
