// The head of the 3D game's DIPLOMACY says what is so today. Its political capital a month is what THE CABINET counts. Where trade is by agreement, its trade partners are the
// countries he has signed with, as many as MONEY counts, and it promises no money for a neutral that only leans his way.
// And America's patience stands there while it counts: once America is in the war, its own page says the rest.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { createGame, setWar } from '../src/campaign/game';
import { setRoused } from '../src/campaign/roused';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { dealsOf, signTrade } from '../src/campaign/trade';

interface Office { income: number; wind: string; help: string; partners: number; rows: { nat: string; trades: boolean }[]; roused: { over?: boolean; lines: string[] } | null }
const TC = (globalThis as unknown as { TC: { load(t: string): unknown; diplomacy(): Office; ledger(): { income: { label: string; count: number }[] }; page(id: string): { note: string; top: { label: string; act: string; danger?: boolean }[]; sections: { heading: string }[] }; act(a: string): unknown } }).TC;

describe('the head of DIPLOMACY', () => {
  it('counts the trade agreements that MONEY counts, and names those partners in the list', () => {
    const g = startOpen(createGame(3, 'GER'));
    for (const n of Object.values(g.nations)) if (dealsOf(g, 'GER').length < 2 && !dealsOf(g, 'GER').some((d) => d.a === n.id || d.b === n.id)) signTrade(g, 'GER', n.id, new Map(), true);
    const signed = dealsOf(g, 'GER').map((d) => (d.a === 'GER' ? d.b : d.a));
    expect(signed.length).toBeGreaterThan(0);
    TC.load(saveGame(g));
    const office = TC.diplomacy();
    expect(office.partners).toBe(signed.length);
    expect(TC.ledger().income.find((l) => l.label === 'Trade agreements')!.count).toBe(signed.length);
    expect(office.rows.filter((r) => r.trades).map((r) => r.nat).sort()).toEqual(signed.filter((n) => office.rows.some((r) => r.nat === n)).sort());
    expect(office.help).toContain('TRADE AGREEMENTS');
    expect(office.help).not.toContain('trades with you');
  }, 120000);

  it('says the same political capital a month as THE CABINET, whose switch for a secure office names what a press does', () => {
    const g = startOpen(createGame(3, 'GER'));
    TC.load(saveGame(g));
    const cabinet = TC.page('cabinet');
    const each = /Political capital \d+ of 30, \+([\d.]+) a month\./.exec(cabinet.note)!;
    expect(TC.diplomacy().income).toBe(Number(each[1]));
    const office = (): { label: string; act: string; danger?: boolean } => TC.page('cabinet').top.find((b) => b.act.startsWith('cabinet:office:'))!;
    const was = office();
    TC.act(was.act);
    const now = office();
    const fall = [was, now].find((b) => b.act === 'cabinet:office:fall')!, secure = [was, now].find((b) => b.act === 'cabinet:office:secure')!;
    expect([fall.label, fall.danger, secure.label]).toEqual(['LET IT BRING ME DOWN', true, 'MAKE MY OFFICE SECURE']);
    TC.act('cabinet:tab:table');
    expect(TC.page('cabinet').sections.map((x) => x.heading)).not.toContain('HAWKS AND DOVES');
  }, 120000);

  it('leaves America\'s patience to its own page once America is in the war', () => {
    const g = startOpen(createGame(3, 'USA'));
    setRoused(g, true);
    g.nations.USA.align = 'allies';
    setWar(g, 'USA', 'GER');
    TC.load(saveGame(g));
    const office = TC.diplomacy();
    expect(office.roused!.over).toBe(true);
    expect(office.roused!.lines[0]).toMatch(/patience no longer counts/);
    expect(office.wind).not.toMatch(/patience|new formations/);
  }, 120000);
});
