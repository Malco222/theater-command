// The landings of the southern army of a player's Japan (Rules/moves-plan.ts, src/campaign/seafirst.ts). The newcomer's night
// playtest of 26 December 2026: with war declared, no page had a button for a single landing its ten forces were gathered for.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own modules, as the other tests take them
import { readFileSync } from 'node:fs';
// @ts-ignore
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { atSea } from '../src/campaign/navy';
import { NIGHT } from '../src/campaign/nightpresses';
import { fleetsFor } from '../src/campaign/seafirst';
import { quietRowClass } from '../src/campaign/quiet';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

const TC = (globalThis as any).TC, SECTION = /^THE SOUTHERN ARMY/;
const load = (name: string): void => { TC.load(gunzipSync(readFileSync(`unreal/TheaterCommand/Tools/pacific_run/saves/${name}.json.gz`)).toString()); };
const open = (): void => load('jap-1940-03-southern-army-gathered');
const war = (): void => { open(); for (const n of ['UK', 'USA']) TC.declare(n); };
const game = (): Game => loadGame(TC.save().text)!;
const rows = (): any[] => TC.page('moves').sections.find((x: any) => SECTION.test(x.heading))?.rows ?? [];
const todo = (): any => TC.view().todo.find((r: any) => / OF YOUR PLAN CAN SAIL$/.test(r.t));

describe('the landings of the southern army', () => {
  it('none is offered at peace, and each has a row and a button once war is declared', () => {
    open();
    expect(rows()).toEqual([]);
    expect(todo()).toBeUndefined();
    war();
    const all = rows();
    expect(all.length).toBeGreaterThan(3);
    for (const r of all) expect(r.buttons.some((b: any) => /^(LAND|SEND) \d+ CORPS$/.test(b.label) && b.act.startsWith('strike:p'))).toBe(true);
    expect(all.filter((r) => /^LAND /.test(r.buttons[0].label) || /first$/.test(r.title)).length).toBeGreaterThan(3);
    const row = todo();
    expect(row.t.startsWith(`${all.length} `)).toBe(true);
    expect(quietRowClass(row).id).toBe('planned');
    // A beach out of his sight gives nothing away about who holds it.
    for (const r of all.filter((x) => /not in your sight$/.test(x.title))) expect(r.lines.join(' ')).not.toMatch(/against \d+ there|likely to cost/);
    // And no beach of the plan stands a second time on the list of shores.
    const names = all.map((r) => r.title.split('  ')[0]), shores = TC.page('moves').sections.find((x: any) => x.heading.startsWith('SHORES YOU COULD'))?.rows ?? [];
    expect(shores.filter((r: any) => names.includes(r.title.split('  ')[0]))).toEqual([]);
  }, 120000);

  it('a press lands that force and takes its row away', () => {
    war();
    const row = rows().find((r) => r.buttons[0].act.startsWith('strike:p')), act = row.buttons[0].act, name = row.title.split('  ')[0], n = rows().length;
    const did = TC.act(act);
    expect(did.ok).toBe(true);
    expect(did.note).toContain(`The landing at ${name} `);
    expect(rows().length).toBeLessThan(n);
    expect(TC.act(act).ok).toBe(false);
  }, 120000);

  it('where the enemy could close the sea the fleet comes first, and one that feeds a beach is not sent on', () => {
    war();
    const row = rows().find((r) => r.buttons[0].act.startsWith('moves:fleet:'));
    expect(row.title).toMatch(/send a fleet first$/);
    const [, , sea, to] = row.buttons[0].act.split(':'), name = row.title.split('  ')[0];
    expect(TC.act(row.buttons[0].act).ok).toBe(true);
    const land = rows().find((r) => r.title.startsWith(name)).buttons[0];
    expect(land.act).toMatch(new RegExp(`^strike:p\\d+\\.${to}$`));
    const did = TC.act(land.act);
    expect(did.note).toContain('has succeeded');
    const g = game(), f = g.fleets.find((x) => x.nat === 'JAP' && atSea(x) && x.zone === Number(sea))!;
    for (const z of g.seas[Number(sea)].adj) expect(fleetsFor(g, 'JAP', z).map((x) => x.f.id)).not.toContain(f.id);
  }, 120000);

  it('once the first beaches are his the plan goes on: the next landings, and the tanks and guns that follow ashore', () => {
    load('jap-1941-12-plan-goes-on');
    const all = rows(), of = (name: string): any => all.find((r) => r.title.startsWith(name));
    for (const name of ['Tarakan', 'Rabaul']) { expect(of(name).lines[0]).toMatch(/their next landing in the plan\.$/); expect(of(name).buttons[0].label).toBe('LAND 1 CORPS'); }
    const behind = of('Lingayen');
    expect(behind.title).toMatch(/the troops behind the landing$/);
    expect(behind.lines[0]).toContain('4th Tank Regiment');
    const at = game().byName['Lingayen'].id, before = game().corps.filter((c) => c.nat === 'JAP' && !c.dead && c.reg === at).length;
    expect(TC.act(behind.buttons[0].act).ok).toBe(true);
    expect(game().corps.filter((c) => c.nat === 'JAP' && !c.dead && c.reg === at).length).toBeGreaterThan(before);
    // The 200 men left of the force for Wake are not offered for it again: the section says that they wait for men.
    expect(of('Wake')).toBeUndefined();
    expect(TC.page('moves').sections.find((x: any) => SECTION.test(x.heading)).text).toContain('has lost too many men to land');
  }, 120000);

  it('the regiments for Hong Kong are sent there by road, and the attack stands on the list', () => {
    load('jap-1942-03-hong-kong-stands');
    const row = rows().find((r) => r.title.startsWith('Hong Kong')), attack = (): any => TC.page('moves').sections.find((x: any) => x.heading.startsWith('ATTACKS WORTH'))?.rows.find((r: any) => r.title.startsWith('Hong Kong'));
    expect(row.title).toMatch(/by land from Tungkun$/);
    expect(attack()).toBeUndefined();
    expect(TC.act(row.buttons[0].act).ok).toBe(true);
    expect(rows().some((r) => r.title.startsWith('Hong Kong'))).toBe(false);
    expect(attack()).toBeDefined();
    // A town of his campaign across the sea says that it is one.
    const shores = TC.page('moves').sections.find((x: any) => x.heading.startsWith('SHORES YOU COULD')), oil = shores.rows.find((r: any) => r.title.startsWith('Palembang'));
    expect(oil.lines.join(' ')).toContain('Your short campaign asks for it.');
    // And one he cannot see is the first of those the page names.
    expect(shores.text).toMatch(/You cannot see what stands at \d+ more shores in reach: (Saipan|Batavia)/);
  }, 120000);

  it('its line in nightpresses.json takes it all away', () => {
    war();
    NIGHT.planned = false;
    try { expect(rows()).toEqual([]); expect(TC.view().todo.some((r: any) => / OF YOUR PLAN CAN SAIL$/.test(r.t))).toBe(false); } finally { NIGHT.planned = true; }
  }, 120000);
});
