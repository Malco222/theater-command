// How a war ends (war-ends.ts, finish.ts `ownWarOver`, domination.ts `allianceWar`): the playtest of late wars, 26 December
// 2026, finds B, C, D, I and K, and the playtest of whole campaigns of that day, find 10. "The war is decided" was told in May
// 1945 and taken back in August; a peace of his own closed nothing; a won world had no card; and in a war without alliances
// one beaten neighbour was "the Allies are beaten". Played through the 3D game's own doorway.
import { describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as Record<string, unknown>).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { signPeace } from '../src/campaign/diplomacy';
import { nothingLeftToFight, startDomination, warDecided, whyNotDomination } from '../src/campaign/domination';
import { ownWarOver } from '../src/campaign/finish';
import { capitulate, setWar } from '../src/campaign/game';
import { govMonth, govOf } from '../src/campaign/government';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { endNow, endRow, goesOn, ownWords, riseCards, worldCard, worldLine } from '../unreal/TheaterCommand/Rules/war-ends';

interface Row { k: string; t: string; tip: string; tone?: number }
interface Card { title: string; text: string; more?: string; good: boolean; facts?: { label: string; value: string }[] }
interface PageOut { title: string; headline: string; note: string; top: { label: string; act: string; ok: boolean }[]; sections: { heading: string; rows: { title: string; lines: string[] }[] }[] }
type Bridge = Record<string, (...args: unknown[]) => unknown>;
const TC = (): Bridge => (globalThis as unknown as { TC: Bridge }).TC;
const list = (): Row[] => (TC().view() as { todo: Row[] }).todo;
const page = (): PageOut => TC().page('lastact') as PageOut;
const cards = (): Card[] => (TC().endMonth() as { announce: Card[] }).announce;
const ENDS = /^(THE WAR IS DECIDED|YOUR WAR IS OVER|THE WORLD IS YOURS)/;

/** Britain's war after a month, on the chart of the whole world. */
const opened = ((): string => {
  const door = TC().starts() as { level: string; depth: string; history: string };
  TC().start({ human: 'UK', view: 'grand', seed: 1, world: true, level: door.level, depth: door.depth, history: door.history, ship: [] });
  TC().endMonth();
  return (TC().save() as { text: string }).text;
})();
const war = (): Game => loadGame(opened) as Game;
const load = (g: Game): void => { TC().load(saveGame(g)); };

describe('a war that others are about to fight is not decided', () => {
  it('waits for the notice given between two great powers, and names it where the last act is asked for', () => {
    const g = war();
    capitulate(g, 'GER', 'UK');
    for (const a of ['UK', 'FRA', 'SOV', 'USA', 'JAP', 'ITA']) for (const b of ['UK', 'FRA', 'SOV', 'USA', 'JAP', 'ITA']) if (a < b && g.nations[a].atWar.includes(b)) signPeace(g, a, b);
    expect(warDecided(g)).toMatchObject({ beaten: ['axis'], fallen: ['GER'] });
    g.flags['fin:USA:JAP'] = g.turn;
    g.flags['fin:SOV:JAP'] = g.turn;
    expect(warDecided(g)).toBeNull();
    expect(whyNotDomination(g)).toBe('The war between the alliances is not decided yet: The Soviet Union and America have given Japan notice of war. It is decided once no two great powers are at war with each other.');
  }, 60000);
});

describe('his own war over while others fight on', () => {
  const g = war();
  capitulate(g, 'GER', 'UK');
  setWar(g, 'USA', 'JAP');
  it('is read for the country that fought and has made its peace, and for no other', () => {
    expect(warDecided(g)).toBeNull();
    expect(ownWarOver(g)).toEqual({ beaten: ['GER'], still: expect.arrayContaining(['USA', 'JAP']) });
    expect(ownWarOver(g, 'SOV')).toBeNull(); // (it never fought)
    expect(ownWarOver(g, 'JAP')).toBeNull(); // (it fights)
    expect(ownWords(g, ownWarOver(g)!).how).toMatch(/^Germany is beaten, and you are at peace with every great power that stands: your war is over\. .*Japan.* fight on without you\.$/);
  });
  it('has a row, a page with the victory to take, and one card; and the page counts his war once he has taken it', () => {
    load(g);
    const row = list().find((r) => r.k === 'page:lastact')!;
    expect(row.t).toBe('YOUR WAR IS OVER: TAKE THE VICTORY');
    expect(row.t.length).toBeLessThanOrEqual(34);
    expect(page()).toMatchObject({ title: 'THE LAST ACT', headline: 'Your war is over' });
    expect(page().top.map((b) => b.act)).toEqual(['dom:peace']);
    const told = cards().filter((c) => ENDS.test(c.title) || /^VICTORY/.test(c.title));
    expect(told.filter((c) => /your war is over/.test(c.text)).length).toBe(1);
    expect(cards().some((c) => /your war is over/.test(c.text))).toBe(false);
    expect(TC().act('dom:peace')).toMatchObject({ ok: true });
    expect(TC().act('dom:peace')).toMatchObject({ ok: false });
    expect(list().some((r) => r.k === 'page:lastact')).toBe(false);
    const counted = page().sections[0];
    expect(counted.heading).toBe('YOUR VICTORY');
    expect(counted.rows[0].title).toMatch(/^You led the United Kingdom for \d+ months$/);
    expect(counted.rows[2]).toMatchObject({ title: 'One country fell to you', lines: [expect.stringMatching(/^Germany in /)] });
  }, 60000);
});

describe('where nothing is scripted', () => {
  it('one great power beaten is no war of the alliances: no row, no card, and the page says what is true', () => {
    const g = war();
    capitulate(g, 'GER', 'UK');
    for (const n of Object.values(g.nations)) for (const e of [...n.atWar]) if (n.id < e) signPeace(g, n.id, e);
    load(g);
    expect(list().find((r) => r.k === 'page:lastact')?.t).toBe('THE WAR IS DECIDED: CHOOSE ITS END');
    g.flags.noscript = 1; g.flags.hist = 5;
    expect(warDecided(g)).not.toBeNull();
    expect(endNow(g)).toBeNull();
    load(g);
    expect(list().some((r) => r.k === 'page:lastact')).toBe(false);
    expect(page().headline).toBe('No great power is at war with another');
    expect(page().note).toMatch(/^Germany is beaten, and no great power fights another today\. You can take the victory/);
    capitulate(g, 'ITA', 'UK');
    expect(endNow(g)).not.toBeNull(); // (both great powers of one alliance)
  }, 60000);
});

// (The third round of late wars, 26 December 2026: Poland fought the Soviet Union for its life, and its list said that the war was decided.)
describe('where nothing is scripted, a small country that a great power is still fighting', () => {
  it('is told of the end once its own war is over, or at once where its own side is beaten', () => {
    const g = war();
    capitulate(g, 'GER', 'UK');
    for (const n of Object.values(g.nations)) for (const e of [...n.atWar]) if (n.id < e) signPeace(g, n.id, e);
    g.human = 'TUR'; g.phase = g.order.indexOf('TUR');
    setWar(g, 'SOV', 'TUR');
    expect(endNow(g)).not.toBeNull(); // (where history has its alliances, theirs is over, and the page says which wars of his go on)
    signPeace(g, 'SOV', 'TUR');
    capitulate(g, 'ITA', 'UK');
    g.flags.noscript = 1; g.flags.hist = 5;
    expect(endRow(g)?.t).toBe('THE WAR IS DECIDED: CHOOSE ITS END');
    setWar(g, 'SOV', 'TUR');
    expect(warDecided(g)).not.toBeNull(); // (the last act can be opened all the same)
    expect(endNow(g)).toBeNull();
    expect(endRow(g)).toBeNull();
    signPeace(g, 'SOV', 'TUR');
    setWar(g, 'BUL', 'TUR');
    expect(endNow(g)).not.toBeNull(); // (a small war holds nothing back)
    g.human = 'HUN'; g.nations.HUN.align = 'axis';
    setWar(g, 'SOV', 'HUN');
    expect(endNow(g)).not.toBeNull();
  }, 60000);
});

describe('who stands and who has fallen, on the page of the end', () => {
  it('has the countries with next to nothing in one row, and says how each fallen one left the war', () => {
    const g = war();
    capitulate(g, 'GER', 'UK');
    for (const n of Object.values(g.nations)) for (const e of [...n.atWar]) if (n.id < e) signPeace(g, n.id, e);
    for (const [id, to, how] of [['ITA', 'GER', 'terms'], ['LIT', 'SOV', 'annexed']] as const) { g.nations[id].alive = false; g.nations[id].fellOn = { turn: g.turn, week: 1, to, how }; }
    load(g);
    const rows = (h: string): { title: string; lines: string[] }[] => page().sections.find((s) => s.heading === h)!.rows, stand = rows('STILL STANDING');
    expect(stand.at(-1)!.title).toMatch(/^\d+ small countries$/);
    expect(stand.at(-1)!.lines[0]).toMatch(/^Each holds less than 1% of the world, and together they hold \d+%: .*Luxembourg.* and .+\.$/);
    expect(stand.slice(0, -1).filter((r) => / 0% of the world/.test(r.lines[0]))).toEqual([]);
    const fell = Object.fromEntries(rows('FALLEN').map((r) => [r.title, r.lines[0]]));
    expect(fell.Germany).toMatch(/^Fell in .+ 1939 to the United Kingdom\.$/);
    expect(fell.Italy).toMatch(/^Left the war by treaty in .+ 1939\. Germany took over what was left of it\.$/);
    expect(fell.Lithuania).toMatch(/^Annexed by the Soviet Union in .+ 1939\.$/);
  }, 60000);
});

describe('the race for the world, and the world won', () => {
  const g = war();
  capitulate(g, 'GER', 'UK');
  for (const n of Object.values(g.nations)) for (const e of [...n.atWar]) if (n.id < e) signPeace(g, n.id, e);
  startDomination(g, 'UK');
  it('tells once of a rival past a half and once past two thirds, and keeps a row while it leads', () => {
    const run = structuredClone(g), all = run.regions.reduce((n, r) => n + r.vp, 0);
    const give = (share: number): void => { let held = run.regions.filter((r) => r.ctrl === 'SOV').reduce((n, r) => n + r.vp, 0); for (const r of run.regions) if (held < share * all && r.ctrl !== 'SOV' && r.ctrl !== 'UK') { held += r.vp; r.ctrl = 'SOV'; } };
    expect(riseCards(run, 'UK', run.turn)).toEqual([]);
    expect(endRow(run)).toBeNull();
    give(0.52);
    expect(riseCards(run, 'UK', run.turn).map((c) => [c.title, c.good])).toEqual([['THE SOVIET UNION HOLDS HALF THE WORLD', false]]);
    expect(riseCards(run, 'UK', run.turn)).toEqual([]);
    expect(endRow(run)!.t).toMatch(/^5\d% OF THE WORLD IS SOVIET$/);
    give(0.7);
    expect(riseCards(run, 'UK', run.turn).map((c) => c.title)).toEqual(['THE SOVIET UNION HOLDS TWO THIRDS OF THE WORLD']);
  });
  it('has a card for him who has won it, a row that stands, and a last line for him who has not', () => {
    expect(worldCard(g, 'UK')).toBeNull();
    expect(goesOn(g)).toBe('The world goes on without you.');
    const all = g.regions.reduce((n, r) => n + r.vp, 0);
    let held = 0;
    for (const r of g.regions) if (held < 0.8 * all && !r.cap) { held += r.vp; r.ctrl = 'UK'; }
    for (const id of ['ITA', 'FRA', 'SOV', 'USA', 'JAP']) if (g.nations[id].alive) capitulate(g, id, 'UK');
    expect(g.flags['dom:won']).toBe(g.turn);
    expect(goesOn(g)).toBe('The United Kingdom has won the world.');
    expect(worldLine(g)).toBe('The world is yours: no great power is left to fight you.'); // (beside the result of the battle that won it)
    load(g);
    expect(list()[0]).toMatchObject({ t: 'THE WORLD IS YOURS', k: 'page:lastact' });
    const out = cards();
    const won = out.find((c) => c.title === 'THE WORLD IS YOURS')!;
    expect(won.text).toMatch(/^No great power is left to fight you\. You hold \d+% of the world, and the last .+ laid down .+ arms\. Every capital on the map answers to London, one month after the alliances were dissolved\.$/);
    expect(won.facts!.map((f) => f.label)).toEqual(['The last war', 'Countries you brought down', 'Your army today']);
    expect(cards().some((c) => c.title === 'THE WORLD IS YOURS')).toBe(false);
  }, 60000);
});

describe('once nothing is left to fight for', () => {
  const g = war();
  capitulate(g, 'GER', 'UK');
  for (const n of Object.values(g.nations)) n.atWar = [];

  it('the cabinet sets no directive, takes back the one it set, and no next aim is laid; a war of his own brings both back', () => {
    expect(nothingLeftToFight(g, 'UK')).toBe(true);
    const st = govOf(g, 'UK')!;
    st.dir = undefined; st.next = 0;
    govMonth(g, 'UK');
    expect(st.dir).toBeUndefined();
    st.dir = { id: g.turn, nat: 'UK', kind: 'raise', from: 'UK', target: 9999, title: 'Build up the army', text: 'Build up the army.', due: g.turn + 6, capital: 5, money: 0 } as unknown as typeof st.dir;
    govMonth(g, 'UK');
    expect(st.dir).toBeUndefined();
    expect(g.headlines[g.headlines.length - 1].text).toBe('The directive is withdrawn: Build up the army. The war is decided, and the war cabinet will think again.');
    // At war with anybody at all, or in the last act, he is asked again.
    const h = loadGame(saveGame(g))!; setWar(h, 'UK', 'ESP');
    expect(nothingLeftToFight(h, 'UK')).toBe(false);
    const d = loadGame(saveGame(g))!; startDomination(d, 'UK');
    expect(nothingLeftToFight(d, 'UK')).toBe(false);
    // And in a war still fought nothing changes.
    expect(nothingLeftToFight(war(), 'UK')).toBe(false);
  }, 60000);

  it('the list is left with the choice itself, and no next aim beside it', () => {
    load(g);
    TC().act('nextaimrule:on');
    const rows = list();
    expect(rows.some((r) => r.t === 'THE WAR IS DECIDED: CHOOSE ITS END')).toBe(true);
    expect(rows.filter((r) => /^NEXT AIM|DIRECTIVE/.test(r.t))).toEqual([]);
  }, 60000);
});

// (The second night of that playtest: a Japan that had given up Tokyo and bought its peace in January 1944 read "TAKE THE
// VICTORY AND KEEP THE PEACE" and "The war is won" when Germany fell.)
describe('the close of a war goes by what it was for his own country', () => {
  const closed = (human: string, align?: Game['nations'][string]['align']): Game => {
    const g = war();
    capitulate(g, 'GER', 'UK');
    if (align) g.nations[human].align = align;
    g.human = human;
    return g;
  };
  const read = (g: Game): { page: PageOut; keep: { label: string; tip: string } } => { load(g); const p = page(); return { page: p, keep: p.top.find((b) => b.act === 'dom:peace') as unknown as { label: string; tip: string } }; };

  it('his side won: the victory is his to take, as before', () => {
    const { page: p, keep } = read(closed('UK'));
    expect(keep.label).toBe('TAKE THE VICTORY AND KEEP THE PEACE');
    expect(p.note).toMatch(/^The war between the alliances is decided\. You can take the victory and leave the world as it is, or choose World Domination/);
    expect(TC().act('dom:peace')).toMatchObject({ ok: true });
    expect(page().headline).toBe('The victory is yours');
    expect(page().note).toMatch(/^The war between the alliances is decided\. You have taken the victory; the last act stays open to you\. World Domination: every alliance is dissolved, /);
  }, 60000);

  it('his side lost and he still stands: no word of a victory, on the page, its button, its answer or the count of his war', () => {
    const { page: p, keep } = read(closed('JAP', 'axis'));
    expect(keep.label).toBe('KEEP THE PEACE');
    expect(keep.tip).toMatch(/^Your side has lost the war, but your country still stands\. The world stays as it is/);
    expect(p.note).toMatch(/^The war between the alliances is decided\. Your side has lost, but your country still stands\. You can keep the peace and leave the world as it is, or choose World Domination/);
    const said = TC().act('dom:peace') as { ok: boolean; note: string };
    expect(said.ok).toBe(true);
    expect(said.note).toMatch(/^You keep the peace, and the world stays as it is\. Your side lost the war, and your country has outlived it\./);
    const after = page();
    expect(after.note).toContain('You have kept the peace; the last act stays open to you.');
    expect(after.sections.some((x) => x.heading === 'YOUR WAR, COUNTED')).toBe(true);
    expect(JSON.stringify([p, after])).not.toMatch(/victory/i);
  }, 60000);

  it('decided between others: he keeps the peace, and won nothing', () => {
    const { page: p, keep } = read(closed('SWE'));
    expect([keep.label, keep.tip.split('.')[0]]).toEqual(['KEEP THE PEACE', 'The great war is over, and your country has come through it']);
    expect(p.note).not.toMatch(/victory/i);
  }, 60000);
});
