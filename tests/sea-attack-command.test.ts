// His own ATTACK on an enemy fleet at sea, commanded by him (release 2, the 3D game's row `seacommand`; Battle/SEA-LIVE.md):
// COMMAND THE FLEET stands beside SEND THEM IN, TC.seaAttack opens the very battle the order would come to, and the order
// is given with his result as the battle ends. And a battle fought by hand is not lost with the game closed on its
// result's card: the save carries it to the month's end.
import { afterEach, describe, expect, it } from 'vitest';
import { attackAhead } from '../src/battle/sea/handoff';
import { orderFleetAttack } from '../src/campaign/fleetattack';
import { createGame } from '../src/campaign/game';
import { setFog } from '../src/campaign/intel';
import { sail, zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Fleet, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const text = (): string => TC().save().text as string;
type Button = { label: string; act: string; ok: boolean; tip: string };

/** Germany's first month, the fog lifted, with Britain's Home Fleet where it is put (null: in its harbour). */
function war(home: string | null, seed = 3): { text: string; g: Game; mine: Fleet; foe: Fleet } {
  const g = startOpen(createGame(seed, 'GER'));
  for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g);
  beginHuman(g);
  setFog(g, false);
  const mine = g.fleets.find((f) => f.name === 'Battle Fleet')!, foe = g.fleets.find((f) => f.name === 'Home Fleet')!;
  expect(sail(g, foe, home ? zoneOf(g, home) : foe.home, home ? 'patrol' : 'port')).toBe(true);
  return { text: saveGame(g), g, mine, foe };
}
const buttons = (id: number, target: number): Button[] => TC().page(`fleetattack:${id}:${target}`).top;
/** The battle now open, played to its end with no order given. */
function fight(): any {
  TC().battleSpeed(4);
  for (let k = 0; k < 600 && !TC().battleTick(4).over; k++);
  return TC().battleEnd();
}
const reports = (g: Game): number => g.seaReports.length;

afterEach(() => { TC().seaMode('never'); });

describe('the button', () => {
  it('stands beside SEND THEM IN where the game lets him command his fleets, and only there', () => {
    const w = war('nsea');
    TC().load(w.text);
    expect(buttons(w.mine.id, w.foe.id).map((b) => b.label)).toEqual(['SEND THEM IN', 'CALL IT OFF']);
    TC().seaMode('ask');
    const now = buttons(w.mine.id, w.foe.id);
    expect(now.map((b) => b.label)).toEqual(['COMMAND THE FLEET', 'SEND THEM IN', 'CALL IT OFF']);
    expect(now[0]).toMatchObject({ act: `fleetcommand:${w.mine.id}:${w.foe.id}`, ok: true });
  });

  it('is not there for a fleet in harbour, nor where the order is refused', () => {
    const w = war(null);
    TC().load(w.text);
    TC().seaMode('ask');
    const port = buttons(w.mine.id, w.foe.id);
    expect(port.map((b) => b.label)).toEqual(['SEND THEM IN', 'CALL IT OFF']);
    expect(port[0].tip).toContain('catch him at sea'); // (why there is no button: said, not left to be guessed)
    const at = war('nsea');
    at.mine.attacked = at.g.turn;
    TC().load(saveGame(at.g));
    TC().seaMode('ask');
    expect(buttons(at.mine.id, at.foe.id).map((b) => b.label)).toEqual(['SEND THEM IN', 'CALL IT OFF']);
  });
});

describe('the battle an attack comes to', () => {
  it('is found on a copy, on the dice the order itself will throw, and nothing is changed', () => {
    let met = 0, none = 0;
    for (let seed = 1; seed <= 12; seed++) {
      const w = war('nsea', seed);
      if (seed % 3 === 0) w.foe.stance = 'raid' as Fleet['stance']; // (a raider has to be found first)
      const was = saveGame(w.g), ahead = attackAhead(w.g, w.mine.id, w.foe.id);
      expect(saveGame(w.g)).toBe(was);
      const out = orderFleetAttack(w.g, w.mine.id, w.foe.id)!;
      expect(!!ahead).toBe(out.outcome === 'fought');
      if (ahead) {
        met++;
        expect(ahead.meeting.zone).toBe(out.report!.zone);
        expect(ahead.meeting.mine).toContain(w.mine.id);
        expect(ahead.meeting.met).toContain(w.foe.id);
        expect(ahead.ticket.att.human).toBe(true);
      } else none++;
    }
    expect(met).toBeGreaterThan(0);
    expect(none).toBeGreaterThan(0);
  });

  it('is none for a fleet in harbour', () => {
    const w = war(null);
    expect(attackAhead(w.g, w.mine.id, w.foe.id)).toBeNull();
    TC().load(w.text);
    expect(TC().seaAttack(w.mine.id, w.foe.id)).toBeNull();
  });

  it('commanded: the order is given as the battle ends, on his result, and SEND THEM IN answers it once', () => {
    const w = war('nsea');
    TC().load(w.text);
    TC().seaMode('ask');
    const before = text(), start = TC().seaAttack(w.mine.id, w.foe.id);
    expect(start.head.title).toBe('The action in the North Sea');
    expect(start.look.lat).toBeGreaterThan(50);
    expect(text()).toBe(before);
    const end = fight();
    expect(end.after.lines.length).toBeGreaterThan(0);
    // Booked already, so a war saved with the result's card up has it.
    const kept = text(), g = loadGame(kept)!, last = g.seaReports[g.seaReports.length - 1];
    expect(reports(g)).toBe(reports(loadGame(before)!) + 1);
    expect(last.odds).toBeCloseTo(end.R, 9);
    const booked = last.att.concat(last.def).reduce((n, s) => n + s.sunk.bb + s.sunk.cv + s.sunk.ca + s.sunk.dd, 0);
    const field = Object.values(end.sunk as Record<string, Record<string, number>>).reduce((n, s) => n + Object.values(s).reduce((x, y) => x + y, 0), 0);
    expect(booked).toBe(field);
    // The table asks for the order's own answer, to show the guns and the ships that went down.
    const act = `fleetattack:${w.mine.id}:${w.foe.id}`, said = TC().act(act);
    expect(said).toMatchObject({ ok: true, outcome: 'fought', seaFight: last.zone });
    expect(said.note.length).toBeGreaterThan(10);
    expect(said.note).not.toContain('your staff commanded');
    expect(said.view).toBeTruthy();
    expect(said.sunk.reduce((n: number, x: { n: number }) => n + x.n, 0)).toBe(booked);
    expect(text()).toBe(kept);
    // Once: asked again, it is an order like any other, and a fleet attacks once a month.
    expect(TC().act(act)).toMatchObject({ ok: false });
    expect(text()).toBe(kept);
  }, 60_000);

  it('handed to the staff, the card tells what their settlement cost each side, as the war has it', () => {
    const w = war('nsea');
    TC().load(w.text);
    TC().seaMode('ask');
    TC().seaAttack(w.mine.id, w.foe.id);
    TC().battleSpeed(4);
    TC().battleTick(4);
    TC().battleOrder({ do: 'dice' });
    const end = fight(), g = loadGame(text())!, last = g.seaReports[g.seaReports.length - 1];
    const lost = (sides: typeof last.att): number => sides.reduce((n, s) => n + s.sunk.bb + s.sunk.cv + s.sunk.ca + s.sunk.dd, 0);
    const sum = (n: Record<string, number>): number => Object.values(n).reduce((x, y) => x + y, 0);
    expect(lost(last.att) + lost(last.def)).toBeGreaterThan(0);
    expect(sum(end.after.mine)).toBe(lost(last.att));
    expect(sum(end.after.theirs)).toBe(lost(last.def));
    expect(end.after.lines[end.after.lines.length - 1]).toMatch(/^In all you lost /);
  }, 60_000);

  it('left before its end, the war is as it was, and the staff fights it when asked, saying so', () => {
    const w = war('nsea');
    TC().load(w.text);
    TC().seaMode('ask');
    const before = text();
    TC().seaAttack(w.mine.id, w.foe.id);
    TC().battleTick(4);
    expect(text()).toBe(before);
    const said = TC().act(`fleetattack:${w.mine.id}:${w.foe.id}:staff`);
    expect(said).toMatchObject({ ok: true, outcome: 'fought' });
    expect(said.note).toMatch(/^This battle could not be fought by hand, so your staff commanded the fleet\. /);
  });

  it('another war opened while it is fought is left alone', () => {
    const w = war('nsea');
    TC().load(w.text);
    TC().seaAttack(w.mine.id, w.foe.id);
    TC().load(war('nsea', 5).text);
    const other = text();
    expect(fight().after).toBeTruthy();
    expect(text()).toBe(other);
  }, 60_000);
});

describe("a month's battle fought by hand, and the game closed on its result", () => {
  /** Germany's Battle Fleet and Britain's Home Fleet both on patrol in the North Sea: they meet as the month closes. */
  const meeting = (): string => { const w = war('nsea', 5); expect(sail(w.g, w.mine, zoneOf(w.g, 'nsea'), 'patrol')).toBe(true); return saveGame(w.g); };

  it('the save carries it, and the month ends with it as if the game had stayed open', () => {
    TC().load(meeting());
    TC().seaMode('ask');
    const { sea } = TC().endMonth();
    expect(sea).toBeTruthy();
    TC().seaStart(sea.key);
    const end = fight(), kept = text();
    expect(kept).toContain('seaFought');
    const finish = (): string => { let out = TC().endMonth(); while (out.sea) { expect(out.sea.key).not.toBe(sea.key); out = TC().seaLeave(out.sea.key); } return text(); };
    const stayed = finish();
    TC().load(war(null, 7).text); // (another war in between: nothing of this one is left in it)
    expect(text()).not.toContain('seaFought');
    TC().load(kept);
    TC().seaMode('ask');
    expect(text()).toBe(kept);
    const opened = finish();
    expect(opened).toBe(stayed);
    expect(opened).not.toContain('seaFought');
    expect(loadGame(opened)!.seaReports.some((r) => Math.abs(r.odds - end.R) < 1e-9)).toBe(true);
  }, 90_000);

  it('a result that does not read right, or is of another month, is left out', () => {
    TC().load(meeting());
    TC().seaMode('ask');
    const { sea } = TC().endMonth();
    TC().seaStart(sea.key);
    fight();
    const kept = JSON.parse(text());
    const at = kept.flags ? kept : kept.g ?? kept.game;
    const good = at.flags.seaFought[0];
    for (const bad of [null, 7, [[good[0], null]], [[good[0], { ...good[1], fought: { R: 'x', sunk: {} } }]], [['1:2:GER', good[1]]], [[good[0], { ...good[1], meeting: { ...good[1].meeting, turn: 99 } }]]]) {
      at.flags.seaFought = bad;
      TC().load(JSON.stringify(kept));
      expect(text()).not.toContain('seaFought');
    }
  }, 60_000);
});
