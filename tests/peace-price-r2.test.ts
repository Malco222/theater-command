// Peace at a price (release 2, src/campaign/cedepeace.ts with parley.ts; built 25 December 2026, on as shipped by the
// owner's pick of that day). From the Pacific playtest of 24 December 2026: PEACE TALKS had no door for the side that was losing (J60),
// each dominion of Britain's wanted eight points of its own home ground lost before it would talk (J38), and a truce
// was broken at one press with no price named (A62). Read here on that playtest's own war: Japan's, June 1944, with
// Manchuria falling to the Soviet Union, sixteen enemies and Britain's dominions among them
// (Tools/pacific_run/saves/jap-1944-06-manchuria-falling.json.gz, the switch on in it, as the
// Mac's picture steps load it). Checked: with the switch off nothing of it is said, read or written; what an enemy
// asks and how that follows its strength; what is given and what never is; the peace once paid, and the months after it;
// when no price is named; the dominions with Britain; a truce broken; the page's second button and the act; the words;
// and the switch's rows in the 3D game.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { atWar, computeSupply, createGame, declareWar, homeLost, relocate } from '../src/campaign/game';
import { CEDE, cedeSet, setCede } from '../src/campaign/cedepeace';
import { CLASSES } from '../src/campaign/navy';
import { PARLEY, cededBy, cededNotLost, parleyAccept, parleyAsk, parleyCard, parleyFoes, parleyGround, parleyMonth, parleyPay, parleySea, parleySigns, parleyView, parleyWarLine, setParley, truceBars, truceEnding, truceLeft, truceMonth, truceRanOut } from '../src/campaign/parley';
import { peaceGuardShort, takenIsle } from '../src/campaign/heldisles';
import { couldPounce } from '../src/campaign/opening';
import { PACIFIC, pacificOpening } from '../src/campaign/pacific';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, endHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game, Region } from '../src/campaign/types';

interface Button { label: string; act: string; ok: boolean; tip: string; danger?: boolean }
interface Row { nat: string; title: string; lines: string[]; tones?: string[]; buttons: Button[] }
interface Page { headline: string; note: string; sections: { heading: string; rows: Row[] }[] }
interface View { cede: boolean; pages: { id: string }[] }
const TC = (globalThis as unknown as { TC: {
  load(text: string): unknown; save(): { text: string }; view(): View; page(id: string): Page; act(a: string): { ok: boolean; note: string; view: View }; warPlan(on: string): { lines: string[] };
} }).TC;

const DOMINIONS = ['CAN', 'AUS', 'NZL', 'SAF'];
const at = (p: string): string => String(readFileSync(new URL(p, import.meta.url), 'utf8'));
const DIR = '../unreal/TheaterCommand/Tools/pacific_run/';
let june = '';
beforeAll(() => { const g = loadGame(gunzipSync(readFileSync(new URL(`${DIR}saves/jap-1944-06-manchuria-falling.json.gz`, import.meta.url))).toString())!; setCede(g, false); june = saveGame(g); });
/** Japan's war as it was played to June 1944, with the switch on or off. */
function war(on = true): Game { const g = loadGame(june)!; setCede(g, on); return g; }
const text = (on = true): string => saveGame(war(on));
function month(g: Game): void {
  endHuman(g);
  for (let k = 0; !humanUp(g) && k < 900; k++) stepAI(g);
  beginHuman(g);
}
const owned = (g: Game, nat: string): Set<string> => new Set(g.regions.filter((r) => r.owner === nat).map((r) => r.name));
const worthOf = (rs: Region[]): number => rs.reduce((t, r) => t + (r.vp || 0), 0);
/** The places the button's own words name after one of its three openings. */
const named = (tip: string, opening: string): string[] => { const m = tip.match(new RegExp(`${opening}: ([^.]*)\\.`)); return m ? m[1].split(/, | and /) : []; };
const ships = (g: Game, nat: string): number => g.fleets.filter((f) => f.nat === nat).reduce((t, f) => t + CLASSES.reduce((k, c) => k + f.ships[c], 0), 0);
const plainWords = (s: string): void => { expect(s, s).not.toMatch(/\bVP\b|victory point|parley|cede|\bflag|\b(USA|JAP|CHN|MAN|SOV|CAN|AUS|NZL|SAF)\b|undefined|NaN|\{|\}|—/); };

describe('the switch', () => {
  it('off, nothing of it is said, read or written, and the talks are what they were', () => {
    const g = war(false), plain = loadGame(june)!;
    expect(cedeSet(g)).toBe(false);
    expect(saveGame(g)).toBe(saveGame(plain));
    const v = parleyView(g)!;
    for (const c of v.cards) { expect(c.cede, c.nat).toBeUndefined(); expect(c.with, c.nat).toBeUndefined(); }
    // Each dominion has its own talks, as before the rule.
    for (const d of DOMINIONS) expect(v.cards.map((c) => c.nat)).toContain(d);
    expect(parleyPay(g, 'SOV')).toMatchObject({ ok: false });
    expect(atWar(g, 'JAP', 'SOV')).toBe(true);
    expect(saveGame(g)).toBe(saveGame(plain));
  });

  it('switched on and off again it leaves the war to the byte, a truce broken forgotten with it', () => {
    const g = war();
    g.flags['parley:broke:JAP'] = g.turn;
    setCede(g, false);
    expect(saveGame(g)).toBe(saveGame(loadGame(june)!));
  });

  it('reads nothing with Peace by asking off', () => {
    const g = war();
    setParley(g, false);
    expect(parleyView(g)).toBeNull();
    expect(parleyPay(g, 'SOV').ok).toBe(false);
  });

  it('reading it writes nothing', () => {
    const g = war(), before = saveGame(g);
    parleyView(g); for (const y of parleyFoes(g)) parleyCard(g, y);
    expect(saveGame(g)).toBe(before);
  });
});

describe('the price', () => {
  it('is named by an enemy that will not sign as things stand: the Soviet Union, with Manchuria falling', () => {
    const g = war(), c = parleyCard(g, 'SOV')!;
    expect(c.signs).toBe(false);
    // (Since the playtest of 25 December 2026 it asks for what it can reach: with no troopships, Korea by land and not Taihoku across the sea.)
    expect(c.cede!.line).toBe('It would sign today at a price: you give up Seoul, Pusan, Pyongyang and 2 more; it keeps Dairen, Karafuto, Chongjin and 3 more, which it holds.');
    expect(c.lines).toContain(c.cede!.line);
    const tip = c.cede!.deal!.tip, gives = named(tip, 'You give up'), keeps = named(tip, 'It keeps what it holds of yours');
    // What it keeps is what it holds; what it asks beside is Japan's own, held by Japan, over the sea, and not the capital.
    for (const n of keeps) expect(g.byName[n]?.ctrl, n).toBe('SOV');
    for (const n of gives) { expect(g.byName[n].owner, n).toBe('JAP'); expect(g.byName[n].ctrl, n).toBe('JAP'); expect(g.byName[n].overseas, n).toBe(true); }
    expect(tip).toContain('A truce of 24 months follows.');
    expect(tip).toContain('it cannot be taken back');
  });

  it('follows its strength: a weaker front asks less, down to nothing beyond what it holds, and never less for a stronger one', () => {
    // China: no fleet and few factories, so that its price is its front's. (Given troopships for this reading: with none
    // it asks for nothing across the sea, whatever its front, which the playtest's own cases below read.)
    const asks = (str: number): number => {
      const g = war();
      g.nations.CHN.sealift = 3;
      for (const c of g.corps) if (c.nat === 'CHN' && !c.dead) c.divs *= str;
      const p = parleyCard(g, 'CHN')!.cede!.deal!;
      return worthOf(named(p.tip, 'You give up').map((n) => g.byName[n]));
    };
    const all = [0.5, 1, 1.6].map(asks);
    expect(all[0]).toBe(0);
    expect(all[1]).toBeGreaterThan(0);
    expect(all[2]).toBeGreaterThan(all[1]);
    // The Soviet Union builds nearly four times what Japan does: that is its price even with its front in ruins.
    const g = war(), was = worthOf(named(parleyCard(g, 'SOV')!.cede!.deal!.tip, 'You give up').map((n) => g.byName[n]));
    for (const c of g.corps) if (c.nat === 'SOV' && !c.dead) c.str *= 0.2;
    expect(worthOf(named(parleyCard(g, 'SOV')!.cede!.deal!.tip, 'You give up').map((n) => g.byName[n]))).toBe(was);
  });

  it('asks more where the player began the war, and nothing where the enemy is too weak to ask', () => {
    // Japan declared war on America; had America declared it, the price would be less.
    const g = war(), h = war();
    const given = (x: Game): number => worthOf(named(parleyCard(x, 'USA')!.cede!.deal!.tip, 'You give up').map((n) => x.byName[n]));
    expect(h.flags['war:JAP:USA']).toBeDefined();
    h.flags['war:USA:JAP'] = h.flags['war:JAP:USA'];
    delete h.flags['war:JAP:USA'];
    expect(given(g) - given(h)).toBeGreaterThanOrEqual(CEDE.began - 1);
    // The Netherlands, freed and with hardly an army: its own ground back, and not a place of Japan's.
    const dutch = parleyCard(g, 'NED')!.cede!;
    expect(dutch.line).toMatch(/^It would sign today at a price: you hand back Batavia, Palembang, [^;]*\.$/);
    // Belgium, at war with Japan and nowhere near it: a peace for no ground.
    expect(parleyCard(g, 'BEL')!.cede!.line).toBe(CEDE.says.lineNone);
    expect(parleyAsk(g, 'BEL').ok).toBe(false);
    expect(parleyPay(g, 'BEL').ok).toBe(true);
    expect(atWar(g, 'JAP', 'BEL')).toBe(false);
  });

  it('never asks for the capital, nor for ground on the capital\'s own shore', () => {
    const g = war(), seat = g.nations.JAP.capital;
    // Every fleet of Japan's gone: Britain and America are as strong against it as they can be.
    for (const f of g.fleets) if (f.nat === 'JAP') for (const k of CLASSES) f.ships[k] = 0;
    for (const y of ['UK', 'USA', 'SOV', 'CHN']) {
      const d = parleyCard(g, y)?.cede?.deal;
      if (!d) continue;
      for (const id of d.gone.filter((i) => g.regions[i].owner === 'JAP')) {
        expect(id, y).not.toBe(seat);
        expect(g.regions[id].nb.some((j) => j === seat), `${y} ${g.regions[id].name}`).toBe(false);
        expect(['Osaka', 'Nagoya', 'Yokohama', 'Kyoto', 'Hiroshima'], y).not.toContain(g.regions[id].name);
      }
    }
  });

  it('is not named in the first six months of a war, nor by one that can finish it', () => {
    const g = war();
    g.flags['war:SOV:JAP'] = g.turn - CEDE.young + 1;
    expect(parleyCard(g, 'SOV')!.cede).toEqual({ line: 'It names no price yet: this war is young, and it wants to see how it goes until July 1944.', deal: null });
    expect(parleyPay(g, 'SOV')).toEqual({ ok: false, said: parleyCard(g, 'SOV')!.cede!.line });
    g.flags['war:SOV:JAP'] = g.turn - CEDE.young;
    expect(parleyCard(g, 'SOV')!.cede!.deal).not.toBeNull();
    // Japan's will nearly spent.
    const h = war();
    h.nations.JAP.resilience = 0.24;
    expect(homeLost(h, 'JAP')).toBe(0);
    expect(parleyCard(h, 'USA')!.cede).toEqual({ line: CEDE.says.noWill, deal: null });
    // Tokyo taken.
    const t = war();
    t.regions[t.nations.JAP.capital].ctrl = 'USA';
    expect(parleyCard(t, 'USA')!.cede).toEqual({ line: CEDE.says.noSeat, deal: null });
    expect(parleyPay(t, 'USA').ok).toBe(false);
    expect(atWar(t, 'JAP', 'USA')).toBe(true);
  });

  it('is not named where the enemy signs as things stand', () => {
    const g = war();
    // China beaten by all three readings, six months running.
    for (const c of g.corps) if (c.nat === 'CHN' && !c.dead) c.str = 0.05;
    g.flags['parley:base:JAP:CHN'] = -40;
    g.flags['parley:n:JAP:CHN'] = PARLEY.months;
    expect(parleySigns(g, 'CHN')).toBe(true);
    expect(parleyCard(g, 'CHN')!.cede).toBeUndefined();
    expect(parleyPay(g, 'CHN')).toEqual({ ok: false, said: 'China names no price today.' });
  });
});

describe('the peace, once paid', () => {
  it('ends that war and its clients\' the same day, for exactly the ground named, and no other war', () => {
    const g = war(), c = parleyCard(g, 'SOV')!, tip = c.cede!.deal!.tip;
    const gives = named(tip, 'You give up'), was = owned(g, 'JAP'), manchu = owned(g, 'MAN'), others = g.nations.JAP.atWar.filter((e) => !['SOV', 'MGL'].includes(e));
    const heldBySov = g.regions.filter((r) => r.ctrl === 'SOV' && ['JAP', 'MAN'].includes(r.owner)).map((r) => r.name);
    const r = parleyPay(g, 'SOV');
    expect(r.ok).toBe(true);
    expect(r.said).toMatch(/^Japan buys peace from the Soviet Union: it gives up /);
    plainWords(r.said);
    expect(g.nations.JAP.atWar.sort()).toEqual(others.sort());
    expect(atWar(g, 'MAN', 'SOV')).toBe(false);
    expect(atWar(g, 'JAP', 'MGL')).toBe(false);
    for (const n of gives) { expect(g.byName[n].owner, n).toBe('SOV'); expect(g.byName[n].ctrl, n).toBe('SOV'); }
    // Ground Japan is the poorer by: what was named, and what the Soviet Union already held.
    const gone = [...was].filter((n) => !owned(g, 'JAP').has(n));
    expect(gone.sort()).toEqual([...new Set([...gives, ...heldBySov.filter((n) => was.has(n))])].sort());
    for (const n of manchu) if (!heldBySov.includes(n)) expect(g.byName[n].owner, n).toBe('MAN');
    // Nobody of either stands on the other's ground.
    for (const x of g.regions) for (const u of x.units) {
      if (x.ctrl === 'SOV') expect(['JAP', 'MAN'], `${x.name} ${u.nat}`).not.toContain(u.nat);
      if (x.ctrl === 'JAP' || x.ctrl === 'MAN') expect(['SOV', 'MGL'], `${x.name} ${u.nat}`).not.toContain(u.nat);
    }
    expect(truceLeft(g, 'JAP', 'SOV')).toBe(PARLEY.truce);
    expect(truceBars(g, 'SOV', 'JAP')).toBe(true);
  });

  it('its aircraft fly home the same day, to the nearest fields with room, with none lost on the way', () => {
    const g = war();
    const at = g.airFleets.filter((f) => f.nat === 'JAP' && g.regions[f.base]?.name === 'Seoul').map((f) => ({ f, planes: f.ftr + f.bmr })), all = g.airFleets.length;
    expect(at.map((x) => x.f.name)).toEqual(['9th Air Brigade', '11th Air Brigade']);
    expect(parleyPay(g, 'SOV').ok).toBe(true);
    for (const { f, planes } of at) { expect([f.name, g.regions[f.base].ctrl, g.regions[f.base].name, f.ftr + f.bmr]).toEqual([f.name, 'JAP', 'Fukuoka', planes]); expect(f.moved).toBe(g.turn); }
    for (const f of g.airFleets) if (f.nat === 'JAP' && f.ship === undefined) expect(g.regions[f.base].ctrl, f.name).not.toBe('SOV');
    expect(g.airFleets).toHaveLength(all);
  });

  it('is kept in the save, and the months after it run: fleets and aircraft leave the ground given up, and no ship is lost by it', () => {
    let g = war();
    expect(parleyPay(g, 'SOV').ok).toBe(true);
    const text1 = saveGame(g);
    g = loadGame(text1)!;
    expect(saveGame(g)).toBe(text1);
    const given = ['Seoul', 'Pusan', 'Pyongyang', 'Kwangju', 'Kangnung'].map((n) => g.byName[n].id), before = ships(g, 'JAP');
    month(g); month(g);
    expect(g.byName.Seoul.owner).toBe('SOV');
    expect(atWar(g, 'JAP', 'SOV')).toBe(false);
    for (const f of g.fleets) if (f.nat === 'JAP') expect(given, f.port).not.toContain(f.base);
    for (const f of g.airFleets) if (f.nat === 'JAP') expect(given).not.toContain(f.base);
    for (const c of g.corps) if (['JAP', 'MAN'].includes(c.nat) && !c.dead) expect(given).not.toContain(c.reg);
    expect(ships(g, 'JAP')).toBeGreaterThan(before * 0.8);
  }, 600000);

  it('hands back what the player holds of its ground, and leaves alone what others hold', () => {
    const g = war();
    const mine = g.regions.filter((r) => r.owner === 'USA' && r.ctrl === 'JAP').map((r) => r.name);
    const allied_ = g.regions.filter((r) => r.owner === 'JAP' && ['UK', 'AUS', 'SOV', 'CHN'].includes(r.ctrl)).map((r) => [r.name, r.ctrl] as const);
    expect(mine).toContain('Manila');
    expect(allied_.length).toBeGreaterThan(0);
    const said = parleyPay(g, 'USA').said;
    expect(said).toMatch(/^Japan buys peace from America: it gives up .* and hands back Manila, /);
    for (const n of mine) { expect(g.byName[n].owner, n).toBe('USA'); expect(['USA', 'PHL'], n).toContain(g.byName[n].ctrl); }
    for (const [n, by] of allied_) { expect(g.byName[n].ctrl, n).toBe(by); expect(g.byName[n].owner, n).toBe('JAP'); }
    expect(atWar(g, 'JAP', 'UK')).toBe(true);
  });
});

describe('Britain\'s dominions', () => {
  it('have no talks of their own while Britain fights the same enemy: they are counted with it and sign when it does', () => {
    const g = war(), off = war(false), foes = parleyFoes(g);
    for (const d of DOMINIONS) { expect(foes, d).not.toContain(d); expect(parleyCard(g, d)).toBeNull(); expect(parleyAsk(g, d).ok, d).toBe(false); }
    const c = parleyCard(g, 'UK')!;
    expect(c.with).toBe('Canada, Australia, South Africa and New Zealand sign when Britain does.');
    // Canada's ships are Britain's, in the count.
    expect(parleySea(g, 'JAP', 'UK').his).toBeCloseTo(parleySea(off, 'JAP', 'UK').his + DOMINIONS.reduce((t, d) => t + parleySea(off, 'JAP', d).his, 0), 6);
    expect(c.cede!.deal!.tip).toContain('Canada, Australia, South Africa and New Zealand sign with it.');
    const at0 = g.headlines.length;
    expect(parleyPay(g, 'UK').ok).toBe(true);
    for (const n of ['UK', ...DOMINIONS]) { expect(atWar(g, 'JAP', n), n).toBe(false); expect(truceBars(g, n, 'JAP'), n).toBe(true); }
    expect(g.headlines.slice(at0).map((h) => h.text)).toContain('Canada, Australia, South Africa and New Zealand are at peace with Japan too: Britain has made its peace.');
    // Two months on they are still at peace: no dominion goes back to war beside nobody.
    month(g);
    for (const n of ['UK', ...DOMINIONS]) expect(atWar(g, 'JAP', n), n).toBe(false);
  }, 600000);

  it('talk for themselves once Britain is at peace with that enemy or gone', () => {
    const g = war();
    g.nations.UK.atWar = g.nations.UK.atWar.filter((e) => e !== 'JAP');
    g.nations.JAP.atWar = g.nations.JAP.atWar.filter((e) => e !== 'UK');
    expect(parleyFoes(g)).toContain('AUS');
    expect(parleyCard(g, 'AUS')).not.toBeNull();
    const h = war();
    h.nations.UK.alive = false;
    expect(parleyFoes(h)).toContain('CAN');
  });

  it('sign with a player\'s Britain too, and a dominion in the player\'s own hands makes its own peace', () => {
    const start = (nat: string): Game => {
      const g = startOpen(createGame(17, nat));
      for (let k = 0; !humanUp(g) && k < 900; k++) stepAI(g);
      setParley(g, true); setCede(g, true); beginHuman(g);
      declareWar(g, 'JAP', 'UK');
      for (const d of DOMINIONS) if (!atWar(g, 'JAP', d)) declareWar(g, 'JAP', d);
      g.turn += CEDE.young;
      return g;
    };
    const uk = start('UK');
    expect(parleyFoes(uk)).toContain('JAP');
    expect(parleyPay(uk, 'JAP').ok).toBe(true);
    for (const n of ['UK', ...DOMINIONS]) expect(atWar(uk, 'JAP', n), n).toBe(false);
    // (Australia alone has little to give but its own shore, which nobody asks for: with Batavia its own, it has.)
    const aus = start('AUS');
    expect(parleyCard(aus, 'JAP')!.with).toBeUndefined();
    expect(parleyPay(aus, 'JAP')).toEqual({ ok: false, said: CEDE.says.noGround });
    aus.byName.Batavia.owner = 'AUS'; aus.byName.Batavia.ctrl = 'AUS';
    expect(parleyPay(aus, 'JAP').ok).toBe(true);
    expect(aus.byName.Batavia.owner).toBe('JAP');
    expect(atWar(aus, 'JAP', 'AUS')).toBe(false);
    expect(atWar(aus, 'JAP', 'UK')).toBe(true);
    expect(atWar(aus, 'JAP', 'CAN')).toBe(true);
  }, 600000);
});

describe('a truce broken', () => {
  it('is said before the war is declared, and for a year no enemy signs: offers go, prices go, and what was counted waits', () => {
    const g = war();
    expect(parleyPay(g, 'SOV').ok).toBe(true);
    expect(parleyWarLine(g, 'JAP', 'SOV')).toMatch(/Declaring war ends it\. And no enemy signs a peace with you for 12 months after it\.$/);
    // China has offered peace.
    for (const c of g.corps) if (c.nat === 'CHN' && !c.dead) c.str = 0.05;
    g.flags['parley:base:JAP:CHN'] = -40; g.flags['parley:n:JAP:CHN'] = PARLEY.months; g.flags['parley:offer:JAP:CHN'] = g.turn;
    expect(parleyCard(g, 'CHN')!.offer).toBe(true);
    const from = g.headlines.length;
    declareWar(g, 'JAP', 'SOV');
    expect(g.flags['parley:broke:JAP']).toBe(g.turn);
    expect(g.headlines.slice(from).map((h) => h.text)).toContain('China withdraws its offer of peace: you broke a truce.');
    const c = parleyCard(g, 'CHN')!;
    expect(c).toMatchObject({ signs: false, offer: false });
    expect(c.then).toBe('China signs nothing with you before June 1945: you broke a truce.');
    expect(parleyAsk(g, 'CHN')).toEqual({ ok: false, said: 'China will not sign: you broke a truce, and nobody signs a peace with you before June 1945.' });
    expect(parleyAccept(g, 'CHN').ok).toBe(false);
    expect(parleyPay(g, 'USA')).toEqual({ ok: false, said: 'It names no price: you broke a truce, and nobody signs with you before June 1945.' });
    // The count runs on, and no offer is made while the year lasts.
    g.turn++; parleyMonth(g);
    expect(g.flags['parley:n:JAP:CHN']).toBe(PARLEY.months + 1);
    expect(g.flags['parley:offer:JAP:CHN']).toBeUndefined();
    // A year on it is over, and struck from the books.
    g.turn += CEDE.broke - 1; parleyMonth(g);
    expect(g.flags['parley:broke:JAP']).toBeUndefined();
    expect(g.flags['parley:offer:JAP:CHN']).toBe(g.turn);
    expect(parleyAccept(g, 'CHN').ok).toBe(true);
  });

  it('costs nothing with the switch off', () => {
    const g = war();
    expect(parleyPay(g, 'SOV').ok).toBe(true);
    setCede(g, false);
    expect(parleyWarLine(g, 'JAP', 'SOV')).toMatch(/Declaring war ends it\.$/);
    declareWar(g, 'JAP', 'SOV');
    expect(Object.keys(g.flags).filter((k) => k.startsWith('parley:broke'))).toEqual([]);
  });
});

// The playtest of 25 December 2026 (Japan from June 1944 by hand, four wars of 28 months with the rule on): an army the
// treaty sent home stood ringed and laid down its arms; ground given away stood empty a year on, so that a truce broken
// took it back for nothing; a truce ran out with no word beforehand and the news of the war that followed was false;
// and the list warned of a war the truce barred.
describe('what the playtest of 25 December 2026 found', () => {
  const divisions = (g: Game, nat: string): number => Math.round(g.corps.filter((c) => c.nat === nat && !c.dead).reduce((t, c) => t + c.divs * c.str, 0) * 100);
  const unfed = (g: Game, nat: string): string[] => { computeSupply(g); return g.corps.filter((c) => c.nat === nat && !c.dead && c.kind !== 'fort' && !g.supply[nat]?.[c.reg]).map((c) => `${c.name} at ${g.regions[c.reg].name}`); };
  const posts = (g: Game): { c: Game['corps'][number]; r: Region }[] => Object.keys(g.flags).filter((k) => k.startsWith('cede:post:')).map((k) => ({ c: g.corps.find((u) => u.id === Number(k.slice(10)))!, r: g.regions[g.flags[k] - 1] }));

  it('an enemy asks across the sea for no more places than it has troopships to hold them with', () => {
    // The Soviet Union has none: Korea, which its army can walk into, and nothing over the water.
    const g = war(), tip = parleyCard(g, 'SOV')!.cede!.deal!.tip;
    expect(g.nations.SOV.sealift).toBe(0);
    expect(named(tip, 'You give up').sort()).toEqual(['Kangnung', 'Kwangju', 'Pusan', 'Pyongyang', 'Seoul']);
    // With two loads of its own it asks as it did: Taihoku, and less of Korea.
    g.nations.SOV.sealift = 2;
    expect(parleyCard(g, 'SOV')!.cede!.line).toBe('It would sign today at a price: you give up Seoul, Taihoku and Pyongyang; it keeps Dairen, Karafuto, Chongjin and 3 more, which it holds.');
    // China has none either: its own ground back, and not an island of Japan's. With one load, one landing's worth.
    const h = war();
    expect(h.nations.CHN.sealift).toBe(0);
    expect(parleyCard(h, 'CHN')!.cede!.line).toBe('It would sign today at a price: you hand back Nanking, Shanghai, Canton and 22 more.');
    h.nations.CHN.sealift = 1;
    expect(named(parleyCard(h, 'CHN')!.cede!.deal!.tip, 'You give up')).toEqual(['Taihoku']);
    // Whether he has enough left to give at all is still asked of everything he owns: no price turns into "too little left".
    for (const y of ['SOV', 'CHN', 'UK', 'USA']) expect(parleyCard(war(), y)!.cede!.deal, y).not.toBeNull();
  });

  it('no army is left ringed by the treaties: paid one after another, every corps of his is fed and none is lost', () => {
    const g = war(), before = divisions(g, 'JAP'), corps = g.corps.filter((c) => c.nat === 'JAP' && !c.dead).length;
    expect(unfed(g, 'JAP')).toEqual([]);
    expect(parleyPay(g, 'SOV').ok).toBe(true);
    expect(unfed(g, 'JAP')).toEqual([]);
    expect(parleyPay(g, 'UK').ok).toBe(true);
    expect(unfed(g, 'JAP')).toEqual([]);
    expect([divisions(g, 'JAP'), g.corps.filter((c) => c.nat === 'JAP' && !c.dead).length]).toEqual([before, corps]);
    // Kangnung, of no worth and shut in by the ground given, went with it: nobody of Japan's stands there.
    expect(g.byName.Kangnung.owner).not.toBe('JAP');
    expect(g.byName.Kangnung.units.filter((c) => c.nat === 'JAP')).toEqual([]);
  });

  it('a corps the peace would leave cut off comes home the same day, with nothing lost, and the news says so', () => {
    // A place the price cannot name (Manchukuo's, for this reading), fed through Seoul and ringed once Korea is given.
    const g = war(), k = g.byName.Kangnung;
    k.owner = 'MAN';
    const c = g.corps.find((u) => u.nat === 'JAP' && !u.dead && u.reg === g.byName.Seoul.id && u.kind !== 'fort' && u.garr === undefined)!;
    relocate(g, c, k);
    computeSupply(g);
    expect(g.supply.JAP[k.id]).toBeTruthy();
    const before = divisions(g, 'JAP'), from = g.headlines.length;
    expect(parleyPay(g, 'SOV').ok).toBe(true);
    const home = g.regions[c.reg];
    expect([c.dead ?? false, home.owner, home.ctrl, c.ap]).toEqual([false, 'JAP', 'JAP', 0]);
    expect(unfed(g, 'JAP')).toEqual([]);
    expect(divisions(g, 'JAP')).toBe(before);
    const said = g.headlines.slice(from).map((h) => h.text);
    expect(said).toContain('The peace leaves the Japanese corps at Kangnung cut off: by its terms it comes home, with nothing lost.');
    said.forEach(plainWords);
    // With nobody cut off nothing of it is said.
    const h = war(), at = h.headlines.length;
    parleyPay(h, 'SOV');
    expect(h.headlines.slice(at).some((x) => /cut off/.test(x.text))).toBe(false);
  });

  it('ground got by a peace is guarded the day it is signed, and stays guarded through a truce broken', () => {
    const g = war();
    expect(parleyPay(g, 'SOV').ok).toBe(true);
    expect(parleyPay(g, 'UK').ok).toBe(true);
    const got = posts(g);
    // Britain has the ships: each island and harbour it got across the sea has a corps of its own on it, standing fast.
    expect(got.map((p) => p.r.name).sort()).toEqual(['Formosa', 'Iwo Jima', 'Okinawa', 'Saipan', 'Singapore', 'Taihoku', 'Truk']);
    for (const { c, r } of got) {
      expect([c.nat, r.ctrl, c.reg, c.hold, c.dead ?? false], r.name).toEqual(['UK', 'UK', r.id, true, false]);
      expect(cededBy(g, r), r.name).toBe('JAP');
      expect(takenIsle(g, 'UK', r), r.name).toBe(true);
    }
    // What the strongest landing Japan could send would need is there, or nearly (Formosa: one corps is all that came).
    for (const { r } of got) expect(peaceGuardShort(g, 'UK', r), r.name).toBeLessThan(0.5);
    expect(peaceGuardShort(g, 'UK', g.byName.Okinawa)).toBe(0);
    // The Soviet Union has no ships and Korea is no island: its army stands next door, and nothing is posted there.
    expect(got.some((p) => p.r.ctrl === 'SOV')).toBe(false);
    // He breaks the truce: the guard is where it was, and the island is one its holder keeps (islekeep.ts reads it so).
    const b = loadGame(saveGame(g))!;
    declareWar(b, 'JAP', 'UK');
    expect(atWar(b, 'JAP', 'UK')).toBe(true);
    const ok = b.byName.Okinawa;
    expect(ok.units.filter((c) => c.nat === 'UK' && c.hold && !c.dead).length).toBeGreaterThan(0);
    expect([cededBy(b, ok), takenIsle(b, 'UK', ok)]).toEqual(['JAP', true]);
    // The truce runs out in peace: the guards come off their hold, and the ground is its holder's like any other.
    for (const k of Object.keys(g.flags)) if (k.startsWith('parley:truce:')) g.flags[k] = g.turn - PARLEY.truce;
    truceMonth(g);
    expect(posts(g)).toEqual([]);
    for (const { c, r } of got) { expect(c.hold, r.name).toBe(false); expect(cededBy(g, r), r.name).toBeNull(); }
  });

  it('with the switch off nothing is posted, marked or brought home', () => {
    const g = war();
    parleyPay(g, 'SOV'); parleyPay(g, 'UK');
    const held = Object.keys(g.flags).filter((k) => k.startsWith('cede:post:')).map((k) => g.corps.find((u) => u.id === Number(k.slice(10)))!);
    expect(held.length).toBeGreaterThan(0);
    setCede(g, false);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('cede:') || k.startsWith('parley:ran:'))).toEqual([]);
    for (const c of held) expect(c.hold, c.name).toBe(false);
    expect(cededBy(g, g.byName.Okinawa)).toBeNull();
    expect(takenIsle(g, 'UK', g.byName.Okinawa)).toBe(false);
    expect(truceEnding(g)).toEqual([]);
  });

  it('his list says three months ahead that a truce runs out, with whom, and who may come back', () => {
    const g = war();
    parleyPay(g, 'SOV'); parleyPay(g, 'UK');
    expect(truceEnding(g)).toEqual([]);
    const end = (left: number): void => { for (const k of Object.keys(g.flags)) if (k.startsWith('parley:truce:')) g.flags[k] = g.turn - PARLEY.truce + left; };
    end(PARLEY.warn + 1);
    expect(truceEnding(g)).toEqual([]);
    end(PARLEY.warn);
    const [E] = truceEnding(g);
    expect(E).toMatchObject({ left: 3, nats: ['SOV', 'UK'], title: 'Soviet Union', back: ['SOV', 'UK'] });
    expect(E.line).toBe(`Your truces with the Soviet Union and Britain run out in 3 months: from ${E.date} on nothing bars war between you. Their allies are still at war with you: war with them may come again that month.`);
    plainWords(E.line);
    // In the 3D game: one amber row that names the month, red in the last month, and a press opens PEACE TALKS.
    type Todo = { k: string; t: string; tip: string; tone?: number };
    const row = (): Todo | undefined => { TC.load(saveGame(g)); return (TC.view() as unknown as { todo: Todo[] }).todo.find((t) => /TRUCE/.test(t.t)); };
    const MONTH = E.date.split(' ')[0].toUpperCase();
    expect(row()).toEqual({ k: 'page:peace', t: `2 TRUCES END IN ${MONTH}`, tip: `${E.line} A press opens PEACE TALKS.`, tone: 1 });
    end(1);
    expect(row()).toMatchObject({ tone: 2 });
    expect(row()!.tip).toContain('run out next month');
    // One truce alone is named in the title.
    delete g.flags['parley:truce:JAP:SOV'];
    expect(row()!.t).toMatch(/^TRUCE WITH BRITAIN ENDS IN [A-Z]+$/);
    // Nothing of it without the rule.
    setCede(g, false);
    expect(row()).toBeUndefined();
  });

  it('no staff gathers against a country a truce stands with, so the list warns of no war that cannot come', () => {
    const g = war();
    parleyPay(g, 'SOV'); parleyPay(g, 'UK');
    expect(truceBars(g, 'UK', 'JAP')).toBe(true);
    expect(couldPounce(g, 'UK', 'JAP')).toBe(false);
    // (Without the rule the gate is as it was: Britain could, though the truce barred the war itself.)
    g.flags.cede = 0;
    expect(couldPounce(g, 'UK', 'JAP')).toBe(true);
    // The truce over, it may again.
    g.flags.cede = 1;
    for (const k of Object.keys(g.flags)) if (k.startsWith('parley:truce:')) g.flags[k] = g.turn - PARLEY.truce;
    truceMonth(g);
    expect(couldPounce(g, 'UK', 'JAP')).toBe(true);
  });

  it('the news of the Soviet war says what is true that month', () => {
    const N = PACIFIC!.north;
    const news = (fell: number, truce: 'runs out' | 'none'): string[] => {
      const g = war();
      parleyPay(g, 'SOV');
      g.nations.GER.alive = false;
      g.nations.GER.fellOn = { turn: g.turn - fell, week: 0, to: 'SOV' };
      for (const k of Object.keys(g.flags)) if (k.startsWith('parley:truce:')) { if (truce === 'none') delete g.flags[k]; else g.flags[k] = g.turn - PARLEY.truce; }
      const from = g.headlines.length;
      truceMonth(g);
      expect(truceRanOut(g, 'SOV', 'JAP')).toBe(truce === 'runs out');
      pacificOpening(g);
      expect(atWar(g, 'SOV', 'JAP')).toBe(true);
      return g.headlines.slice(from).map((h) => h.text).filter((t) => /turns east/.test(t));
    };
    // A truce that has just run its months: said so, and not "three months after" a defeat of two years before.
    expect(news(20, 'runs out')).toEqual(['The truce with Japan has run out: the Soviet Union turns east and declares war on Japan.']);
    // Later than its three months for any other cause: no count of months.
    expect(news(20, 'none')).toEqual(['The Soviet Union turns east and declares war on Japan.']);
    // On its month: as it was.
    expect(news(N.months, 'none')).toEqual(["Three months after Germany's defeat, the Soviet Union turns east and declares war on Japan."]);
  });

  it('ground given for a peace is marked as the treaty\'s for the month\'s card, until it changes hands again', () => {
    // (Korea, five provinces: the month's card led "The front gives way from Pyongyang to Pusan: five provinces lost".
    // The card itself is read in the picture steps' test, through the 3D game's own month.)
    const g = war();
    expect(cededNotLost(g, g.byName.Seoul)).toBe(false);
    parleyPay(g, 'SOV');
    for (const n of ['Seoul', 'Pusan', 'Pyongyang', 'Kwangju', 'Kangnung']) expect(cededNotLost(g, g.byName[n]), n).toBe(true);
    expect(cededNotLost(g, g.byName.Taihoku)).toBe(false);
    // Taken by arms later, it is ground lost and won like any other.
    const seoul = g.byName.Seoul;
    g.turn++; seoul.ctrl = 'JAP'; seoul.since = g.turn;
    expect(cededNotLost(g, seoul)).toBe(false);
    // The mark is struck once the month after has opened; and all of it with the switch.
    g.turn++; truceMonth(g);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('cede:at:'))).toEqual([]);
    const h = war();
    parleyPay(h, 'SOV'); setCede(h, false);
    expect(cededNotLost(h, h.byName.Pusan)).toBe(false);
  });

  it('two enemies that ask for some of the same ground say so on both buttons', () => {
    const g = war(), v = parleyView(g)!;
    const tip = (y: string): string => v.cards.find((c) => c.nat === y)!.cede!.deal!.tip;
    // Britain and America both ask for Okinawa; the Soviet Union and both of them for Seoul.
    expect(tip('UK')).toMatch(/ (The Soviet Union and America|America and the Soviet Union) ask for some of the same ground\. Whoever you pay first gets it, and the others then name a new price, or none\.$/);
    expect(tip('USA')).toMatch(/ (The Soviet Union and Britain|Britain and the Soviet Union) ask for some of the same ground\./);
    expect(tip('SOV')).toMatch(/ (Britain and America|America and Britain) ask for some of the same ground\./);
    // China asks for its own back and nothing else: nobody shares that.
    expect(tip('CHN')).not.toContain('the same ground');
    [tip('UK'), tip('USA'), tip('SOV')].forEach(plainWords);
    // Read alone (parleyCard) a card says nothing of the others.
    expect(parleyCard(g, 'UK')!.cede!.deal!.tip).not.toContain('the same ground');
  });
});

describe('in the 3D game', () => {
  it('a second button pays the price, its words name every place, and the objectives it gives up', () => {
    TC.load(text());
    expect(TC.view().cede).toBe(true);
    const page = TC.page('peace'), row = page.sections[0].rows.find((r) => r.nat === 'SOV')!;
    expect(row.lines.some((l) => l.startsWith('It would sign today at a price: '))).toBe(true);
    expect(row.lines).toHaveLength(row.tones!.length);
    expect(row.buttons.map((b) => b.label)).toEqual(['ASK FOR PEACE', 'PAY THE PRICE']);
    expect(row.lines).toContain('The Soviet Union will not sign as things stand.');
    expect(page.headline).toBe('Nobody you are fighting signs as things stand, but 10 of them would for a price.');
    expect(page.sections[0].rows.find((r) => r.nat === 'NEP')!.buttons[1]).toMatchObject({ label: 'MAKE PEACE', act: 'parley:price:NEP' });
    expect(row.buttons[1]).toMatchObject({ act: 'parley:price:SOV', ok: true, danger: true });
    expect(page.note).toContain('names a price in ground, and signs for it the same day');
    for (const s of page.sections) for (const r of s.rows) { expect(r.lines.length, r.nat).toBe(r.tones!.length); for (const w of [...r.lines, ...r.buttons.map((b) => b.tip)]) plainWords(w); }
    plainWords(page.note);
    // Japan's own objectives name ground the Dutch and the British would have back.
    const all = page.sections[0].rows.flatMap((r) => r.buttons.filter((b) => b.act.startsWith('parley:price')).map((b) => b.tip)).join('\n');
    expect(all).toMatch(/Mind your objective "[^"]+": it asks for .*, and this peace gives that ground away\./);
    const r = TC.act('parley:price:SOV');
    expect(r.ok).toBe(true);
    expect(r.note).toMatch(/^Japan buys peace from the Soviet Union/);
    expect(TC.page('peace').sections.find((s) => s.heading === 'TRUCES')!.rows.map((x) => x.nat)).toEqual(['SOV']);
  });

  it('act cederule:on and :off switch it in any month, and off the page is what it was', () => {
    TC.load(text(false));
    const was = JSON.stringify(TC.page('peace')), save = TC.save().text;
    const on = TC.act('cederule:on');
    expect(on).toMatchObject({ ok: true, note: CEDE.says.on });
    expect(on.view.cede).toBe(true);
    const off = TC.act('cederule:off');
    expect(off).toMatchObject({ ok: true, note: CEDE.says.off });
    expect(off.view.cede).toBe(false);
    expect(JSON.stringify(TC.page('peace'))).toBe(was);
    expect(TC.save().text).toBe(save);
  });

  it('the declare card says what breaking the truce costs', () => {
    const g = war();
    parleyPay(g, 'SOV');
    TC.load(saveGame(g));
    expect(TC.warPlan('SOV').lines.join(' ')).toContain('And no enemy signs a peace with you for 12 months after it.');
  });

  it('every word is plain English', () => {
    for (const [k, line] of Object.entries(CEDE.says)) expect(line, k).not.toMatch(/\bVP\b|victory point|parley|cede|\bflag|undefined|NaN|—/);
  });

  it('its rows stand in the 3D game: the Options row, the picture\'s field, and the ship list, ON by the owner\'s pick', () => {
    const src = '../unreal/TheaterCommand/Source/TheaterCommand/';
    expect(at(`${src}Campaign/CampaignPlayerController.cpp`)).toMatch(/Add\(TEXT\("cederule"\), TEXT\("Peace at a price"\)/);
    expect(at(`${src}Campaign/CampaignPlayerController.cpp`)).toContain('Id == TEXT("cederule") ? Now.bCede');
    expect(at(`${src}Campaign/CampaignSession.cpp`)).toContain('TryGetBoolField(TEXT("cede"), Out.bCede)');
    expect(at(`${src}Campaign/CampaignView.h`)).toContain('bool bCede = false;');
    expect(at(`${src}Release2Ship.cpp`)).toContain('{ TEXT("cedepeace"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("cederule"), true, TEXT("ON for the update after 26 December, by the owner\'s pick of 25 December 2026');
  });
});
