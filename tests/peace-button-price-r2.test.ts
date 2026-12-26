// The peace button and the price at one table (release 2, src/campaign/parley.ts; 26 December 2026, when the two rules
// were joined). Peace after the great war (the switch 'afterwar') ends the wars left over once the war between the
// alliances is decided; Peace at a price (cedepeace.ts, the switch 'cede') lets an enemy that will not sign as things
// stand name one. Both ship on by the owner's picks of 25 December. Asked here, with both on: that a war the great
// war's end reads is signed on its own terms and never at a price; that a war begun since names its price beside what
// holding on would win for nothing; that a truce broken keeps every enemy from the table, the button too; that Britain's
// dominions sign with Britain there as well; that a peace which hands ground back brings its garrisons home; that the
// month is counted as his own month opens; and that on Europe's chart, where Peace by asking does not read, the price
// and the year after a broken truce do not either.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { CEDE, setCede } from '../src/campaign/cedepeace';
import { majorsOf } from '../src/campaign/diplomacy';
import { warDecided } from '../src/campaign/domination';
import { capitulate, capture, createGame, declareWar, removeCorps, setWar } from '../src/campaign/game';
import {
  PARLEY, afterOn, parleyAll, parleyAsk, parleyAskAll, parleyBroke, parleyCard, parleyEnds, parleyFoes, parleyMonth, parleyOffer, parleyOpening, parleySigns, setAfterWar, setParley, truceEnding, truceLeft,
} from '../src/campaign/parley';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game, Region } from '../src/campaign/types';

interface Button { label: string; act: string; ok: boolean; tip: string }
interface Row { nat: string; title: string; lines: string[]; tones: string[]; buttons: Button[] }
interface Page { headline: string; note: string; top: Button[]; sections: { heading: string; rows: Row[] }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; page(id: string): Page; act(a: string): { ok: boolean; note: string } } }).TC;
const T = PARLEY.after.says, QUIET = PARLEY.after.quiet;
const DOMINIONS = ['AUS', 'CAN', 'NZL', 'SAF'];
const DIR = '../unreal/TheaterCommand/Tools/pacific_run/';
let june = '', ankara = '';
beforeAll(() => {
  // Japan's war as it was played to June 1944 (Italy has fallen), once America, Britain and the Soviet Union have signed with it and Germany is beaten.
  const g = loadGame(gunzipSync(readFileSync(new URL(`${DIR}saves/jap-1944-06-manchuria-falling.json.gz`, import.meta.url))).toString())!;
  capitulate(g, 'GER', 'USA');
  const great = majorsOf(g);
  for (const a of great) for (const b of [...g.nations[a].atWar]) if (great.includes(b) || DOMINIONS.includes(a) || DOMINIONS.includes(b)) unwar(g, a, b);
  for (const d of DOMINIONS) unwar(g, 'JAP', d);
  june = saveGame(g);
  // Turkey's player in the campaign's first months on the whole world, at war with Britain and its dominions, Germany beaten.
  const t = startOpen(createGame(3, 'TUR'), true);
  for (let k = 0; !humanUp(t) && k < 200; k++) stepAI(t);
  beginHuman(t);
  for (const e of ['UK', 'FRA', ...DOMINIONS]) { setWar(t, 'TUR', e); t.flags[`war:${e}:TUR`] = t.turn; }
  t.turn += 5;
  capitulate(t, 'GER', 'UK');
  ankara = saveGame(t);
}, 120000);
function unwar(g: Game, a: string, b: string): void {
  g.nations[a].atWar = g.nations[a].atWar.filter((x) => x !== b);
  g.nations[b].atWar = g.nations[b].atWar.filter((x) => x !== a);
}
/** One of the two wars with the three switches as they ship, a month opened by the rules. */
function war(text: string, cede = true): Game {
  const g = loadGame(text)!;
  setParley(g, true); setCede(g, cede); setAfterWar(g, true);
  opening(g);
  return g;
}
/** So many months as the campaign turns them: the count waits for the player's own month (turn.ts beginHuman). */
function opening(g: Game, n = 1): void { for (let i = 0; i < n; i++) { g.turn++; parleyMonth(g, true); parleyOpening(g); } }
const news = (g: Game): string[] => g.headlines.filter((h) => h.turn === g.turn && h.head).map((h) => `${h.head}: ${h.text}`);
function take(g: Game, r: Region, by: string): void {
  for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== by) removeCorps(g, c);
  capture(g, r, by);
  r.since = g.turn;
}
const own = (g: Game, nat: string): Region[] => g.regions.filter((r) => r.owner === nat && r.ctrl === nat && g.nations[nat].capital !== r.id).sort((a, b) => b.vp - a.vp || a.id - b.id);
const plainWords = (s: string): void => { expect(s, s).not.toMatch(/\{|\}|undefined|NaN|::|\.:|: :|\b(TUR|JAP|UK|CAN|AUS|NZL|SAF|NED|CHN)\b/); };

describe('a war the great war\'s end reads', () => {
  it('Japan at peace with the great powers: what is left of its war is signed on the map\'s terms, and nobody names a price', () => {
    const g = war(june);
    expect(warDecided(g)).not.toBeNull();
    expect(afterOn(g)).toBe(true);
    expect(parleyFoes(g)).toContain('NED');
    for (const y of parleyFoes(g)) {
      const c = parleyCard(g, y)!;
      expect(c.signs, y).toBe(true);
      expect(c.cede, y).toBeUndefined();
      expect(c.hold, y).toBeUndefined();
      plainWords(c.lines.join(' '));
    }
    expect(parleyAll(g).sort()).toEqual(parleyFoes(g).sort());
    // The same terms as with the price's switch off: it neither adds to them nor takes from them.
    const h = war(june, false);
    for (const y of parleyFoes(g)) expect(parleyCard(g, y)!.terms, y).toEqual(parleyCard(h, y)!.terms);
  });

  it('a war begun since names its price, and beside it stands what holding on would win for nothing', () => {
    const g = war(june);
    expect(parleyAsk(g, 'NED').ok).toBe(true);
    delete g.flags['parley:truce:JAP:NED']; // (the truce run out: no broken word here)
    const flagged = g.turn;
    expect(declareWar(g, 'JAP', 'NED')).not.toBe(false);
    expect(parleyBroke(g)).toBe('');
    for (let i = 0; i < QUIET; i++) { opening(g); const back = own(g, 'JAP').at(-1 - i)!; take(g, back, 'NED'); }
    expect(g.turn - flagged).toBe(QUIET);
    const c = parleyCard(g, 'NED')!;
    expect(c.signs).toBe(false);
    expect(c.cede?.line ?? '').toMatch(/^It (would sign today|names no price)/);
    expect(c.hold).toBe(`Or hold on: once its side has taken no ground from you for ${QUIET} months running, it signs with each side keeping what it holds (0 so far).`);
    expect(c.lines).toContain(c.hold);
    plainWords(c.lines.join(' '));
    expect(parleyAll(g)).not.toContain('NED');
    // Held on for the half year, it signs for nothing: no price any more, and no word of holding on.
    opening(g, QUIET);
    expect(parleySigns(g, 'NED')).toBe(true);
    expect(parleyCard(g, 'NED')!.cede).toBeUndefined();
    expect(parleyCard(g, 'NED')!.hold).toBeUndefined();
    expect(parleyAll(g)).toContain('NED');
  });
});

describe('a truce broken', () => {
  it('keeps every enemy from the table for its year, the button too; then they sign as before', () => {
    const g = war(ankara);
    expect(parleyAll(g).sort()).toEqual(['FRA', 'UK']);
    expect(parleyAsk(g, 'FRA').ok).toBe(true);
    expect(parleyOffer(g, 'UK')).toBe(true);
    expect(declareWar(g, 'TUR', 'FRA')).not.toBe(false);
    const till = parleyBroke(g);
    expect(till).toMatch(/^[A-Z][a-z]+ 19\d\d$/);
    expect(news(g).filter((x) => x.includes('withdraws its offer of peace: you broke a truce.'))).toHaveLength(1);
    expect(parleyOffer(g, 'UK')).toBe(false);
    expect(parleyAll(g)).toEqual([]);
    expect(parleyAskAll(g).ok).toBe(false);
    expect(parleyAsk(g, 'UK')).toEqual({ ok: false, said: `Britain will not sign: you broke a truce, and nobody signs a peace with you before ${till}.` });
    const c = parleyCard(g, 'UK')!;
    expect([c.label, c.then, c.rows.length, c.months, c.signs, c.offer]).toEqual([T.labelBroke, `Britain signs nothing with you before ${till}: you broke a truce.`, 0, '', false, false]);
    TC.load(saveGame(g));
    const p = TC.page('peace');
    expect(p.top).toEqual([]);
    expect(p.headline).toBe('Nobody you are fighting will talk yet.');
    expect(p.note).toContain(`You broke a truce, so nobody signs a peace with you before ${till}.`);
    expect(p.note).not.toContain('Asking costs nothing');
    for (const r of p.sections.flatMap((x) => x.rows)) { expect(r.lines).toHaveLength(r.tones.length); plainWords(r.lines.join(' ')); expect(r.buttons.map((b) => b.act.split(':')[1])).toEqual(['ask']); }
    // Not a word of an offer while the year runs; the month it is over they offer again, and each is told once.
    opening(g, CEDE.broke - 1);
    expect(parleyAll(g)).toEqual([]);
    expect(news(g).filter((x) => x.includes('will now sign a peace'))).toEqual([]);
    opening(g);
    expect(parleyBroke(g)).toBe('');
    expect(parleyAll(g).sort()).toEqual(['FRA', 'UK']);
    expect(news(g).filter((x) => /will now sign a peace/.test(x)).length).toBeGreaterThan(0);
    expect(parleyAskAll(g).ok).toBe(true);
  });

  it('is asked of nobody with the price\'s switch off: then a war begun again only waits its half year', () => {
    const g = war(ankara, false);
    expect(parleyAsk(g, 'FRA').ok).toBe(true);
    expect(declareWar(g, 'TUR', 'FRA')).not.toBe(false);
    expect(parleyBroke(g)).toBe('');
    expect(parleyAll(g)).toContain('UK');
    opening(g, QUIET);
    expect(parleySigns(g, 'FRA')).toBe(true);
  });

  it('and the months before a truce runs out are told in his list for these truces too', () => {
    const g = war(ankara);
    expect(parleyAskAll(g).ok).toBe(true);
    expect(truceEnding(g)).toEqual([]);
    opening(g, PARLEY.truce - PARLEY.warn);
    expect(truceEnding(g).flatMap((x) => x.nats)).toContain('UK');
    expect(truceEnding(g)[0].left).toBe(PARLEY.warn);
  });
});

describe('Britain and its dominions', () => {
  it('have one row and one signature; one press ends all their wars, and says so', () => {
    const g = war(ankara), foes = [...g.nations.TUR.atWar];
    for (const d of DOMINIONS) expect(foes).toContain(d);
    expect(parleyFoes(g).sort()).toEqual(['FRA', 'UK']);
    const c = parleyCard(g, 'UK')!;
    expect(c.with).toMatch(/^.+, .+, .+ and .+ sign when Britain does\.$/);
    expect(c.lines).toContain(c.with);
    expect(parleyEnds(g).sort()).toEqual(foes.filter((x) => g.nations[x].alive).sort());
    TC.load(saveGame(g));
    const p = TC.page('peace');
    // (Two rows and two signatures, and six countries the war ends with: the button, the headline and the list's row
    // count the countries, as the news of the peace names them. Until 26 December 2026 they counted rows, "ALL 2".)
    expect(p.sections[0].rows.map((r: { nat: string }) => r.nat).sort()).toEqual(['FRA', 'UK']);
    expect(p.top.map((b) => [b.label, b.act, b.ok])).toEqual([['MAKE PEACE WITH ALL 6', 'parley:ask:all', true]]);
    expect(p.headline).toBe('6 of your enemies will sign if you ask.');
    // (It ends his last war: what that does to his money is said on the button, as on any offer that does.)
    expect(p.top[0].tip).toMatch(/It cannot be undone\. It would end your last war: your industry goes back to /);
    expect(TC.page('lastact').note).toContain(T.lastAct);
    const r = parleyAskAll(g);
    expect(r.ok).toBe(true);
    expect(r.said).toMatch(/^Turkey makes peace with (France|Britain), .+ and .+\./);
    for (const d of ['Canada', 'Australia', 'New Zealand', 'South Africa']) expect(r.said).toContain(d);
    expect(g.nations.TUR.atWar.filter((x) => g.nations[x].alive)).toEqual([]);
    expect(truceLeft(g, 'TUR', 'UK')).toBe(PARLEY.truce);
  });

  it('each have their own talks with the price\'s switch off', () => {
    const g = war(ankara, false);
    expect(parleyFoes(g).sort()).toEqual(['AUS', 'CAN', 'FRA', 'NZL', 'SAF', 'UK']);
  });
});

describe('the count', () => {
  it('waits for the opening of his own month, and the news is told once, there', () => {
    const g = loadGame(ankara)!;
    setParley(g, true); setCede(g, true);
    g.flags.afterwar = 1;
    g.turn++;
    parleyMonth(g, true);
    expect(afterOn(g)).toBe(true);
    expect(parleyOffer(g, 'UK')).toBe(false);
    expect(news(g).filter((x) => x.startsWith(T.openHead))).toEqual([]);
    parleyOpening(g);
    expect(parleyOffer(g, 'UK')).toBe(true);
    expect(news(g).filter((x) => x.startsWith(T.openHead))).toHaveLength(1);
    parleyOpening(g);
    expect(news(g).filter((x) => x.startsWith(T.openHead))).toHaveLength(1);
  });
});

describe('ground handed back', () => {
  it('its garrison comes home with nothing lost, however far', () => {
    const g = war(june), far = g.regions.filter((r) => r.owner === 'NED' && r.ctrl === 'JAP' && r.units.some((c) => c.nat === 'JAP' && !c.dead));
    expect(far.length).toBeGreaterThan(0);
    const divs = (): number => g.corps.filter((c) => c.nat === 'JAP' && !c.dead).reduce((n, c) => n + c.divs * c.str, 0), was = divs(), corps = g.corps.filter((c) => c.nat === 'JAP' && !c.dead).length;
    const planes = (): number => g.airFleets.filter((f) => f.nat === 'JAP').reduce((n, f) => n + f.ftr + f.bmr, 0), flew = planes();
    const back = parleyCard(g, 'NED')!.terms.some((t) => t.startsWith('You would hand back'));
    expect(back).toBe(true);
    expect(parleyAsk(g, 'NED').ok).toBe(true);
    for (const r of far) { expect(r.ctrl).toBe('NED'); expect(r.units.filter((c) => c.nat === 'JAP' && !c.dead)).toEqual([]); }
    expect(g.corps.filter((c) => c.nat === 'JAP' && !c.dead).length).toBe(corps);
    expect(divs()).toBeCloseTo(was, 6);
    // The air groups on its fields leave them the same day, with every aircraft.
    for (const f of g.airFleets) if (f.nat === 'JAP' && f.ship === undefined) expect(g.regions[f.base].ctrl, f.name).not.toBe('NED');
    expect(planes()).toBeCloseTo(flew, 6);
  });
});
