// The picture steps of the seventh round's last piece (Tools/map_feel/feel7-peace.steps.txt): peace after the great war.
// Every sentence that file tells the Mac's reader to look for is asked of the rules here (see feel7-steps-r2), and every
// button it presses must be there. Beside it: what a peace signed in the middle of a month does to the war cabinet's directive.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
// (the saved war is of the whole world, as his game lays it)
vi.hoisted(() => { (globalThis as { TC_FAR?: unknown }).TC_FAR = 1; });
import { loadGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read('../unreal/TheaterCommand/Tools/map_feel/feel7-peace.steps.txt');
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
function load(): void { TC().load(read('../unreal/TheaterCommand/Tools/map_feel/feel7-peace-tur-aug1945.save.json')); TC().r2Ship(SHIP); }
const todo = (): { k: string; t: string; tip: string; tone?: number }[] => TC().view().todo;
interface Button { label: string; act: string; ok: boolean; danger?: boolean; tip?: string }
interface Row { nat: string; title: string; lines: string[]; buttons: Button[] }
interface Page { title: string; headline: string; top: Button[]; sections: { heading: string; rows: Row[] }[] }

const holder = (name: string): string => { const g = loadGame(TC().save().text)!; return g.regions[g.byName[name].id].ctrl; };

describe('peace after the great war: the picture steps say what the rules give', () => {
  it('has seven steps, each numbered above it', () => {
    expect(orders).toHaveLength(7);
    for (let i = 1; i <= 7; i++) expect(steps).toMatch(new RegExp(`^# ${String(i).padStart(3, '0')}: `, 'm'));
  });

  it('Turkey, August and September 1945', () => {
    expect(SHIP).toContain('afterwarrule');
    load();
    const [first] = todo();
    says(`in amber, ${first.t}.`);
    expect(first.tone).toBe(1);
    expect(todo().some((t) => t.k === 'page:peace')).toBe(false);
    expect(TC().view().round.bright).toBe(7); // (the button asks for a second press; four of the armies stand round Beirut, a town to surround)
    says('Seven armies have moves left');
    const turn = TC().endMonth();
    expect(turn.view.date).toBe('September 1945');
    says(`"${turn.month.bands[0].text}"`);
    expect(turn.month.bands[0].flags).toEqual(['UK']);
    expect(turn.announce).toHaveLength(1);
    says(`A banner ${turn.announce[0].title} may stand`);
    const offer = todo()[1];
    expect(offer.k).toBe('page:peace');
    says(`second in the list ${offer.t}.`);
    says(`"${offer.tip}"`);
    expect(orders).toContain(`press\t${offer.t}`);
    const talks: Page = TC().page('peace');
    says(`${talks.title}, "${talks.headline}"`);
    expect(talks.top).toHaveLength(1);
    const [all] = talks.top;
    expect([all.ok, all.danger]).toEqual([true, true]);
    // (All his wars at once are his last ones: the button says what peace does to his money, warpurse.ts.)
    expect(all.tip).toMatch(/It cannot be undone\. It would end your last war: /);
    says(`one red button ${all.label} (its hover ends "${all.tip!.split('It cannot be undone. ')[1]}")`);
    expect(orders).toContain(`press\t${all.label}`);
    const britain = talks.sections[0].rows.find((r) => r.nat === 'UK')!;
    // (Peace at a price, on in the ship list since 25 December 2026: the four dominions stand in Britain's row, and the
    // counts on the row, the headline and the button are still of the seven countries the war ends with. Peace talks in
    // every war, on since 26 December 2026: Nepal signs with Britain as well, the great power it fights beside.)
    expect(talks.sections[0].rows.map((r) => r.nat)).toEqual(['UK', 'FRA']);
    expect(britain.lines).toContain('Australia, Canada, South Africa, New Zealand and Nepal sign when Britain does.');
    expect([offer.t, talks.headline, all.label]).toEqual(['7 COUNTRIES WILL SIGN A PEACE', '7 of your enemies will sign if you ask.', 'MAKE PEACE WITH ALL 7']);
    for (const line of britain.lines.slice(-3)) says(`"${line}"`);
    says(`with a button ${britain.buttons[0].label}`);
    expect(['Sinai', 'Damascus'].map(holder)).toEqual(['TUR', 'TUR']);
    const done = TC().act(all.act, -1);
    expect(['Sinai', 'Damascus'].map(holder)).toEqual(['UK', 'FRA']);
    says(`Must say "${done.note}"`);
    const after: Page = TC().page('peace');
    says(`"${after.headline}"`);
    expect(after.sections.map((s) => s.heading)).toEqual(['TRUCES']);
    expect(after.sections[0].rows).toHaveLength(2);
    says(`"${after.sections[0].rows[0].lines[0].split('. ')[0]}."`);
    expect(todo().some((t) => t.k === 'page:peace' || /TOR/.test(t.t))).toBe(false);
  }, 240000);

  it('a peace signed in the middle of a month ends the directive to take a town from that country, there and then, at no cost', () => {
    load();
    const asked = todo().find((t) => t.k === 'page:cabinet')!;
    expect(asked.tip).toContain('wants Kermanshah taken from the United Kingdom');
    const trust = (): string => TC().page('cabinet').headline.split('·')[0].trim();
    const was = trust();
    expect(TC().act('parley:ask:all', -1).ok).toBe(true);
    expect(todo().some((t) => t.k === 'page:cabinet')).toBe(false);
    const said = JSON.parse(TC().save().text).headlines.map((h: { text: string }) => h.text) as string[];
    expect(said).toContain('The directive is withdrawn: Take Kermanshah. You are at peace with the country that holds the place, and the war cabinet will think again.');
    expect(trust()).toBe(was);
  }, 120000);
});
