// The way to an enemy overseas, from the quay to the capital (release 2, row wayover; src/campaign/wayover.ts,
// Rules/moves-way.ts, air.ts callUp). The second round of the late wars' playtest, 26 December 2026. America of July
// 1944 with five corps at Dutch Harbor, one march from Tokyo: nothing on the page sailed them, and that war still had
// Japan standing in October 1948. With LAND NOW and the next wave beside the first the same war ended in January 1945.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { skyDenies } from '../src/campaign/air';
import { hostileUnits } from '../src/campaign/game';
import { marchOf } from '../src/campaign/marches';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { waysOver } from '../src/campaign/wayover';
import { WAYOVER } from '../src/campaign/wayoverrule';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const textOf = (name: string): string => gunzipSync(readFileSync(new URL(`../unreal/TheaterCommand/Tools/pacific_run/saves/${name}.json.gz`, import.meta.url))).toString();
const TOKYO = 'usa-1944-07-one-march-from-tokyo', FAR = 'usa-1944-07-no-way-to-japan';
/** The saved game, changed by `f` before the game loads it. */
function load(name: string, f?: (g: Game) => void): void {
  const g = loadGame(textOf(name))!;
  f?.(g);
  TC().load(saveGame(g));
}
const game = (): Game => loadGame(TC().save().text)!;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Section { heading: string; text: string; rows: { title: string; lines: string[]; tones: string[]; buttons: Button[] }[] }
const way = (): Section => (TC().page('moves').sections as Section[]).find((s) => s.heading.startsWith('THE WAY TO '))!;
const button = (re: RegExp): Button | undefined => way().rows[0].buttons.find((b) => re.test(b.label));
const at = (g: Game, name: string): number => g.regions.find((r) => r.name === name)!.id;
const press = (re: RegExp): { ok: boolean; note: string } => TC().act(button(re)!.act);

describe('the landing his plan is ready for', () => {
  it('sails at one press, with its odds on the button', () => {
    load(TOKYO);
    const g = game(), b = button(/^LAND/)!;
    expect(way().rows[0].title).toBe('Dutch Harbor to Shizuoka  \u00B7  one march from Tokyo');
    expect([b.label, b.act, b.ok]).toEqual(['LAND 5 CORPS NOW', `strike:l${at(g, 'Dutch Harbor')}.${at(g, 'Shizuoka')}`, true]);
    expect(b.tip).toMatch(/^Sends these five corps over the sea to Shizuoka now: .+, .+, .+, .+ and .+\. The fight for the beach is decided at once: a chance of about \d+%\.$/);
    expect(press(/^LAND/).note).toMatch(/^The landing at Shizuoka has succeeded/);
    expect(game().regions[at(g, 'Shizuoka')].ctrl).toBe('USA');
  });

  it('is followed by the next wave, beside the men ashore, while they are too few to do it alone', () => {
    load(TOKYO);
    press(/^LAND/);
    const s = way();
    expect(s.heading).toBe('THE WAY TO JAPAN');
    expect(s.text).toBe('Five corps of yours are ashore already, with the sea at their backs. A province holds only so many: the next wave lands beside them. This is the crossing your staff would take. The landing itself is always your own order.');
    const g = game(), w = waysOver(g)[0];
    expect([w.foe, w.ashore, w.planned]).toEqual(['JAP', 5, false]);
    expect(g.regions[w.beach].nb).toContain(at(g, 'Shizuoka'));
    expect(press(/^MAKE THIS THE PLAN$/).ok).toBe(true);
    const h = game();
    expect(h.corps.filter((c) => !c.dead && c.nat === 'USA' && marchOf(h, c) === w.quay).length).toBeGreaterThanOrEqual(4);
  });

  it('is no longer planned for once a front of its own stands there', () => {
    load(TOKYO, (g) => {
      const r = g.regions[at(g, 'Shizuoka')], from = g.corps.filter((c) => !c.dead && c.nat === 'USA' && c.kind === 'inf').slice(0, WAYOVER.foothold);
      r.ctrl = 'USA';
      for (const u of r.units) if (u.nat === 'JAP') u.dead = true;
      r.units = r.units.filter((u) => !u.dead);
      for (const c of from) { g.regions[c.reg].units = g.regions[c.reg].units.filter((u) => u !== c); c.reg = r.id; r.units.push(c); }
    });
    expect((TC().page('moves').sections as Section[]).some((s) => s.heading === 'THE WAY TO JAPAN')).toBe(false);
  });
});

describe('a landing his staff expects to be thrown back', () => {
  /** Japan's home army grown until five corps at Shizuoka would not hold. */
  const strong = (k: number) => (g: Game): void => { for (const c of g.corps) if (!c.dead && c.nat === 'JAP' && !g.regions[c.reg].overseas && g.regions[c.reg].name !== 'Shizuoka') c.divs *= k; };

  it('is offered with a second wave where both together would hold, and one press gathers it', () => {
    load(TOKYO, strong(2));
    const [row] = way().rows, line = row.lines.find((l) => l.startsWith('A second wave'));
    expect(line).toBe('A second wave would carry it: five corps more could be in Bristol Bay in about three months, to land at Nagoya, beside the first, the month after. With both ashore your staff calls it an even thing.');
    expect(row.lines[1]).toMatch(/^One corps holds Shizuoka, about one division\. .+, and your staff expects it to be thrown back into the sea within three months if it lands alone\.$/);
    expect(row.buttons.map((b) => b.label)).toEqual(['LAND 5 CORPS NOW', 'GATHER A SECOND WAVE', 'DROP THE PLAN', 'PICK UP THE ARMY', 'GO THERE']);
    const g = game(), quay = at(g, 'Bristol Bay'), stood = (h: Game): number => h.corps.filter((c) => !c.dead && c.nat === 'USA' && marchOf(h, c) === quay).length, before = stood(g);
    expect(press(/^GATHER/).note).toBe('The second wave goes to Bristol Bay: five corps, the last there in about two months. Once the first wave is ashore, name Nagoya as your plan and land them beside it.');
    expect(stood(game()) - before).toBe(5);
  });

  it('says how many divisions would stay where no force he has free is enough, named as his plan or not', () => {
    load(TOKYO, strong(6));
    const [row] = way().rows, g = game(), w = waysOver(g)[0];
    expect([w.after, w.second, w.fair]).toEqual(['lost', null, false]);
    expect(w.hold!.need).toBeGreaterThan(3 * w.hold!.has);
    expect(row.lines[1]).toMatch(/, and your staff expects it to be thrown back into the sea within three months\. It would have \w+ divisions there by then, and about \d+ would be needed to stay\.$/);
    press(/^DROP THE PLAN/);
    expect([way().rows, /^Your army cannot march to Japan, and your staff sees no landing it would make today\. The nearest is .+ from .+: the force would be thrown back into the sea within three months\. It would have \w+ divisions there by then, and about \d+ would be needed to stay: free or raise more corps for it first\.$/.test(way().text)]).toEqual([[], true]);
  });
});

describe('the crossing he has named', () => {
  /** Troops of his ashore at Kushiro, five marches from the beach of his plan: the staff looks for the next wave beside them. */
  const ashore = (n: number) => (g: Game): void => {
    const r = g.regions[at(g, 'Kushiro')];
    for (const u of r.units) if (u.nat === 'JAP') u.dead = true;
    r.units = r.units.filter((u) => !u.dead);
    r.ctrl = 'USA';
    for (const c of g.corps.filter((x) => !x.dead && x.nat === 'USA' && x.kind === 'inf' && x.reg !== at(g, 'Dutch Harbor') && marchOf(g, x) < 0).slice(0, n)) { g.regions[c.reg].units = g.regions[c.reg].units.filter((u) => u !== c); c.reg = r.id; r.units.push(c); }
  };

  it('stays on the page with its orders, whatever his staff would name instead', () => {
    load(TOKYO, ashore(4));
    const g = game(), ways = waysOver(g), mine = ways.filter((w) => w.planned);
    expect(mine.map((w) => [w.foe, g.regions[w.quay].name, g.regions[w.beach].name, w.ashore])).toEqual([['JAP', 'Dutch Harbor', 'Shizuoka', 4]]);
    expect(way().rows[0].title).toBe('Dutch Harbor to Shizuoka  \u00B7  one march from Tokyo');
    expect(button(/^DROP THE PLAN$/)?.ok).toBe(true);
    // (Shizuoka is not beside those four, and the page does not say it is.)
    expect(way().text).toMatch(/^Four corps of yours are ashore already, with the sea at their backs\. This is how your plan stands\./);
  });

  it('stays there too when nobody is free to sail, and says so', () => {
    load(TOKYO, (g) => {
      const home = at(g, 'Dutch Harbor');
      for (const c of g.corps) if (!c.dead && c.nat === 'USA' && (c.reg === home || c.kind !== 'fort')) c.dead = true;
      for (const r of g.regions) r.units = r.units.filter((u) => !u.dead);
    });
    const [row] = way().rows;
    expect(row.lines).toContain('No corps of yours that is free could be at Dutch Harbor within five months.');
    expect(row.lines.join(' ')).not.toMatch(/This force|this force/);
    expect(row.buttons.some((b) => /^(LAND|SEND)/.test(b.label))).toBe(false);
    expect(button(/^DROP THE PLAN$/)?.ok).toBe(true);
    expect(waysOver(game())[0].fair).toBe(false);
  });
});

/** The same July on other dice: the sky over Shizuoka is not closed, and its fighters are up. */
const openSky = (g: Game): void => { const d = g as unknown as { seed: number; rng: number }; d.seed += 1000; d.rng = (d.rng + 0x9e3779b9) >>> 0; };

describe('the sky over the beach', () => {
  // (The playtest's America of July 1945: a crossing to Niigata named, its sky shut for nine months, and the fleets that
  // covered it lost nine battleships, seven carriers and 214 destroyers to 200 bombers in the Sea of Japan meanwhile.)
  it('keeps his fleets off a crossing that enemy bombers command, until a landing can sail', () => {
    load(TOKYO, openSky);
    const fleet = (): string => { const g = game(), f = g.fleets.find((x) => x.name === 'Pacific Fleet')!; return f.stance === 'port' ? 'in port' : g.seas[f.zone].name; };
    const off = (): string | undefined => way().rows[0].lines.find((l) => /keep off the crossing/.test(l));
    const months: unknown[] = [];
    for (let k = 0; k < 4; k++) { if (k) TC().endMonth(); months.push([TC().view().date, fleet(), !!off()]); if (k === 2) expect(off()).toBe('Japanese fighters hold the sky over Shizuoka, and no invasion fleet can cross under them. Win the sky there first. Until it opens your fleets keep off the crossing, where enemy bombers would only sink ships. That month they clear it.'); }
    // (in September the bombers over that sea have grown to half as many again as in July; in October his carriers have
    // come up to Iwo Jima, and the fleets fight for that sky together)
    expect(months).toEqual([['July 1944', 'Honshu Coast', false], ['August 1944', 'Honshu Coast', false], ['September 1944', 'in port', true], ['October 1944', 'Honshu Coast', false]]);
  }, 300000);

  it('is what opens the crossing in a month when it is closed, and the page says so', () => {
    load(TOKYO);
    const g = game(), [w] = waysOver(g), line = way().rows[0].lines.find((l) => l.startsWith('The crossing is open'))!;
    expect([w.barred, w.sky?.closed]).toEqual([null, true]);
    expect(line).toMatch(/^The crossing is open this month because the sky over Shizuoka is closed: Japanese fighters stay down\. Under an open sky they would bar it\. /);
    // (the same beach on the same day, asked as under an open sky)
    expect([skyDenies(g, 'USA', w.beach), skyDenies(g, 'USA', w.beach, true)]).toEqual([false, true]);
  });

  it('bars it under an open sky, and the page says why nothing of his can win it and when it opens', () => {
    load(TOKYO, openSky);
    const [row] = way().rows, k = row.lines.findIndex((l) => l.startsWith('Japanese fighters hold the sky over Shizuoka'));
    expect(row.lines[k + 1]).toMatch(/^No ground of yours is near enough for your fighters, so only a carrier fleet can win that sky: your admirals bring yours up\. In a month of closed sky theirs stay down and a landing can sail \(August: .+\)\.$/);
    expect(row.tones[k + 1]).toBe('');
    // (no fighter wing can reach that beach: none is offered)
    expect(row.buttons.map((b) => b.label)).toEqual(['DROP THE PLAN', 'PICK UP THE ARMY', 'GO THERE']);
  });

  /** The landing at Kushiro named, and Etorofu, the island beside it, his: `level` of airfield there, `shut` for a cratered runway. */
  function beside(level: number, shut: boolean, f?: (g: Game) => void): void {
    load(FAR);
    press(/^MAKE THIS THE PLAN$/);
    const g = game(), r = g.regions[at(g, 'Etorofu')];
    g.corps = g.corps.filter((c) => c.reg !== r.id);
    r.units = []; r.ctrl = 'USA';
    if (level) g.flags[`wk:field:${r.id}`] = level;
    if (shut) g.flags[`fsh:${r.id}`] = g.turn;
    f?.(g);
    TC().load(saveGame(g));
  }

  /** The line under the bar, and the button that does something about it. */
  const sky = (): { line: string; field: Button | undefined } => { const [row] = way().rows, k = row.lines.findIndex((l) => l.startsWith('Japanese fighters hold the sky')); return { line: row.lines[k + 1], field: button(/AIRFIELD|RUNWAY/) }; };

  it('is won from an airfield near enough, and one press builds the first', () => {
    beside(0, false);
    const a = sky(), id = at(game(), 'Etorofu');
    expect(a.line).toMatch(/^No airfield near enough for your fighters is open, and Etorofu could take one\. In a month of closed sky /);
    expect([a.field!.label, a.field!.act]).toEqual(['BUILD AN AIRFIELD AT ETOROFU', `moves:way:field:${id}`]);
    expect(a.field!.tip).toMatch(/^[\d,]+, ready in about a month, for 500 aircraft\. Fighters based there reach the sky over Kushiro\.$/);
    const did = TC().act(a.field!.act);
    expect([did.ok, did.note]).toEqual([true, 'An airfield on Etorofu ordered. Due August 1944.']);
    expect(game().nations.USA.queue.filter((b) => b.item === 'field' && b.region === id).length).toBe(1);
    // (ordered, it is not offered again, and the page says it is coming)
    expect(sky().field).toBeUndefined();
    expect(sky().line).toMatch(/^The first airfield near enough for your fighters is being made ready\. /);
  });

  it('is won from a cratered runway once it is mended, and one press mends it', () => {
    beside(1, true);
    const a = sky(), id = at(game(), 'Etorofu');
    expect(a.line).toMatch(/^No airfield near enough for your fighters is open: the runway on Etorofu is cratered\. /);
    expect([a.field!.label, a.field!.act]).toEqual(['REPAIR THE RUNWAY AT ETOROFU', `moves:way:field:${id}`]);
    const did = TC().act(a.field!.act);
    expect([did.ok, did.note]).toEqual([true, 'The runway on Etorofu is being repaired. It opens next month.']);
    expect(game().nations.USA.queue.some((b) => b.item === 'field' && b.region === id)).toBe(false);
    expect(sky().field).toBeUndefined();
  });

  it('asks for no airfield where the open one serves enough of his fighters', () => {
    beside(1, false);
    const w = waysOver(game()).find((x) => x.planned)!;
    expect(w.sky!.fields.map((f) => [game().regions[f.at].name, f.holds, f.state])).toEqual([['Etorofu', 500, 'open']]);
    expect(w.sky!.need).toBeLessThan(500);
    expect(sky().field).toBeUndefined();
  });

  it('brings up a carrier fleet while there is no airfield near it, and none where there is one', () => {
    const base = (): string => { const g = game(); return g.regions[g.fleets.find((f) => f.name === 'Pacific Carrier Fleet')!.base].name; };
    load(FAR);
    press(/^MAKE THIS THE PLAN$/);
    expect(base()).toBe('Darwin');
    TC().endMonth();
    expect([TC().view().date, base()]).toEqual(['August 1944', 'Petropavlovsk']);
    expect(game().headlines.some((h) => /the Pacific Carrier Fleet on its way to Petropavlovsk/.test(h.text))).toBe(true);
    beside(1, false);
    TC().endMonth();
    expect([TC().view().date, base()]).toEqual(['August 1944', 'Darwin']);
  }, 120000);
});
