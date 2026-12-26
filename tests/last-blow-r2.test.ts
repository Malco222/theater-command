// One march that ends a war (the second night of whole campaigns, 26 December 2026; lastblow.ts). Japan held Chungking and
// had beaten the last Chinese corps by the autumn of 1940; its list said for eleven months that the road to Chengtu was
// open and that an army there goes hungry, and the war ended when China wore out. One corps in the empty province would
// have ended it that day.
import { vi } from 'vitest';
// (the war is fought on the whole world: the map is chosen as the rules load)
vi.hoisted(() => { Object.assign(globalThis as any, { TC_FAR: 1, TC_HOLD_ORDER: 1 }); });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { collapseTo, homeOf, removeCorps, storesEnd } from '../src/campaign/game';
import { lastBlow } from '../src/campaign/lastblow';
import { quietRowClass } from '../src/campaign/quiet';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import type { Front } from '../src/campaign/openground';
import { lastBlowRow } from '../unreal/TheaterCommand/Rules/moves-open';

const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => any> }).TC;
const SHIP: string[] = [];
for (const m of (readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string)
  .matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const war = (): Game => loadGame(TC.save().text)!;
interface Row { k: string; t: string; tip: string }
const row = (): Row | undefined => TC.view().todo.find((r: Row) => / ENDS (THE|A) WAR/.test(r.t));

describe('one march that ends a war', () => {
  let text = '';
  beforeAll(() => {
    // Japan as it stood that autumn: China without an army and with the country round Chengtu and the far west left to it, Chungking Japan's.
    TC.start({ human: 'JAP', seed: 5, view: 'grand', world: true, ship: SHIP });
    const g = war(), left = ['Chengtu', 'Kunming', 'Kiating', 'Mienyang', 'Sichang', 'Sikang', 'Sungpan', 'Tihwa'];
    for (const c of [...g.corps]) if (c.nat === 'CHN') removeCorps(g, c);
    for (const r of g.regions) if (homeOf(g, r) === 'CHN' && r.ctrl === 'CHN' && !left.includes(r.name)) r.ctrl = 'JAP';
    const c = g.corps.find((x) => x.nat === 'JAP' && !x.dead && x.kind === 'inf' && x.divs >= 1)!, at = g.byName['Chungking'];
    g.regions[c.reg].units = g.regions[c.reg].units.filter((u) => u !== c);
    c.reg = at.id; at.units.push(c); c.supplied = true;
    g.supplyDirty = true;
    text = saveGame(g);
  }, 60000);

  it('is read by the fall\'s own check, and changes nothing', () => {
    const g = loadGame(text)!, at = g.byName['Chengtu'], was = JSON.stringify(g.regions.map((r) => r.ctrl));
    expect(collapseTo(g, 'CHN', 'JAP')).toBeNull();
    expect(lastBlow(g, 'JAP', at.id)).toBe('CHN');
    expect(lastBlow(g, 'JAP', g.byName['Sikang'].id)).toBeNull();
    expect(lastBlow(g, 'JAP', g.byName['Tokyo'].id)).toBeNull();
    expect(lastBlow(g, 'JAP', g.byName['Paris'].id)).toBeNull();
    expect(JSON.stringify(g.regions.map((r) => r.ctrl))).toBe(was);
  });

  it('heads the open roads of the list, stops a run of quiet months, and has its button though no supplies follow', () => {
    TC.load(text);
    const g = war();
    expect(storesEnd(g, 'JAP', g.byName['Chengtu'])).toBe(true);
    expect(row()).toMatchObject({ k: 'page:moves', t: 'CHENGTU ENDS THE WAR WITH CHINA' });
    expect(row()!.tip).toContain('China gives up the moment it is yours, and your war with China is over. Click to open MOVE THE ARMY');
    expect(quietRowClass(row()!).id).toBe('last-blow');
    const ground = TC.page('moves').sections.find((x: { heading: string }) => x.heading.startsWith('OPEN GROUND')).rows[0];
    expect([ground.title.slice(0, 7), ground.lines[0]]).toEqual(['Chengtu', 'China gives up the moment it is yours, and your war with China is over.']);
    expect(TC.act(ground.buttons[0].act)).toMatchObject({ ok: true });
    expect(war().nations.CHN.alive).toBe(false);
    expect(war().nations.JAP.atWar).not.toContain('CHN');
    expect(row()).toBeUndefined();
  });

  it('is said too where the army beside it was told to hold its line', () => {
    TC.load(text);
    const at = war().byName['Chungking'].id;
    expect(TC.act(`posthold:${at}:1`)).toMatchObject({ ok: true });
    expect(row()).toMatchObject({ k: `siege:${at}`, t: 'CHENGTU ENDS THE WAR WITH CHINA' });
    expect(row()!.tip).toContain('Click to select that army, then right-click Chengtu.');
  });

  it('names the place of his next aim where two would do, so that the aim and the march are one row', () => {
    const g = loadGame(text)!, from = g.byName['Chungking'].id, [a, b] = ['Kunming', 'Chengtu'].map((n) => g.byName[n].id);
    const front = { goals: [a, b].map((to) => ({ to, from, go: [], ends: 'CHN' })), left: [] } as unknown as Front;
    delete g.flags['aim:open'];
    expect(lastBlowRow(g, front, () => [])!.place).toBe(a);
    g.flags['aim:open'] = 1; g.flags['aim:at'] = b;
    expect(lastBlowRow(g, front, () => [])).toMatchObject({ place: b, t: 'CHENGTU ENDS THE WAR WITH CHINA' });
    expect(lastBlowRow(g, { goals: [], left: [] } as unknown as Front, () => [{ to: a, from }, { to: b, from }])).toMatchObject({ place: b, k: `siege:${from}` });
  });
});
