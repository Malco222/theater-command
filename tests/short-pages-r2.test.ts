// Release 2: a page of the campaign opens short, and the rest of it waits behind a button (Rules/short-pages.ts, row
// shortpages, tc.UI.ShortPages).
//
// Brian, 26 December 2026: "make it fun and easy to play and UI, make it smoother, faster, and cleaner to play". In the
// saved wars below SEA CROSSINGS opened with 7,000 words, THE SECRET SERVICE with 1,800, YOUR STAFF with 1,500.
//
// 1. Without the switch every page is what it was, and has no button of this kind.
// 2. With it no page is long, and nothing is lost: with every one of its doors open a page says every sentence and has
//    every button that it has whole.
// 3. What presses is never put away: a row's red warning, a line in green, amber or red, the buttons at the page's head.
// 4. A door opens at one press and shuts at the next, on that page alone, and the war itself does not change.
// 5. In the 3D game the page keeps its place, and the ship list's row waits for his yes.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: unknown }).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Button { label: string; act: string; ok: boolean; tip: string }
interface Row { title: string; alarm?: string; lines: string[]; tones?: string[]; buttons: Button[] }
interface Page { ok: boolean; id: string; title: string; headline: string; note: string; top: Button[]; sections: { heading: string; text: string; rows: Row[] }[] }
type Call = (...a: unknown[]) => unknown;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const file = (path: string): string => readFileSync(path, 'utf8') as string;
const page = (id: string, short: boolean): Page => TC.page(id, -1, short) as Page;
const words = (t: string): number => t.split(/\s+/).filter((w) => /[\p{L}\p{N}]/u.test(w)).length;
const size = (p: Page): number => words(p.note) + p.sections.reduce((n, s) => n + words(s.heading) + words(s.text) + s.rows.reduce((m, r) => m + words(r.title) + words(r.alarm ?? '') + r.lines.reduce((k, l) => k + words(l), 0), 0), 0);
/** The page's own doors: a button that asks for this page with a part of it named. */
const isDoor = (b: Button, id: string): boolean => b.act.startsWith(`open:${id}~`);
const doors = (p: Page): Button[] => p.sections.flatMap((s) => s.rows.flatMap((r) => r.buttons)).filter((b) => isDoor(b, p.id));
const OPENS = /^(LESS|SHOW FEWER|PUT IT AWAY|PUT THE OTHERS AWAY)$/;
const go = (b: Button): Page => page(b.act.slice(5), true);
/** Every door on the page opened, one after another, as a player who wants to read it all presses them. */
function openAll(id: string): Page {
  let p = page(id, true);
  for (let guard = 0; guard < 400; guard++) {
    const next = doors(p).find((b) => !OPENS.test(b.label));
    if (!next) return p;
    p = go(next);
  }
  throw new Error(`${id}: its doors never end`);
}
function shutAll(id: string): Page {
  let p = page(id, true);
  for (let guard = 0; guard < 400; guard++) {
    const next = doors(p).find((b) => OPENS.test(b.label));
    if (!next) return p;
    p = go(next);
  }
  throw new Error(`${id}: its doors never shut`);
}
const allText = (p: Page): string => [p.note, ...p.sections.flatMap((s) => [s.heading, s.text, ...s.rows.flatMap((r) => [r.title, r.alarm ?? '', ...r.lines])])].join('\n');
const sentences = (p: Page): string[] => allText(p).split(/\n|(?<=[.!?])\s+(?=[\p{Lu}\d])/u).map((x) => x.trim()).filter(Boolean);
const acts = (p: Page): string[] => [...p.top, ...p.sections.flatMap((s) => s.rows.flatMap((r) => r.buttons))].filter((b) => !isDoor(b, p.id)).map((b) => `${b.label}|${b.act}|${b.ok}`).sort();

const FEEL = 'unreal/TheaterCommand/Tools/map_feel/';
const WARS = [['Britain, April 1942', 'feel7-far-uk-apr1942'], ['Germany, February 1941', 'feel7-far-ger-feb1941'], ['Belgium in the Congo, August 1940', 'feel7-far-bel-aug1940']] as const;
const DRAWN = ['home', 'reports']; // (the BUILD board and the month's card: the 3D game draws them itself)

describe.each(WARS)('%s', (_, save) => {
  let ids: string[] = [];
  const load = (): string[] => { TC.load(file(`${FEEL}${save}.save.json`)); ids = [...new Set([...(TC.view() as { pages: { id: string }[] }).pages.map((p) => p.id), 'staff', 'moves', 'forces', 'towns', 'repairs', 'spies', 'spyreport', 'cabinet', 'goals', 'oil', 'supplies', 'lorries', 'crossings', 'peace', 'men', 'trade'])].filter((id) => page(id, false).ok); return ids; };

  it('without the switch no page has a door of this kind, and the drawn ones never have', () => {
    for (const id of load()) expect(JSON.stringify(page(id, false)), id).not.toContain(`open:${id}~`);
    for (const id of DRAWN) if (page(id, false).ok) expect(JSON.stringify(page(id, true)), id).toBe(JSON.stringify(page(id, false)));
  }, 60_000);

  it('no page opens with more than 1,000 words, and together they are less than half as long', () => {
    let short = 0, whole = 0;
    for (const id of ids.filter((x) => !DRAWN.includes(x))) {
      const a = size(page(id, true)), b = size(page(id, false));
      expect(a, id).toBeLessThanOrEqual(1000);
      // (a page that was short already may gain the words of a button, and no more)
      expect(a, id).toBeLessThanOrEqual(b + 6);
      short += a; whole += b;
    }
    expect(short * 2).toBeLessThan(whole);
  }, 60_000);

  // (The screens' check, 26 December 2026: "2 of 3 done, decided at the end of December 1945 (24 months left)" is the last
  // line of a campaign's text, and it waited behind HOW IT WORKS.)
  it('GOALS says how far each campaign is as it opens', () => {
    const at = (p: Page): string[] => p.sections.filter((s) => /CAMPAIGN/.test(s.heading)).map((s) => s.text);
    const whole = at(page('goals', false));
    expect(whole.length).toBeGreaterThan(1);
    expect(at(page('goals', true))).toEqual(whole);
  }, 60_000);

  it('what presses stays: every warning in red under a row that shows, every line in a color, and the page\'s own buttons', () => {
    for (const id of ids.filter((x) => !DRAWN.includes(x))) {
      const a = page(id, true), b = page(id, false);
      expect(a.top, id).toEqual(b.top);
      expect([a.title, a.headline], id).toEqual([b.title, b.headline]);
      for (const s of a.sections) for (const r of s.rows.filter((x) => x.title)) {
        const was = b.sections.flatMap((x) => x.rows).filter((x) => x.title === r.title);
        if (!was.length) continue; // (a text's own heading under HOW IT WORKS)
        expect(was.some((w) => w.alarm === r.alarm), `${id}: ${r.title}`).toBe(true);
        const color = (x: Row): string[] => x.lines.filter((_l, k) => ['green', 'amber', 'red'].includes(x.tones?.[k] ?? ''));
        expect(was.some((w) => color(w).every((l) => r.lines.includes(l))), `${id}: ${r.title}`).toBe(true);
        // (a line keeps its own color)
        r.lines.forEach((l, k) => expect(was.some((w) => (w.tones?.[w.lines.indexOf(l)] ?? '') === (r.tones?.[k] ?? '')), `${id}: ${l}`).toBe(true));
      }
      // (every army in danger is on the FORCES page as it opens; only SEA CROSSINGS keeps a red word behind SHOW ALL)
      if (id !== 'crossings') for (const s of b.sections) for (const r of s.rows) if (r.alarm) expect(allText(a), `${id}: ${r.title}`).toContain(r.alarm);
    }
  }, 60_000);

  it('nothing is lost: with its doors open a page says every sentence and has every button, and shut it is as it opened', () => {
    const before = (TC.save() as { text: string }).text;
    for (const id of ids.filter((x) => !DRAWN.includes(x))) {
      const first = JSON.stringify(page(id, true)), whole = page(id, false), open = openAll(id);
      const says = sentences(open);
      for (const line of sentences(whole)) expect(says.some((x) => x.includes(line)), `${id}: ${line}`).toBe(true);
      expect(acts(open), id).toEqual(acts(whole));
      expect(JSON.stringify(shutAll(id)), id).toBe(first);
    }
    expect((TC.save() as { text: string }).text).toBe(before);
  }, 120_000);
});

describe('one page, read closely: YOUR STAFF', () => {
  it('says where he plays and where the dial stands, and one press shows the other choices', () => {
    TC.load(file(`${FEEL}${WARS[2][1]}.save.json`));
    shutAll('staff');
    const p = page('staff', true), dial = p.sections.find((s) => s.heading.startsWith('THE HISTORY DIAL'))!;
    expect(dial.rows.length).toBe(1);
    expect(dial.rows[0].title).toContain('where it stands');
    const turn = dial.rows[0].buttons.find((b) => b.label === 'TURN THE DIAL')!;
    expect(turn.act).toBe('open:staff~part.the-history-dial');
    const open = go(turn), all = open.sections.find((s) => s.heading.startsWith('THE HISTORY DIAL'))!;
    expect(open.id).toBe('staff');
    expect(all.rows.length).toBe(page('staff', false).sections.find((s) => s.heading.startsWith('THE HISTORY DIAL'))!.rows.length);
    // (it stays open when he comes back to the page, and the other page's parts are not touched)
    expect(page('staff', true)).toEqual(open);
    expect(page('spies', true).sections.some((s) => s.heading === 'HOW IT WORKS')).toBe(true);
    const shut = all.rows.flatMap((r) => r.buttons).find((b) => b.label === 'PUT THE OTHERS AWAY')!;
    expect(go(shut)).toEqual(p);
  });

  it('a page asked for with nothing after the ~ is the whole page, and opens nothing', () => {
    const p = page('staff', true);
    expect(page('staff~', true)).toEqual(page('staff', false));
    expect(page('staff', true)).toEqual(p);
  });
});

describe('the plain words of YOUR FORCES', () => {
  it('one carrier is a carrier, and an airfield without bombers does not count them', () => {
    TC.load(file(`${FEEL}${WARS[0][1]}.save.json`));
    const text = allText(page('forces', false));
    expect(text).toContain('9 battleships, 1 carrier, 6 cruisers, 27 destroyers.');
    expect(text).toContain('4 air groups: 665 fighters.');
    expect(text).not.toMatch(/\b1 (battleships|carriers|cruisers|destroyers|submarines)\b|\b0 (fighters|bombers)\b/);
  });
});

describe('the 3D game', () => {
  const S = 'unreal/TheaterCommand/Source/TheaterCommand/';
  const session = file(`${S}Campaign/CampaignSession.cpp`), pc = file(`${S}Campaign/CampaignPlayerController.cpp`), ship = file(`${S}Release2Ship.cpp`);
  it('asks for a page short where the switch is on, on both of its threads', () => {
    const args = session.slice(session.indexOf('FString RoomArgs('), session.indexOf('FString RoomArgs(') + 500);
    expect(args).toContain('FCampaignSession::ArePagesShort()');
    // (The switch is read in one place, since the page's panel asks for it too: how tall it stands goes by it.)
    const asked = session.slice(session.indexOf('bool FCampaignSession::ArePagesShort('), session.indexOf('bool FCampaignSession::ArePagesShort(') + 300);
    expect(asked).toContain('TEXT("TheaterShortPages")');
    expect(asked).toContain('CVarShortPages.GetValueOnAnyThread() != 0');
    expect(args).toContain('TEXT("[%s,%d,true]")');
    expect(session.match(/TEXT\("page"\), RoomArgs\(/g)!.length).toBe(2);
    expect(session).not.toMatch(/TEXT\("page"\), PageArgs\(/);
  });
  it('knows the page by its own name whatever part of it was asked for, so it keeps its place and Esc has no step to take back', () => {
    expect(session).toContain("Out.Id = Id.FindChar(TEXT('~'), Part) ? Id.Left(Part) : Id;");
    const at = pc.indexOf("const FString Into = Asked.FindChar(TEXT('~'), Part) ? Asked.Left(Part) : Asked;");
    expect(at).toBeGreaterThan(0);
    expect(pc.slice(at, at + 480)).toContain('Page = Session->Page(Asked, PageRegion(Into));');
    expect(pc.slice(at, at + 480)).toContain('Page.Place = PlaceAfter(Left, Into);');
    // (its own look for a seller of fighters reads the whole page, not the part that shows)
    expect(pc).toContain('Session->Page(TEXT("abroad~"), INDEX_NONE)');
  });
  it('has a row of its own under OPTIONS, on by the choice of 26 December 2026', () => {
    expect(ship).toMatch(/\{ TEXT\("shortpages"\), EKind::Variable, TEXT\("Map: short pages, the rest behind MORE"\), TEXT\("[^"]+"\), TEXT\("tc\.UI\.ShortPages"\), true,/);
    expect(file(`${S}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("r2:shortpages"), TEXT("screen") }');
  });
});
