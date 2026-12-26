// Peace after the great war (release 2, src/campaign/parley.ts 'Once the great war is over'; 25 December 2026, built
// switched off and on since Brian's pick of that day). The small countries' playtest of that day, find 13: the war between the alliances was decided, and a
// Turkey at war with Britain, France and five more had no way to end it. With the switch on, every country the player
// still fights signs from then on: it wants back the ground he took from it and hands back what it took from him; where
// it holds more of his than he of its, or has taken nothing from him for half a year, each side keeps what it holds; a
// war begun since waits for that half year. Here, on Europe's chart: when it reads, each of the terms and what the
// signing does, one press for all of them, the month's news and the offers, the room and the chief's list, the truce,
// great powers at war again, the last act, and that with the switch off nothing is written, read or said.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { startDomination, warDecided } from '../src/campaign/domination';
import { atWar, capitulate, capture, createGame, declareWar, removeCorps, setWar } from '../src/campaign/game';
import {
  PARLEY, afterOn, afterSet, parleyAccept, parleyAll, parleyAsk, parleyAskAll, parleyCard, parleyFoes, parleyHas, parleyMonth, parleyOffer, parleyOn, parleySigns, parleyView, setAfterWar, setParley, truceBars, truceLeft,
} from '../src/campaign/parley';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game, Region } from '../src/campaign/types';

interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { title: string; headline: string; note: string; top?: Button[]; sections: { heading: string; rows: { nat: string; title: string; lines: string[]; buttons: Button[] }[] }[] }
interface View { afterWar?: boolean; pages: { id: string }[]; todo?: { k: string; t: string; tip: string }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; view(): View; page(id: string): Page; r2Ship(a: string[]): unknown; act(a: string): { ok: boolean; note: string } } }).TC;
const QUIET = PARLEY.after.quiet, T = PARLEY.after.says;

/** Turkey's player in the campaign's first month, at war with Britain and France, whose own war with Germany goes on. */
function turkey(): Game {
  const g = startOpen(createGame(3, 'TUR'), true);
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  for (const e of ['UK', 'FRA']) { setWar(g, 'TUR', e); g.flags[`war:${e}:TUR`] = g.turn; }
  g.turn += 5;
  return g;
}
/** Germany falls: no great power is at war with another any more. */
const over = (g: Game): Game => { capitulate(g, 'GER', 'UK'); return g; };
function take(g: Game, r: Region, by: string): void {
  for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== by) removeCorps(g, c);
  capture(g, r, by);
  r.since = g.turn;
}
/** A country's own provinces with no seat of government, its richest first. */
const own = (g: Game, nat: string): Region[] => g.regions.filter((r) => r.owner === nat && r.ctrl === nat && g.nations[nat].capital !== r.id).sort((a, b) => b.vp - a.vp || a.id - b.id);
const opening = (g: Game, n = 1): void => { for (let i = 0; i < n; i++) { g.turn++; parleyMonth(g); } };
const news = (g: Game): string[] => g.headlines.filter((h) => h.turn === g.turn && /peace|truce|ground|terms|great war|great powers/i.test(`${h.head ?? ''} ${h.text}`)).map((h) => `${h.head}: ${h.text}`);
const lines = (g: Game, y: string): string => parleyCard(g, y)!.lines.join(' ');

describe('when it reads', () => {
  it('from the month the war between the alliances is decided, with the switch on, and never before', () => {
    const g = turkey();
    expect(warDecided(g)).toBeNull();
    expect(setAfterWar(g, true)).toBe(true);
    expect(afterSet(g)).toBe(true);
    expect(afterOn(g)).toBe(false);
    expect(parleyFoes(g)).toEqual([]);
    expect(parleyView(g)).toBeNull();
    expect(parleyAsk(g, 'UK')).toMatchObject({ ok: false });
    opening(g);
    expect(news(g)).toEqual([]);
    over(g);
    expect(warDecided(g)).not.toBeNull();
    opening(g);
    expect(g.flags['parley:after']).toBe(g.turn);
    expect(afterOn(g)).toBe(true);
    expect(parleyFoes(g).sort()).toEqual(['FRA', 'UK']);
    expect(parleySigns(g, 'UK')).toBe(true);
  });

  it('with the switch off nothing is written, read or said: the same save, month after month', () => {
    const text = saveGame(over(turkey())), g = loadGame(text)!, h = loadGame(text)!;
    opening(g, 8);
    h.turn += 8;
    expect(saveGame(g)).toBe(saveGame(h));
    expect(parleyOn(g)).toBe(false);
    expect(parleyHas(g)).toBe(false);
    expect(parleyAll(g)).toEqual([]);
    expect(parleyCard(g, 'UK')).toBeNull();
    // ...and on and off again leaves no trace either
    const was = saveGame(g);
    const told = g.flags.newsweek;
    setAfterWar(g, true); parleyMonth(g);
    g.headlines.pop(); g.flags.newsweek = told; // (the news it told, and the week it was told in)
    expect(parleyOffer(g, 'UK')).toBe(true);
    setAfterWar(g, false);
    expect(saveGame(g)).toBe(was);
  });

  it('Peace by asking is not switched on by it, nor off', () => {
    const g = over(turkey());
    setAfterWar(g, true);
    expect(g.flags.parley).toBeUndefined();
    setParley(g, true);
    setAfterWar(g, false);
    expect(g.flags.parley).toBe(1);
  });
});

describe('the terms', () => {
  it('it wants back what he took from it: signed, that ground goes home and nothing else moves', () => {
    const g = over(turkey()), [a, b] = own(g, 'UK');
    take(g, a, 'TUR'); take(g, b, 'TUR');
    setAfterWar(g, true);
    opening(g);
    const c = parleyCard(g, 'UK')!;
    expect(c.signs).toBe(true);
    expect(c.lines).toContain(`You would hand back ${[a.name, b.name].sort((x, y) => (g.byName[y].vp - g.byName[x].vp) || (x < y ? -1 : 1)).join(' and ')}.`);
    expect(c.lines.join(' ')).toMatch(/Hold on for \d more months without losing ground/);
    const mine = g.regions.filter((r) => r.ctrl === 'TUR').length, r = parleyAsk(g, 'UK');
    expect(r.ok).toBe(true);
    expect(r.said).toMatch(/^Turkey makes peace with Britain and hands back /);
    expect([a.ctrl, b.ctrl, a.owner, b.owner]).toEqual(['UK', 'UK', 'UK', 'UK']);
    expect(g.regions.filter((x) => x.ctrl === 'TUR').length).toBe(mine - 2);
    expect(atWar(g, 'TUR', 'UK')).toBe(false);
    expect(atWar(g, 'TUR', 'FRA')).toBe(true);
    expect(truceLeft(g, 'TUR', 'UK')).toBe(PARLEY.truce);
    expect(truceBars(g, 'UK', 'TUR')).toBe(true);
  });

  it('half a year in which its side takes nothing from him: then the ground is his, and the news says so once', () => {
    const g = over(turkey()), [a] = own(g, 'UK');
    take(g, a, 'TUR');
    setAfterWar(g, true);
    opening(g);
    expect(news(g).filter((x) => x.startsWith(T.openHead))).toHaveLength(1);
    opening(g, QUIET - 2);
    expect(lines(g, 'UK')).toContain('Hold on for one more month');
    expect(lines(g, 'UK')).toContain('You would hand back');
    opening(g);
    expect(news(g).filter((x) => x.startsWith(T.standHead))).toHaveLength(1);
    expect(lines(g, 'UK')).toContain('Each side keeps the ground it holds.');
    expect(lines(g, 'UK')).not.toContain('hand back');
    opening(g);
    expect(news(g)).toEqual([]);
    expect(parleyAccept(g, 'UK').ok).toBe(true);
    expect([a.ctrl, a.owner]).toEqual(['TUR', 'TUR']);
  });

  it('ground lost to its side sets the half year back, and its terms with it', () => {
    const g = over(turkey()), [a] = own(g, 'UK'), home = own(g, 'TUR')[own(g, 'TUR').length - 1];
    take(g, a, 'TUR');
    setAfterWar(g, true);
    opening(g, QUIET);
    expect(lines(g, 'UK')).toContain('Each side keeps the ground it holds.');
    g.turn++;
    take(g, home, 'UK');
    parleyMonth(g);
    const sum = (r: Region): number => Math.max(1, r.vp);
    expect(sum(home)).toBeLessThan(sum(a));
    expect(news(g).filter((x) => x.startsWith(T.backHead))).toHaveLength(1);
    expect(lines(g, 'UK')).toContain(`You would hand back ${a.name}.`);
    expect(lines(g, 'UK')).toContain(`You would get back ${home.name}.`);
    const r = parleyAsk(g, 'UK');
    expect(r.said).toMatch(new RegExp(`^Turkey makes peace with Britain: it hands back (the )?${a.name} and gets back (the )?${home.name}\\.$`));
    expect([a.ctrl, home.ctrl]).toEqual(['UK', 'TUR']);
  });

  it('an enemy that holds more of his than he of its keeps it; but a capital goes home', () => {
    const g = over(turkey()), cap = g.regions[g.nations.TUR.capital], [a] = own(g, 'TUR');
    take(g, a, 'UK');
    // (Set by hand: on this chart a country whose capital is taken falls, and one that fights on from elsewhere is what is asked here.)
    cap.ctrl = 'UK';
    setAfterWar(g, true);
    opening(g);
    expect(lines(g, 'UK')).toContain(`Britain would keep ${a.name}.`);
    expect(lines(g, 'UK')).toContain(`A capital always goes back to its own country: ${cap.name}.`);
    expect(parleyAsk(g, 'UK').ok).toBe(true);
    expect([a.ctrl, a.owner, cap.ctrl, cap.owner]).toEqual(['UK', 'UK', 'TUR', 'TUR']);
  });

  it('a war begun since, in that same month too, waits for the half year; its refusal counts the months', () => {
    const g = over(turkey());
    setAfterWar(g, true);
    opening(g);
    expect(parleyAskAll(g).ok).toBe(true);
    expect(g.nations.TUR.atWar.filter((x) => g.nations[x].alive)).toEqual([]);
    expect(declareWar(g, 'TUR', 'UK')).not.toBe(false);
    expect(atWar(g, 'TUR', 'UK')).toBe(true);
    expect(truceLeft(g, 'TUR', 'UK')).toBe(0);
    expect(parleySigns(g, 'UK')).toBe(false);
    expect(lines(g, 'UK')).toContain('This war began after the great war was decided');
    expect(parleyAsk(g, 'UK')).toEqual({ ok: false, said: `Britain will not talk yet. This war began after the great war was decided, and it signs once its side has taken no ground from you for ${QUIET} months running: 0 so far.` });
    const [a] = own(g, 'UK');
    take(g, a, 'TUR');
    opening(g, QUIET - 1);
    expect(parleySigns(g, 'UK')).toBe(false);
    opening(g);
    expect(parleySigns(g, 'UK')).toBe(true);
    expect(parleyOffer(g, 'UK')).toBe(true);
    // Its side takes ground again before he answers: the offer is withdrawn, with the true reason.
    g.turn++;
    take(g, own(g, 'TUR')[0], 'UK');
    parleyMonth(g);
    expect(parleyOffer(g, 'UK')).toBe(false);
    expect(news(g).some((x) => x.includes('withdraws its offer of peace: its side is winning ground from you again.'))).toBe(true);
  });
});

describe('all of them at once', () => {
  it('one press signs with every one on its own terms, told as one peace', () => {
    const g = over(turkey()), [a] = own(g, 'UK');
    take(g, a, 'TUR');
    setAfterWar(g, true);
    opening(g);
    expect(news(g)).toEqual([expect.stringMatching(/^The great war is decided: (Britain and France|France and Britain) will now sign a peace with you\. PEACE TALKS says what each of them asks\.$/)]);
    expect(parleyAll(g).sort()).toEqual(['FRA', 'UK']);
    expect(parleyAskAll(g, false).ok).toBe(false);
    const before = g.headlines.length, r = parleyAskAll(g);
    expect(r.ok).toBe(true);
    expect(r.said).toMatch(new RegExp(`^Turkey makes peace with (Britain and France|France and Britain)\\. It hands back (the )?${a.name}\\.$`));
    expect(g.headlines.length).toBe(before + 1);
    expect(a.ctrl).toBe('UK');
    for (const y of ['UK', 'FRA']) { expect(atWar(g, 'TUR', y)).toBe(false); expect(truceLeft(g, 'TUR', y)).toBe(PARLEY.truce); expect(truceBars(g, y, 'TUR')).toBe(true); }
    expect(parleyAll(g)).toEqual([]);
    expect(parleyAskAll(g).ok).toBe(false);
    // The truce is read to its end, and told when it is over.
    opening(g, PARLEY.truce - 1);
    expect(truceLeft(g, 'TUR', 'UK')).toBe(1);
    opening(g);
    expect(truceLeft(g, 'TUR', 'UK')).toBe(0);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('parley:truce:'))).toEqual([]);
  });
});

describe('when it stops reading', () => {
  it('great powers at war again: the offers are struck and said once; a truce already signed stands', () => {
    const g = over(turkey());
    setAfterWar(g, true);
    opening(g);
    expect(parleyAsk(g, 'FRA').ok).toBe(true);
    setWar(g, 'UK', 'SOV');
    opening(g);
    expect(g.flags['parley:after']).toBeUndefined();
    expect(parleyOffer(g, 'UK')).toBe(false);
    expect(news(g).filter((x) => x.startsWith(T.againHead))).toEqual([`${T.againHead}: The peace that Britain would have signed with you is off the table until that war is decided.`]);
    expect(parleyAsk(g, 'UK').ok).toBe(false);
    expect(truceLeft(g, 'TUR', 'FRA')).toBe(PARLEY.truce - 1);
    expect(truceBars(g, 'FRA', 'TUR')).toBe(true);
    opening(g);
    expect(news(g)).toEqual([]);
  });

  it('the last act: World Domination knows no peace', () => {
    const g = over(turkey());
    setAfterWar(g, true);
    opening(g);
    expect(startDomination(g, 'TUR')).toBe(true);
    opening(g);
    expect(afterOn(g)).toBe(false);
    expect(parleyFoes(g)).toEqual([]);
    expect(parleyHas(g)).toBe(false);
  });

  it('a war nobody sits in writes nothing but its month', () => {
    const g = over(turkey());
    g.human = null;
    setAfterWar(g, true);
    opening(g, 3);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('parley:'))).toEqual(['parley:after']);
  });
});

describe('what he reads', () => {
  const flat = (p: Page): string => [p.title, p.headline, p.note, ...(p.top ?? []).flatMap((b) => [b.label, b.tip]), ...p.sections.flatMap((s) => [s.heading, ...s.rows.flatMap((r) => [r.title, ...r.lines, ...r.buttons.flatMap((b) => [b.label, b.tip])])])].join('\n');
  /** The war decided and Turkey still in it, a British province in its hands, a month opened by the rule. */
  function seat(on: boolean): void {
    const g = over(turkey());
    take(g, own(g, 'UK')[0], 'TUR');
    if (on) { setAfterWar(g, true); opening(g); }
    TC.load(saveGame(g));
  }

  it('off: no room, no row on the list, and the last act names the wars that go on with no way out', () => {
    seat(false);
    expect(TC.view().afterWar).toBe(false);
    expect(TC.view().pages.map((p) => p.id)).not.toContain('peace');
    expect((TC.view().todo ?? []).some((t) => t.k === 'page:peace')).toBe(false);
    const note = TC.page('lastact').note;
    expect(note).toContain('You are still at war with');
    expect(note).not.toContain('PEACE TALKS');
  });

  it('on: PEACE TALKS with one button for all of them, the chief\'s row, and the last act names the way out', () => {
    seat(true);
    expect(TC.view().afterWar).toBe(true);
    expect(TC.view().pages.map((p) => p.id)).toContain('peace');
    const p = TC.page('peace');
    expect(p.top?.map((b) => [b.label, b.act, b.ok])).toEqual([['MAKE PEACE WITH ALL 2', 'parley:ask:all', true]]);
    expect(p.top![0].tip).toMatch(/Britain: You would hand back .+ It cannot be undone\. It would end your last war: your industry goes back to /);
    const words = flat(p);
    expect(words).not.toMatch(/\{\w+\}|undefined|NaN|::|\.:|: :/);
    expect(words).not.toContain('0 of 6 months');
    const row = (TC.view().todo ?? []).find((t) => t.k === 'page:peace');
    expect(row?.t).toBe('2 COUNTRIES WILL SIGN A PEACE');
    expect(row?.tip).toMatch(/^The great war is decided\. (Britain and France|France and Britain) will sign a peace with you\./);
    expect(TC.page('lastact').note).toContain('They will sign a peace with you now: open PEACE TALKS.');
    expect(TC.page('lastact').top?.at(-1)).toMatchObject({ label: 'PEACE TALKS', act: 'open:peace', ok: true });
    const r = TC.act('parley:ask:all');
    expect(r.ok).toBe(true);
    const after = TC.page('peace');
    expect(after.note).toBe('');
    expect(after.top ?? []).toEqual([]);
    expect(after.sections.map((s) => s.heading)).toEqual(['TRUCES']);
    expect(TC.page('lastact').note).not.toContain('still at war');
  });

  it('the switch: acts, notes, and the ship list\'s road', () => {
    seat(false);
    const on = TC.act('afterwarrule:on');
    expect(on).toMatchObject({ ok: true });
    expect(on.note).toMatch(/^Peace after the great war is on: .+ unless you hold that ground for 6 months/);
    expect(TC.view().afterWar).toBe(true);
    // Read the moment it goes on: he need not wait for the month to turn.
    expect(TC.page('peace').top?.[0]?.act).toBe('parley:ask:all');
    expect(TC.act('afterwarrule:off')).toMatchObject({ ok: true, note: T.off });
    expect(TC.view().afterWar).toBe(false);
    TC.r2Ship(['afterwarrule']);
    expect(TC.view().afterWar).toBe(true);
  });

  it('the Options row, the picture\'s field and the ship list name the same switch, and it ships ON by his pick', () => {
    const src = (p: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string;
    const pc = src('Campaign/CampaignPlayerController.cpp');
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("afterwar"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("afterwarrule"\), true, TEXT\("ON since 25 Dec 2026, Brian's pick [^\n]*"\), false \},/);
    expect(pc).toContain('Add(TEXT("afterwarrule"), TEXT("Peace after the great war")');
    expect(pc).toContain('Now.bAfterWar ? TEXT("ON") : TEXT("OFF"), Now.bAfterWar);');
    expect(pc).toContain('|| Id == TEXT("afterwarrule")');
    expect(pc).toContain('Id == TEXT("afterwarrule") ? Now.bAfterWar');
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("afterWar"), Out.bAfterWar)');
    expect(src('Campaign/CampaignView.h')).toContain('bool bAfterWar = false;');
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("afterwarrule"), TEXT("war") }');
    // The row's words say the rule's numbers as the data has them today.
    const blurb = pc.slice(pc.indexOf('Add(TEXT("afterwarrule")'), pc.indexOf('Now.bAfterWar ? TEXT("ON")'));
    expect(QUIET).toBe(6);
    expect(blurb).toContain('for six months running');
    expect(PARLEY.truce).toBe(24);
    expect(blurb).toContain('A truce of two years follows');
  });
});
