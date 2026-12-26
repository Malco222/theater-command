// SHORES YOU COULD LAND ON, for an army that has the enemy's shore across the water (release 2; the newcomer's night of
// 26 December 2026). America of April 1941 had eight corps in Cornwall and West Country, and MOVE THE ARMY had no list of
// shores for it: the only front the page knew was Japan's border at Hong Kong, at peace. The same page told those corps they
// "need ships", and a shore that was looked at and found too dangerous to reach went from the page without a word.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, allied, atWar, computeSupply, removeCorps } from '../src/campaign/game';
import { SHORE_RISK, quayWords, shoresNow } from '../src/campaign/goodshores';
import { FAIR } from '../src/campaign/openground';
import { planReserves } from '../src/campaign/reserves';
import { NIGHT } from '../src/campaign/nightpresses';
import { loadGame, saveGame } from '../src/campaign/save';
import { planSea } from '../src/campaign/seareserves';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const war = (): Game => loadGame((TC().save() as { text: string }).text)!;
const page = (): Page => TC().page('moves') as Page;
const act = (what: string): { ok: boolean; note: string } => { const d = TC().act(what, -1) as { ok: boolean; note: string }; return { ok: d.ok, note: d.note }; };
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });

/** Britain in November 1940: a front in Egypt, an army at home, and Germany across the Channel. */
function britain(change: (g: Game) => void = () => {}): Game {
  TC().load(read('Tools/map_feel/feel3-uk-nov1940.save.json')); TC().r2Ship(SHIP);
  const g = war(); change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return war();
}
const shores = () => page().sections.find((x) => x.heading.startsWith('SHORES YOU COULD LAND ON'));

describe('an army with the enemy\'s shore across the water', () => {
  it('is told that it waits for a landing, not that it needs ships', () => {
    const g = britain(), p = planSea(g, planReserves(g))!, poised = new Set(p.poised);
    expect(p.poised.length).toBeGreaterThan(1);
    expect(p.idle.some((c) => poised.has(c))).toBe(false);
    const stay = page().sections.find((x) => x.heading.startsWith('BRING THE RESERVES UP'))!.rows.find((x) => / stays? where /.test(x.title))!;
    expect(stay.lines.join(' ')).toMatch(new RegExp(`\\b${p.poised.length} corps have the enemy's shore across the water, and wait for a landing of yours: `));
    expect(stay.lines.join(' ')).not.toMatch(/corps needs? ships/);
  }, 60000);

  it('has the list of shores though he fights on land elsewhere, with why each is not on it', () => {
    const g = britain(), s = shoresNow(g)!, text = shores()!.text;
    // How far off it is, at the one where he comes nearest to holding on.
    const near = /than you could hold off: at (.+) about (\d+) divisions? against your (\d+)\.$/m.exec(text)!;
    expect(s.strong.map((x) => g.regions[x.to].name)).toContain(near[1]);
    expect(Number(near[2])).toBeGreaterThan(Number(near[3]));
    expect(s.shores).toEqual([]);
    expect(planReserves(g)!.now.fronts.some((f) => f.war)).toBe(true);
    expect(text).toContain('Your staff names no shore it would land on this month.');
    for (const [list, why] of [[s.strong.map((x) => x.to), 'the enemy could bring more against them'], [s.poor.filter((x) => x.chance < FAIR).map((x) => x.to), 'would most likely be thrown back'], [s.dark, 'You cannot see what stands at']] as const) {
      expect(list.length).toBeGreaterThan(0);
      expect(text.split('\n').find((x) => x.includes(why))).toContain(g.regions[list[0]].name);
    }
  }, 60000);

  it('hears it where only the crossing is in the way, and what of his own would help', () => {
    // Nobody of the enemy's army is left to throw a landing back; his ships are, four times as many of them, and three in four of Britain's lie broken.
    const g = britain((x) => {
      for (const c of [...x.corps]) if (!c.dead && atWar(x, 'UK', c.nat)) removeCorps(x, c);
      for (const f of x.fleets) for (const k of Object.keys(f.ships) as (keyof typeof f.ships)[]) f.ships[k] = Math.ceil(f.ships[k] * (f.nat === 'UK' ? 0.25 : f.nat === 'GER' ? 4 : 1));
    }), s = shoresNow(g)!;
    expect(s.wild.length).toBeGreaterThan(0);
    for (const w of s.wild) { expect(w.risk).toBeGreaterThanOrEqual(SHORE_RISK); expect(w.then).toBeLessThan(w.risk); expect(s.shores.some((x) => x.to === w.to)).toBe(false); }
    const line = shores()!.text.split('\n').find((x) => x.includes('The crossing is too dangerous today'))!, near = s.wild[0];
    expect(line).toContain(g.regions[near.to].name);
    expect(line).toContain(`about ${Math.round(near.risk * 100)}% of the men would be caught at sea`);
    expect(line).toContain(`What helps most: ${near.help[0].toLowerCase()}${near.help.slice(1)} (then about ${Math.round(near.then * 100)}%).`);
  }, 60000);

  it('is not offered a shore where his side stands ashore already and needs nobody more', () => {
    // Nobody of the enemy's army is left, so every shore in reach is open.
    const clear = (x: Game): void => { for (const c of [...x.corps]) if (!c.dead && atWar(x, 'UK', c.nat)) removeCorps(x, c); };
    const open = shoresNow(britain(clear))!.shores.find((x) => !x.foes)!;
    expect(open).toBeDefined();
    const land = (foes: number) => (x: Game): void => {
      clear(x);
      const at = x.regions[open.to];
      addCorps(x, 'UK', 'First Ashore', 'inf', 2, at.id, {});
      for (let i = 0; i < foes; i++) addCorps(x, 'GER', `Counterattack ${i}`, 'inf', 3, at.nb.find((j) => x.regions[j].ctrl === 'GER')!, {});
    };
    const alone = britain(land(0)), name = alone.regions[open.to].name;
    expect(shoresNow(alone)!.shores.some((x) => x.to === open.to)).toBe(false);
    expect(shores()!.rows.some((r) => r.title.startsWith(name))).toBe(false);
    // Six divisions beside it are more than one corps can hold off: now the row says who is there, and that these would join them.
    const g = britain(land(2)), row = shores()!.rows.find((r) => r.title.startsWith(name))!;
    expect(shoresNow(g)!.shores.find((x) => x.to === open.to)!.joins).toBe(1);
    expect(row.title).toBe(`${name}  \u00B7  your side is ashore there`);
    expect(row.lines.join(' ')).toMatch(/corps from .+, to join 1 corps of your side there\./);
    expect(row.lines.join(' ')).not.toContain('nobody seen');
  }, 60000);

  it('is told where no supply ship could follow it, and which harbour it needs, on the list and on the landing\'s card', () => {
    const g = britain((x) => { for (const c of [...x.corps]) if (!c.dead && atWar(x, 'UK', c.nat)) removeCorps(x, c); }), list = shoresNow(g)!.shores, rows = shores()!.rows;
    const dry = list.filter((x) => x.dockless), wet = list.filter((x) => !x.dockless);
    expect(dry.length).toBeGreaterThan(0);
    expect(wet.length).toBeGreaterThan(0);
    for (const x of list) {
      const to = g.regions[x.to], ours = to.nb.some((j) => g.regions[j].port && allied(g, 'UK', g.regions[j].ctrl)), foes = to.nb.filter((j) => g.regions[j].port && atWar(g, 'UK', g.regions[j].ctrl));
      expect(x.dockless ?? null).toEqual(to.port || ours ? null : foes);
      const card = TC().landingPlan(x.corps, x.to) as { ok: boolean; verdict: string; under: string }, row = rows.find((r) => r.title.startsWith(`${to.name} `));
      const said = `There is no harbour there for your supply ships. What the men carry lasts until about the end of January${foes.length ? ': before that they must take ' : ', and no harbour'}`;
      expect(card.ok).toBe(true);
      expect(`${card.verdict}\n${card.under}`.includes('no harbour')).toBe(!!x.dockless);
      if (row) expect(row.lines.some((l) => l.startsWith(said))).toBe(!!x.dockless);
      if (x.dockless && foes.length === 1) expect(card.under).toContain(`must take ${g.regions[foes[0]].name} beside it.`);
    }
    // Of two shores as good otherwise, the one with a harbour stands first: the best of all has one.
    expect(list[0].dockless).toBeUndefined();
  }, 60000);

  it('hears that the enemy wrecks the harbours he is driven from, and that engineers put one right; a crew on the quay sails along', () => {
    const empty = (x: Game): void => { for (const c of [...x.corps]) if (!c.dead && atWar(x, 'UK', c.nat)) removeCorps(x, c); };
    const g = britain(empty), list = shoresNow(g)!.shores, said = /^(\w+) troops wreck the harbours they are driven from\. If they wreck this one, no ship feeds your men there for about three months, and hungry men fight at half their strength\. An engineer corps among them would put it right in half the time\.$/;
    // Germany's own harbours are left whole, and so are Italy's.
    const burnt = (x: { to: number }): boolean => { const r = g.regions[x.to]; return !!r.port && r.ctrl === 'GER' && r.owner !== 'GER' && !r.nb.some((j) => g.regions[j].port && allied(g, 'UK', g.regions[j].ctrl)); };
    const quays = list.filter(burnt), rows = shores()!.rows;
    expect(quays.length).toBeGreaterThan(0);
    expect(list.some((x) => g.regions[x.to].port && !burnt(x))).toBe(true);
    for (const x of list.filter((y) => !y.dockless)) {
      const card = TC().landingPlan(x.corps, x.to) as { verdict: string; tone: string; under: string }, row = rows.find((r) => r.title.startsWith(`${g.regions[x.to].name} `));
      expect(`${card.verdict}\n${card.under}`.includes('wreck the harbours')).toBe(burnt(x));
      if (row) expect(row.lines.some((l) => said.test(l))).toBe(burnt(x));
    }
    const first = quays[0], h = britain((x) => { empty(x); addCorps(x, 'UK', '1st Engineers', 'eng', 1, first.from, {}); }), crew = h.corps.find((c) => c.name === '1st Engineers')!;
    const x = shoresNow(h)!.shores.find((y) => y.to === first.to)!, card = TC().landingPlan(x.corps, x.to) as { ok: boolean; verdict: string; under: string };
    expect([x.from, x.corps[0]]).toEqual([first.from, crew.id]);
    expect(card.ok).toBe(true);
    expect(`${card.verdict}\n${card.under}`).not.toContain('wreck the harbours');
    expect(quayWords(h, 'UK', h.regions[x.to], h.corps.filter((c) => x.corps.includes(c.id)))).toBe('German troops wreck the harbours they are driven from. The engineers among your men can put this one right in half the time.');
    expect(quayWords(h, 'UK', h.regions[x.to], h.corps.filter((c) => x.corps.includes(c.id) && c !== crew))).toContain('Take 1st Engineers along: engineers put it right in half the time.');
    // (With that habit taken out, data/campaign/nightpresses.json, they stay on the quay and the row says what they are for.)
    NIGHT.sappersalong = false;
    try { expect(shoresNow(h)!.shores.find((y) => y.to === first.to)!.corps).not.toContain(crew.id); } finally { NIGHT.sappersalong = true; }
  }, 60000);

  // (The same night, America in October 1943: "American troops land in Albania from the sea :: American troops land in Albania from the sea. Its harbour is open...".)
  it('and where it has one, the lead story does not say its headline twice', () => {
    const empty = (x: Game): void => { for (const c of [...x.corps]) if (!c.dead && atWar(x, 'UK', c.nat)) removeCorps(x, c); for (let n = 0; n < 5; n++) addCorps(x, 'UK', `Assault ${n}`, 'inf', 4, x.byName.Cornwall.id, {}); };
    const g = britain(empty), x = shoresNow(g)!.shores.find((y) => g.regions[y.to].name === 'Nantes')!;
    const out = TC().act(`strike:l${x.from}.${x.to}`, -1) as { ok: boolean; view: unknown };
    expect(out.ok).toBe(true);
    // (Speed, 26 December 2026: the picture is drawn once, after the landing; it is the war as it stands then.)
    expect(JSON.stringify(out.view)).toBe(JSON.stringify(TC().view()));
    const lead = (TC().endMonth() as { month: { lead: { headline: string; line: string } } }).month.lead;
    expect([lead.headline, lead.line]).toEqual(['British troops land at Nantes from the sea', 'Your troops took the Loire bridges intact. Its factory now works for you. It opens a new front.']);
  }, 60000);

  // (The same night, America in August 1944: she had landed in Gascony with nobody there, and the month's card led with "The ring closes in Gascony".)
  it('reads the month after that it stands ashore with no harbour, and which one it needs; nobody closed a ring', () => {
    const g = britain((x) => {
      for (const c of [...x.corps]) if (!c.dead && atWar(x, 'UK', c.nat)) removeCorps(x, c);
      for (let n = 0; n < 5; n++) addCorps(x, 'UK', `Assault ${n}`, 'inf', 4, x.byName.Cornwall.id, {});
    });
    const x = shoresNow(g)!.shores.find((y) => y.dockless?.length && y.corps.length >= 3)!, name = g.regions[x.to].name, docks = x.dockless!.map((j) => g.regions[j].name).join(' or ');
    expect(act(`strike:l${x.from}.${x.to}`).ok).toBe(true);
    const c = (TC().endMonth() as { month: { lead: { headline: string; line: string; stamp: string } | null; rows: { place: string; tag: string; text: string }[] } }).month;
    const told = [...(c.lead ? [`${c.lead.stamp}: ${c.lead.headline}. ${c.lead.line}`] : []), ...c.rows.map((r) => `${r.tag}: ${r.place}. ${r.text}`)].join('\n');
    expect(told).not.toContain('The ring closes');
    expect(told).toMatch(new RegExp(`^ASHORE: (Ashore in ${name}, with no harbour\\. What the men carry lasts until about the end of January\\. ${docks} beside them has the harbour they need\\.|${name}\\. \\d corps stand ashore with no harbour: no supplies come in\\.)`, 'm'));
  }, 60000);
});
