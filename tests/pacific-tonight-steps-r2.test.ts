// Release 2: the Pacific's picture steps for the Mac (unreal/TheaterCommand/Tools/pacific_run/pacific-tonight.steps.txt),
// read in the cloud for what a Mac evening cannot afford to find out: a verb the step player does not know, a saved war
// that is not there, a place that is not on the whole-world map, a button whose words nobody wrote, a month ended on
// the wrong press count. What each scene SHOWS is read from the saved wars themselves by the thread's scenes script on
// every joined tree (Tools/pacific_run/TONIGHT.md); this file keeps the steps true to the game around them.
import { describe, expect, it } from 'vitest';
// @ts-ignore (node's own module: the test reads the step file and the sources from the tree)
import { existsSync, readFileSync, readdirSync } from 'node:fs';

const dir = 'unreal/TheaterCommand/Tools/pacific_run/';
const text = readFileSync(`${dir}pacific-tonight.steps.txt`, 'utf8') as string;
const sheet = readFileSync(`${dir}TONIGHT.md`, 'utf8') as string;
const player = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignStepPlayer.cpp', 'utf8') as string;
const lines = text.split('\n');
interface Step { n: number; verb: string; target: string; expect: string; note: string }
const steps: Step[] = [];
lines.forEach((l, i) => {
  if (!l.trim() || l.trim().startsWith('#')) return;
  const [verb, target = '', expect = ''] = l.split('\t');
  steps.push({ n: steps.length + 1, verb, target, expect, note: lines[i - 1] ?? '' });
});

describe('the Pacific\'s picture steps for the Mac', () => {
  it('every step has its numbered note right above it, counted as the step player counts', () => {
    expect(steps.length).toBe(75);
    for (const s of steps) expect(s.note.startsWith(`# ${String(s.n).padStart(3, '0')}: `), `step ${s.n}: ${s.note.slice(0, 40)}`).toBe(true);
    expect(text).toContain(`ONE launch, ${steps.length} steps`);
    expect(sheet).toContain(`ONE launch, ${steps.length} steps`);
  });

  it('uses only verbs and expectations the step player knows', () => {
    const verbs = new Set([...player.matchAll(/Verb == TEXT\("([a-z-]+)"\)/g)].map((m) => m[1]));
    for (const s of steps) expect(verbs.has(s.verb), `step ${s.n}: ${s.verb}`).toBe(true);
    for (const s of steps) expect(['', 'does', 'card'], `step ${s.n}: ${s.expect}`).toContain(s.expect);
    expect(player).toContain('Expect == TEXT("does")');
    expect(player).toContain('Expect.StartsWith(TEXT("card"))');
  });

  it('loads saved wars that are in the folder, each by a name the sheet unzips beside the step file, and the folder keeps no war that no step file loads or test reads', () => {
    const saves = (readdirSync(`${dir}saves/`) as string[]).filter((f) => f.endsWith('.json.gz')).map((f) => f.slice(0, -3)).sort();
    const loaded = steps.filter((s) => s.verb === 'load').map((s) => s.target);
    for (const f of loaded) expect(existsSync(`${dir}saves/${f}.gz`), f).toBe(true);
    expect(new Set(loaded).size).toBe(11);
    // (the folder is shared with the other step files beside this one, since 24 December the neighbour's demand at
    // Anything goes, anything-demand.steps.txt with four saved games: every war in it is loaded by one of them)
    const others = (readdirSync(dir) as string[]).filter((f) => f.endsWith('.steps.txt') && f !== 'pacific-tonight.steps.txt');
    const theirs = others.flatMap((f) => (readFileSync(`${dir}${f}`, 'utf8') as string).split('\n').filter((l) => l.startsWith('load\t')).map((l) => l.split('\t')[1]));
    for (const f of theirs) expect(existsSync(`${dir}saves/${f}.gz`), f).toBe(true);
    // (five wars of the playtests of 26 December are no picture's: a test reads each, and they stand here with the others)
    const read = [['usa-1944-07-one-march-from-tokyo.json', 'tests/way-over-waves-r2.test.ts'], ['jap-1940-09-no-supplies.json', 'tests/back-to-supplies-r2.test.ts'], ['usa-1942-03-no-front-of-its-own.json', 'tests/way-before-ally-r2.test.ts'], ['jap-1941-12-plan-goes-on.json', 'tests/plan-landings-r2.test.ts'], ['jap-1942-03-hong-kong-stands.json', 'tests/plan-landings-r2.test.ts'], ['jap-1940-01-shanghai-bare.json', 'tests/hold-what-you-took-r2.test.ts'], ['jap-1941-09-chungking-not-shut-in.json', 'tests/close-the-ring-r2.test.ts']];
    for (const [f, by] of read) expect(readFileSync(by, 'utf8') as string, f).toContain(f.replace('.json', ''));
    expect([...new Set([...loaded, ...theirs, ...read.map(([f]) => f)])].sort()).toEqual(saves);
    expect(sheet).toContain('for f in "$P"/Tools/pacific_run/saves/*.json.gz; do gunzip -kc "$f" > "$W/steps/$(basename "${f%.gz}")"; done');
  });

  it('looks only at places that are on the whole-world map', () => {
    const names = new Set((JSON.parse(readFileSync('src/generated/world-whole.json', 'utf8') as string) as { regions: { name: string }[] }).regions.map((r) => r.name));
    const looks = steps.filter((s) => s.verb === 'look-at' || s.verb === 'pan-zoom' || s.verb === 'order-province');
    expect(looks.length).toBeGreaterThan(12);
    for (const s of looks) expect(names.has(s.target.replace(/ (near|middle|far)$/, '')), `step ${s.n}: ${s.target}`).toBe(true);
  });

  it('presses only buttons whose words the game holds', () => {
    const held = ['data/campaign/parley.json', 'data/campaign/roads.json', 'data/campaign/wider.json', 'data/campaign/takenheld.json', 'data/campaign/commoncause.json',
      'src/campaign/parley.ts', 'src/campaign/roads.ts', 'src/campaign/wider.ts', 'src/campaign/takenheld.ts', 'src/campaign/commoncause.ts', 'unreal/TheaterCommand/Rules/campaign-bridge.ts',
      'unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp', 'unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignHUD.cpp'].filter((f) => existsSync(f)).map((f) => readFileSync(f, 'utf8') as string).join('\n').toUpperCase();
    const presses = steps.filter((s) => s.verb === 'press');
    expect(presses.length).toBe(9);
    // (a to-do row counts what it names, and the Allies' row opens with the side's own name: its words are read without either)
    for (const s of presses) expect(held.includes(s.target.replace(/^\d+ /, '').replace(/^THE ALLIES /, '').toUpperCase()), `step ${s.n}: ${s.target}`).toBe(true);
  });

  it('lights BY SEA before it asks for a landing', () => {
    // (The Mac, 24 December 2026: the Wake scene never opened its card. The tray's BY SEA switch decides whether a
    // right-click on a province asks for a march or a landing, CampaignHUD.cpp OrderButton "BY SEA" and the
    // controller's ToggleSea; the step file had gone from the division straight to the province.)
    const hud = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignHUD.cpp', 'utf8') as string;
    expect(hud).toContain('OrderButton(TEXT("BY SEA"), Army.bBySea');
    const landings = steps.filter((s) => s.verb === 'order-province' && s.expect === 'card' && /Land at /.test(s.note));
    expect(landings.length).toBeGreaterThan(0);
    for (const s of landings) {
      // (between the button and the order the camera may go and look at the coasts it lights; and the same place may be
      // asked for once by land before it, for the note that names the button)
      const before = steps.slice(0, s.n - 1).filter((x) => x.verb !== 'look-at' && !(x.verb === 'order-province' && x.target === s.target && x.expect === '')).slice(-2);
      expect(before[1].verb === 'press' && before[1].target === 'BY SEA' && before[1].expect === 'does', `step ${s.n}`).toBe(true);
      expect(before[0].verb, `step ${s.n}`).toBe('select-unit');
    }
  });

  it('ends a month on the press count its own note gives, and times six month ends', () => {
    const ends = steps.filter((s) => s.verb === 'end-month');
    const closing = ends.filter((s) => s.expect === 'does');
    expect(closing.length).toBe(8);
    expect(closing.filter((s) => /MONTH-END TIME \d of 6/.test(s.note)).length).toBe(6);
    // (a first press that only shows the nudge expects nothing, says so, and is followed at once by the press that ends the month)
    for (const s of ends.filter((e) => e.expect === '')) {
      expect(s.note, `step ${s.n}`).toMatch(/wait/);
      expect(steps[s.n].verb === 'end-month' && steps[s.n].expect === 'does', `step ${s.n}`).toBe(true);
    }
    for (const s of closing.filter((e) => /ONE press/.test(e.note))) expect(steps[s.n - 2].verb, `step ${s.n}`).not.toBe('end-month');
  });

  it('the sheet names the rows as the ship list ships them', () => {
    const ship = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', 'utf8') as string;
    const on = (id: string): boolean => new RegExp(`\\{ TEXT\\("${id}"\\), EKind::CampaignRule, TEXT\\(""\\), TEXT\\(""\\), TEXT\\("${id}rule"\\), true,`).test(ship);
    for (const id of ['parley', 'shorefree', 'takenheld', 'roused', 'roads', 'berths', 'exile', 'wider']) { expect(on(id), id).toBe(true); expect(sheet).toMatch(new RegExp(`\\| \`${id}\` [^|]+\\| (\\*\\*)?ON`)); }
  });
});
