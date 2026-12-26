/**
 * A unit's name on the screen stands without the historian's note in brackets: "11th African Division", not "11th African
 * Division (the 1st African until November 1940)", which told a sandbox war what month the record renamed it
 * (src/campaign/unitnotes.ts, 25 December 2026). The rules and the saves keep the whole name.
 */
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync, readdirSync } from 'node:fs';
import { describe, expect, it, vi } from 'vitest';
// (the saved war is of the whole world, as his game lays it)
vi.hoisted(() => { (globalThis as { TC_FAR?: unknown }).TC_FAR = 1; });
import notes from '../data/campaign/unitnotes.json';
import { nameSaid } from '../src/campaign/unitnotes';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const TC = (globalThis as unknown as { TC: Record<string, (...a: any[]) => any> }).TC;
const DATA = new URL('../data/campaign/', import.meta.url);
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;

/** Every text in the campaign's data that names a unit with a note behind it. */
const named = (): string[] => {
  const out = new Set<string>();
  const walk = (x: unknown): void => {
    if (typeof x === 'string') { if (/^[^()]{3,70} \([^()]+\)$/.test(x)) out.add(x); } else if (Array.isArray(x)) x.forEach(walk);
    else if (x && typeof x === 'object') for (const [k, y] of Object.entries(x)) if (!k.startsWith('_')) walk(y);
  };
  for (const f of readdirSync(DATA) as string[]) if (f.endsWith('.json')) walk(JSON.parse(read(`../data/campaign/${f}`)));
  return [...out];
};

describe("a unit's name on the screen", () => {
  it('leaves out the note, in a name and in a sentence', () => {
    expect(nameSaid('11th African Division (the 1st African until November 1940)')).toBe('11th African Division');
    expect(nameSaid('Nothing holds Marsabit, beside 11th African Division (the 1st African until November 1940) at Garissa: no army.'))
      .toBe('Nothing holds Marsabit, beside 11th African Division at Garissa: no army.');
  });

  it('keeps what tells two units apart, and every other bracket', () => {
    for (const x of ['12th Army (62nd Division)', 'Sudan Defence Force (the Equatorial Corps)', 'market hall at Delhi (price back in 13 months)', 'It holds (until March 1943).']) expect(nameSaid(x)).toBe(x);
  });

  it('knows every unit in the data whose note carries a year, and no note that is gone', () => {
    const all = named().filter((x) => /Division|Brigade|Army|air |Task Force|Corps/.test(x));
    expect(all.filter((x) => /(?:until|from|since|August|July) [^()]*19\d\d\)$/.test(x) && nameSaid(x) === x)).toEqual([]);
    expect(notes.notes.filter((n) => !all.concat(named()).some((x) => x.endsWith(` (${n})`)))).toEqual([]);
  });

  it('never makes two units of one country the same by it', () => {
    const short = new Map<string, Set<string>>();
    for (const x of named()) if (nameSaid(x) !== x) short.set(nameSaid(x), (short.get(nameSaid(x)) ?? new Set()).add(x));
    // (The 1st Tank Division is one division, written with the regiments it left behind at two dates.)
    expect([...short].filter(([, xs]) => xs.size > 1).map(([n]) => n)).toEqual(['1st Tank Division']);
  });

  it("stands so on the map, in a saved war of Britain's, and the save keeps the whole name", () => {
    const text = read('../unreal/TheaterCommand/Tools/map_feel/feel7-far-uk-apr1942.save.json');
    TC.load(text);
    const corps = (TC.view().corps as { name: string }[]).map((c) => c.name);
    expect(corps).toContain('12th African Division');
    expect(corps.filter((n) => /19\d\d\)/.test(n))).toEqual([]);
    expect(TC.save().text).toContain('12th African Division (the 2nd African until November 1940)');
  }, 120000);
});
