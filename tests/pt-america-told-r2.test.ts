// "America is told what happens" (the playtest of 24 December 2026, played as the United States on the whole world).
// Wording, news and figures shown only: nothing in this file's mends changes what happens in a war, and each test
// that could tell reads the campaign's own numbers before and after to say so.
//  1. The patience card (src/campaign/roused.ts rousedView): there on day one; in the second person to the player who
//     is America; rounded down; no "278 months"; and a card that says what holds once America stands in an alliance.
//  2. America's own patience news, and its own troops lifted off a beach, reach its own month's card.
//  3. A power at war with America's allies and at peace with America is said to be so, on its row and its war card;
//     and a player whose staff runs his agents is not told to send one.
//  5. The day-one briefing and the objectives page do not tell America to take Paris from France, and name the powers
//     over the sea its objectives stand against.
//  6. The war card says what war does to America's economy, and the month the peace table steps up says why his
//     income rose.
//  7. Small words: the United States is no parliamentary democracy; "The United States at peace"; a base is leased,
//     not sold.
//  4. The corps and garrisons his army's dated rows give him are named in one line of news; a transfer of ships
//     between his fleets is told in one line, not three.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import { setDesk } from '../src/campaign/depth';
import { closeDiplomacy, monthlyDiplomacy } from '../src/campaign/diplomacy';
import { atWar, bloc, createGame, evacuate, setWar, startPhase } from '../src/campaign/game';
import { income } from '../src/campaign/economy';
import { peaceStepNews } from '../src/campaign/footing';
import { GOV, government } from '../src/campaign/government';
import bargains from '../data/campaign/bargains.json';
import { navalUpkeep } from '../src/campaign/navy';
import { monthCard, monthMark } from '../src/campaign/monthcard';
import { ROUSED, rousedAt, rousedOn, rousedView, setRoused } from '../src/campaign/roused';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { rivalStaff } from '../src/campaign/turn';
import type { ConvoyMonth, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Power = { nat: string; note: string; side: string; atWar: boolean; staff: { line: string } | null };
type TCApi = { load: (t: string) => unknown; diplomacy: () => { wind: string; powers: Power[] }; warPlan: (nat: string) => { ok: boolean; lead: string; lines: string[] }; briefing: () => Record<string, unknown>; page: (id: string) => unknown; view: () => Record<string, unknown>; ledger: () => unknown };
const TC = (globalThis as unknown as { TC: TCApi }).TC;

const K = 'roused:USA';
const month = (g: Game): void => { monthlyDiplomacy(g); closeDiplomacy(g); };
const said = (g: Game, re: RegExp): number => g.headlines.filter((h) => re.test(h.text)).length;
/** Germany is given ground of another's worth at least this many victory points. */
function conquer(g: Game, by: string, of: string, vp: number): number {
  let got = 0;
  for (const r of g.regions) {
    if (got >= vp) break;
    if (r.owner !== of || r.ctrl !== of || !r.vp) continue;
    r.ctrl = by;
    got += r.vp;
  }
  return got;
}

let base: string;
beforeAll(() => {
  // The whole world, seated as the United States; Germany and Italy at war with Britain.
  const g = startOpen(createGame(3, 'USA'));
  setWar(g, 'GER', 'UK');
  setWar(g, 'ITA', 'UK');
  base = saveGame(g);
}, 240000);
/** The campaign afresh, patience on, seated as told (the card is a pure reading: the seat is all it asks of). */
const war = (human: string | null = 'USA', turn = 2): Game => { const g = loadGame(base)!; g.turn = turn; g.human = human; setRoused(g, true); return g; };

describe('1. the patience card', () => {
  it('is there on day one, before anything has been counted, and writes nothing', () => {
    const g = war();
    expect(rousedOn(g)).toBe(true);
    expect(g.flags[`${K}:at`]).toBeUndefined();
    const flags = JSON.stringify(g.flags);
    const v = rousedView(g)!;
    expect(v).not.toBeNull();
    expect(v.at).toBe(0);
    expect(v.lines[0]).toBe("Your people's patience: 0 of 100 used up.");
    expect(v.lines).toContain('The count opens next month.');
    expect(v.short).toMatch(/^Your people's patience: 0 of 100 used up/);
    expect(JSON.stringify(g.flags)).toBe(flags);
    // and once the month has opened the count, the line about its opening is gone
    month(g);
    expect(g.flags[`${K}:at`]).toBe(2);
    expect(rousedView(g)!.lines).not.toContain('The count opens next month.');
    // a war that takes the switch late: the card shows on its first day what the count will open with
    const late = war('USA', 20);
    conquer(late, 'GER', 'FRA', 40);
    const shown = rousedView(late)!.at;
    late.turn = 21;
    month(late);
    expect(late.flags[`${K}:at`]).toBe(21);
    expect(shown).toBeGreaterThan(0);
  });

  it('speaks to America\'s own player in the second person, and of America to everybody else', () => {
    const mine = war('USA', 12), theirs = war('GER', 12);
    for (const g of [mine, theirs]) {
      conquer(g, 'GER', 'FRA', 40);
      g.flags[K] = 30; g.flags[`${K}:at`] = 2; g.flags[`${K}:mark:protest`] = 5; g.flags[`${K}:ships`] = 2;
    }
    const a = rousedView(mine)!, b = rousedView(theirs)!;
    expect(a.lines.join(' ')).not.toMatch(/\bAmerica\b|\bAmerican\b|\bits\b|Washington|undefined|NaN|\{/);
    expect(a.lines[0]).toBe("Your people's patience: 30 of 100 used up.");
    expect(a.lines.join(' ')).toMatch(/Your ships sunk so far: 2\./);
    expect(a.lines.join(' ')).toMatch(/At this pace you are in the war in about \d+ months\./);
    expect(a.lines.join(' ')).toMatch(/Still ahead: .*at 50 your warships escort the convoys, and more of your ships are sunk; at 75 you arm in earnest; at 100 you join the Allies\./);
    expect(a.lines.join(' ')).toMatch(/War made on you by the Axis uses it up at once\./);
    expect(a.short).toMatch(/^Your people's patience: 30 of 100 used up, about \d+ months left at this pace\.$/);
    expect(b.lines[0]).toBe("America's patience: 30 of 100 used up.");
    expect(b.lines.join(' ')).toMatch(/American ships sunk so far: 2\./);
    expect(b.lines.join(' ')).toMatch(/At this pace America is in the war in about \d+ months\./);
    expect(b.lines.join(' ')).toMatch(/at 75 it arms in earnest; at 100 it joins the Allies\./);
    expect(b.short).toMatch(/^America's patience: 30 of 100 used up, about \d+ months left at this pace\.$/);
    // the same figures either way
    expect([a.at, a.rise, a.months, a.ships, a.marks.map((m) => m.at)]).toEqual([b.at, b.rise, b.months, b.ships, b.marks.map((m) => m.at)]);
    // and with nobody holding ground, his own choice is named
    const calm = war('USA', 12);
    calm.flags[K] = 0; calm.flags[`${K}:at`] = 2;
    expect(rousedView(calm)!.lines.join(' ')).toMatch(/At this pace it never runs out: war comes only if you declare it, or it is brought to you\./);
  });

  it('rounds down: 99.68 is 99 of 100 while America is at peace, and a mark not yet passed is not shown as reached', () => {
    const g = war('GER', 12);
    conquer(g, 'GER', 'FRA', 40);
    g.flags[K] = 99.68; g.flags[`${K}:at`] = 2;
    const v = rousedView(g)!;
    expect(bloc(g.nations.USA)).toBeNull();
    expect(v.lines[0]).toBe("America's patience: 99 of 100 used up.");
    expect(v.at).toBe(99.6);
    g.flags[K] = 24.96;
    const w = rousedView(g)!;
    expect(w.lines[0]).toBe("America's patience: 24 of 100 used up.");
    expect(w.marks[0].at).toBe(ROUSED.marks.forward > 24.96 ? ROUSED.marks.forward : 25);
    expect(w.lines.join(' ')).toMatch(/at 25 Washington protests/);
    g.flags[K] = 100;
    expect(rousedView(g)!.lines[0]).toBe("America's patience: 100 of 100 used up.");
    expect(rousedAt(g)).toBe(100);
  });

  it('names no count of months beyond eight years', () => {
    const g = war('GER', 12);
    // a hold that wears a little more than cools: hundreds of months at this pace
    const need = ROUSED.calm / ROUSED.perVP;
    let got = 0;
    for (const r of g.regions) {
      if (got > need) break;
      if (r.owner !== 'FRA' || r.ctrl !== 'FRA' || !r.vp) continue;
      r.ctrl = 'GER'; got += r.vp;
    }
    g.flags[K] = 1; g.flags[`${K}:at`] = 2;
    const v = rousedView(g)!;
    if (v.months > ROUSED.card.manyYears) {
      expect(v.lines.join(' ')).toMatch(/At this pace America is not in the war for many years\./);
      expect(v.lines.join(' ')).not.toMatch(/about \d+ months/);
      expect(v.short).toBe("America's patience: 1 of 100 used up, and not for many years at this pace.");
    }
    // (and whatever the map above came to: the rule in the card's own figures)
    const slow = war('USA', 12);
    conquer(slow, 'GER', 'FRA', 40);
    slow.flags[K] = 1; slow.flags[`${K}:at`] = 2;
    const s = rousedView(slow)!;
    expect(s.months).toBeGreaterThan(0);
    expect(/about \d+ months/.test(s.lines.join(' '))).toBe(s.months <= ROUSED.card.manyYears);
    expect(ROUSED.card.manyYears).toBe(96);
  });

  it('once America stands in an alliance its own player is told what holds; everybody else sees no card, as before', () => {
    const g = war('USA', 12);
    conquer(g, 'GER', 'FRA', 40);
    g.flags[K] = 99.5; g.flags[`${K}:at`] = 2; g.flags[`${K}:by:GER`] = 80;
    month(g);
    expect(g.nations.USA.align).toBe('allies');
    expect(atWar(g, 'USA', 'GER')).toBe(true);
    const v = rousedView(g)!;
    expect(v.over).toBe(true);
    expect(v.lines[0]).toMatch(/^Your people's patience counts for nothing more: you stand with the Allies, at war with .*Germany/);
    // (the page's headline is one line of about 55 letters: the short form there, the whole sentence below it)
    expect(v.head).toBe("Your people's patience counts for nothing more.");
    for (const s of [ROUSED.card.you.overHead, ROUSED.card.them.overHead]) expect(s.length).toBeLessThanOrEqual(52);
    // Japan stands outside the Axis and has not been fought: that war is named as his to declare
    if (!atWar(g, 'USA', 'JAP') && g.nations.JAP.alive) {
      expect(v.lines.length).toBe(2);
      expect(v.lines[1]).toMatch(/^You are at peace with Japan(: that war is yours to declare, or Japan's to bring\.|[^.:]*: those wars are yours to declare, or theirs to bring\.)$/);
      expect(v.short).toMatch(/You are at peace with Japan/);
    }
    expect(v.lines.join(' ')).not.toMatch(/undefined|NaN|\{/);
    g.human = 'GER';
    expect(rousedView(g)).toBeNull();
    g.human = null;
    expect(rousedView(g)).toBeNull();
    expect(said(g, /patience is at an end/)).toBe(1);
  });
});

describe('1b. the whole card has a room of its own on the list of rooms', () => {
  it('for America\'s player in his own words, with the bar; not on the list where the rule does not read', () => {
    const g = war('USA', 12);
    conquer(g, 'GER', 'FRA', 40);
    g.flags[K] = 30; g.flags[`${K}:at`] = 2; g.flags[`${K}:mark:protest`] = 5; g.flags[`${K}:mark:forward`] = 3;
    TC.load(saveGame(g));
    const pages = (TC.view() as { pages: { id: string; label: string }[] }).pages;
    expect(pages).toContainEqual({ id: 'patience', label: "YOUR PEOPLE'S PATIENCE" });
    const p = TC.page('patience') as { title: string; headline: string; sections: { rows: { nat: string; lines: string[]; meter?: number }[] }[] };
    expect(p.title).toBe("YOUR PEOPLE'S PATIENCE");
    expect(p.headline).toMatch(/^Your people's patience: \d+ of 100 used up\.$/);
    const row = p.sections[0].rows[0];
    expect(row.nat).toBe('USA');
    expect(row.lines.join(' ')).toMatch(/Still ahead: .*at 100 you join the Allies\./);
    expect(row.meter).toBeGreaterThan(0.25);
    expect(row.meter).toBeLessThan(1);
    expect(JSON.stringify(p)).not.toMatch(/undefined|NaN|\{\w+\}/);
    // the switch off: no room, and no page
    const off = war('USA', 12);
    setRoused(off, false);
    TC.load(saveGame(off));
    expect((TC.view() as { pages: { id: string }[] }).pages.map((x) => x.id)).not.toContain('patience');
    expect((TC.page('patience') as { ok?: boolean; sections?: unknown }).sections).toBeUndefined();
  });
});

describe("2. America's own news reaches America's own month's card", () => {
  const sunk = (g: Game, tons: number): void => { g.convoys.atlantic = { turn: g.turn - 1, raid: 1, guard: 1, tons, total: tons, share: 0.1, loss: 0.1, subsLost: 0, escortsLost: 0 } as ConvoyMonth; };

  it('each mark of the patience is a band of news with a title of its own, for America\'s player', () => {
    for (const [at, title, re] of [[24.9, 'Washington protests', /Washington protests at Germany's conquests/], [49.9, 'America escorts the convoys', /America's warships begin to escort the convoys/], [74.9, 'America arms in earnest', /America is arming in earnest/]] as [number, string, RegExp][]) {
      const g = war('USA', 12);
      conquer(g, 'GER', 'FRA', 40);
      g.flags[K] = at; g.flags[`${K}:at`] = 2;
      for (const m of ['forward', 'protest', 'escort', 'arming']) if (ROUSED.marks[m as 'protest'] < at) g.flags[`${K}:mark:${m}`] = 3;
      const mark = monthMark(g, 'USA');
      month(g);
      const h = g.headlines.find((x) => re.test(x.text))!;
      expect(h, title).toBeTruthy();
      expect([h.kind, h.nat, h.head]).toEqual(['event', 'USA', title]);
      const mine = monthCard(g, mark, 'USA');
      expect(mine.bands.map((b) => [b.word, b.head]), title).toContainEqual(['NEWS', title]);
      expect(mine.bands.find((b) => b.head === title)!.text).toMatch(re);
    }
  });

  it('an American ship sunk is news of home on America\'s card; to everybody else it is the line it was', () => {
    const one = (human: string | null): Game => {
      const g = war(human, 12);
      g.flags[K] = 10; g.flags[`${K}:at`] = 2; g.flags[`${K}:mark:forward`] = 3;
      sunk(g, 1500000);
      return g;
    };
    const g = one('USA'), mark = monthMark(g, 'USA');
    month(g);
    const h = g.headlines.find((x) => /have sunk \d+ American ships? bound for Britain|have sunk an American ship bound for Britain/.test(x.text))!;
    expect(h).toBeTruthy();
    expect([h.kind, h.nat]).toEqual(['info', 'USA']);
    expect(JSON.stringify(monthCard(g, mark, 'USA', { whole: true }))).toContain('American ship');
    const o = one('GER');
    month(o);
    expect(o.headlines.find((x) => /American ships? bound for Britain/.test(x.text))!.kind).toBe('event');
    const n = one(null);
    month(n);
    expect(n.headlines.find((x) => /American ships? bound for Britain/.test(x.text))!.kind).toBe('event');
    // the count is the same whoever is seated
    expect([rousedAt(g), g.flags[`${K}:ships`]]).toEqual([rousedAt(o), o.flags[`${K}:ships`]]);
    expect([rousedAt(g), g.flags[`${K}:ships`]]).toEqual([rousedAt(n), n.flags[`${K}:ships`]]);
  });

  it('his own troops taken off a beach are a band of news on his card', () => {
    const g = war('USA', 12);
    setWar(g, 'USA', 'GER');
    // an American corps in a French port, the sea open behind it
    const port = g.regions.find((r) => r.owner === 'FRA' && r.port && !r.cap && r.ctrl === 'FRA')!;
    const c = g.corps.find((x) => x.nat === 'USA' && g.regions[x.reg].owner === 'USA')!;
    const from = g.regions[c.reg];
    from.units.splice(from.units.indexOf(c), 1);
    port.units.push(c); c.reg = port.id;
    const mark = monthMark(g, 'USA');
    const str = c.str;
    const went = evacuate(g, c);
    expect(went).toBe(true);
    if (went) {
      expect(c.str).toBeCloseTo(str * 0.75, 6);
      const h = g.headlines.find((x) => /American troops are lifted off the beaches/.test(x.text))!;
      expect([h.kind, h.nat, h.head]).toEqual(['event', 'USA', 'Taken off by sea']);
      const card = monthCard(g, mark, 'USA');
      expect(card.bands.map((b) => [b.word, b.head])).toContainEqual(['NEWS', 'Taken off by sea']);
    } else {
      // (the map gave no haven: the title is still the rules' own)
      expect(g.headlines.some((x) => /lifted off the beaches/.test(x.text))).toBe(false);
    }
  });
});

describe('3. a power at war with his allies and at peace with him', () => {
  /** America in the Allies and at war with Germany; Japan at war with Britain, and not with America. */
  const apart = (): Game => {
    const g = war('USA', 30);
    g.nations.USA.align = 'allies';
    setWar(g, 'USA', 'GER');
    setWar(g, 'JAP', 'UK');
    return g;
  };

  it("Japan's row and Japan's war card say whose war it is to open", () => {
    const g = apart();
    expect(atWar(g, 'USA', 'JAP')).toBe(false);
    TC.load(saveGame(g));
    const d = TC.diplomacy();
    const jap = d.powers.find((p) => p.nat === 'JAP')!;
    expect(jap.atWar).toBe(false);
    expect(jap.note).toMatch(/^At war with .*United Kingdom/);
    expect(jap.note).toMatch(/\. At peace with you: that war is (yours to declare, or )?Japan's to bring/);
    // a power he is at war with, and one of his own side, say no such thing
    for (const p of d.powers.filter((x) => x.nat === 'GER' || x.nat === 'UK')) expect(p.note, p.nat).not.toMatch(/At peace with you/);
    const card = TC.warPlan('JAP');
    expect(card.ok).toBe(true);
    expect(card.lead).toMatch(/It is at war with .*United Kingdom.*, your all(y|ies): that war is yours to declare, or Japan's to bring\.$/);
    expect(JSON.stringify([jap, card])).not.toMatch(/undefined|NaN/);
    // the patience card, closed: one sentence for all he is still at peace with, Japan first, three by name at most
    const many = apart();
    many.flags[K] = 100; many.flags[`${K}:at`] = 2;
    for (const id of ['HUN', 'ROM', 'BUL', 'FIN']) if (many.nations[id]?.alive) many.nations[id].align = 'axis';
    const over = rousedView(many)!;
    expect(over.over).toBe(true);
    expect(over.lines.length).toBe(2);
    expect(over.lines[1]).toMatch(/^You are at peace with Japan, [^.:]* and \d+ more who stand with the Axis: those wars are yours to declare, or theirs to bring\.$/);
    expect(over.short).toBe(over.lines.join(' '));
  });

  it('a player whose staff runs his agents is not told to send one to Tokyo', () => {
    const g = apart();
    const v = rivalStaff(g, 'JAP')!;
    expect(v).not.toBeNull();
    expect(v.source).toBeNull();
    {
      expect(v.line).toMatch(/^Where its main effort will fall is not known\. An agent reading its books in \S+ would learn it\.$/);
      setDesk(g, 'spies', true);
      const w = rivalStaff(g, 'JAP')!;
      expect(w.line).toMatch(/^Where its main effort will fall is not known: your staff has no agent reading its books in \S+\.$/);
      expect(w.line).not.toMatch(/would learn it/);
      expect([w.source, w.label, w.says]).toEqual([v!.source, v!.label, v!.says]);
    }
  });
});

describe('4. what comes and goes by the calendar is told', () => {
  const SEPT_41 = 25, MAY_41 = 21;
  const fleetsOf = (g: Game): string => JSON.stringify(g.fleets.filter((f) => f.nat === 'USA').map((f) => [f.name, f.ships]));
  const armyOf = (g: Game): string => JSON.stringify(g.corps.filter((c) => c.nat === 'USA').map((c) => [c.name, c.reg, c.divs, Math.round(c.str * 1e4)]));

  it('the twelve corps of September 1941 are one line of news for America\'s player, and the same corps form whoever plays', () => {
    const mine = war('USA', SEPT_41), theirs = war('GER', SEPT_41);
    const before = mine.corps.filter((c) => c.nat === 'USA').length;
    startPhase(mine, 'USA');
    startPhase(theirs, 'USA');
    const came = mine.corps.filter((c) => c.nat === 'USA').length - before;
    expect(came).toBeGreaterThanOrEqual(8);
    const told = mine.headlines.filter((h) => /new formations? joins? your army/.test(h.text));
    expect(told.length).toBe(1);
    expect([told[0].kind, told[0].nat]).toEqual(['info', 'USA']);
    expect(told[0].text).toMatch(new RegExp(`^${came} new formations join your army this month by the army's own schedule, at no cost to you: at .*Lingayen.* and [^,]+\\.$`));
    expect(told[0].text).toMatch(/Manila/);
    expect(told[0].text).not.toMatch(/undefined|NaN/);
    // nobody else is told, and the same army stands either way
    expect(said(theirs, /join your army|joins your army/)).toBe(0);
    expect(armyOf(mine)).toBe(armyOf(theirs));
    // a month with no dated row says nothing
    const quiet = war('USA', 4);
    startPhase(quiet, 'USA');
    expect(said(quiet, /join your army|joins your army/)).toBe(0);
  });

  it('a single garrison is named with its place', () => {
    const g = war('USA', 10);
    const n = g.corps.length;
    startPhase(g, 'USA');
    if (g.corps.length === n + 1) expect(said(g, /^A new formation joins your army this month by the army's own schedule, at no cost to you: 4th Infantry Regiment (at|on) Anchorage\.$/)).toBe(1);
    else expect(said(g, /new formations? joins? your army/)).toBe(g.corps.length > n ? 1 : 0);
  });

  it('the ships that leave the Pacific for the Atlantic in May 1941 are told once, and the same ships move', () => {
    const g = war('USA', MAY_41);
    const was = fleetsOf(g);
    navalUpkeep(g, 'USA');
    const lines = g.headlines.filter((h) => h.nat === 'USA' && /Idaho|Yorktown/.test(h.text)).map((h) => h.text);
    expect(fleetsOf(g)).not.toBe(was);
    expect(lines).toEqual(['The battleships Idaho, Mississippi and New Mexico and the carrier Yorktown, from the Pacific, join the Atlantic Fleet.']);
    expect(said(g, /leaves? for the Atlantic/)).toBe(0);
  });
});

describe('5. the day-one briefing and the objectives page', () => {
  it('Paris, which France holds, is no order to take it from a friend; and the powers over the sea are named', () => {
    TC.load(base);
    const b = TC.briefing() as { cards?: { title: string; text: string }[] };
    const cards = b.cards ?? (b as unknown as { title: string; text: string }[]);
    const goal = cards.find((c) => /^YOUR OBJECTIVE/.test(c.title))!;
    expect(goal).toBeTruthy();
    expect(goal.text).not.toMatch(/Begin with \S+, which France holds/);
    if (/Paris/.test(goal.text)) expect(goal.text).toMatch(/It begins at Paris: France holds it and is no enemy of yours\. It counts for you the day France is your ally, and should an enemy take it, it is yours to win back\./);
    const peace = cards.find((c) => c.title === 'AT PEACE')!;
    expect(peace).toBeTruthy();
    expect(peace.text).toMatch(/is the strongest power on your borders/);
    expect(peace.text).toMatch(/Your objectives lie beyond them, against .*(Germany|Japan) \(\d+ divisions\)/);
    expect(peace.text).not.toMatch(/against [^.]*France/);
    const page = JSON.stringify(TC.page('goals'));
    expect(page).not.toMatch(/In the hands of France: it must be yours or an ally's/);
    if (/Paris/.test(page)) expect(page).toMatch(/Held by France, no enemy of yours: it counts the day France is your ally\./);
    expect(JSON.stringify(cards)).not.toMatch(/undefined|NaN/);
  });
});

describe("6. what war, and the calendar, do to America's economy is said", () => {
  it('the war card of a country at peace whose industry climbs to war work says where it stands and how long the climb is', () => {
    TC.load(base);
    const card = TC.warPlan('GER');
    expect(card.ok).toBe(true);
    const line = card.lines[card.lines.length - 1];
    expect(line).toMatch(/^At peace: \d+ in 100 of industry on war work today\. At war it climbs to all of industry in \d+ months, and your income climbs with it\.$/);
    expect(card.lines.filter((l) => /climbs to all of industry/.test(l)).length).toBe(1);
  });

  it('the month the peace table steps up, America\'s player has one line of news of why his income rose; nobody else has, and no figure moves', () => {
    const JUNE_40 = 10;
    const mine = war('USA', JUNE_40), theirs = war('GER', JUNE_40);
    const before = { ...mine, turn: JUNE_40 - 1 } as Game;
    void before;
    mine.turn = JUNE_40 - 1;
    const was = income(mine, 'USA');
    peaceStepNews(mine);
    expect(said(mine, /on war work from this month/)).toBe(0);
    mine.turn = JUNE_40;
    const now = income(mine, 'USA');
    expect(now).toBeGreaterThan(was);
    const flags = JSON.stringify(mine.flags);
    peaceStepNews(mine);
    peaceStepNews(mine);
    const told = mine.headlines.filter((h) => /on war work from this month/.test(h.text));
    expect(told.length).toBe(1);
    expect([told[0].kind, told[0].nat]).toEqual(['info', 'USA']);
    expect(told[0].text).toBe('American industry turns more of its work to arms: 20 in 100 of it is on war work from this month, where 10 was. Your income rises with it.');
    expect(JSON.stringify(mine.flags)).toBe(flags);
    expect(income(mine, 'USA')).toBe(now);
    peaceStepNews(theirs);
    expect(said(theirs, /on war work from this month/)).toBe(0);
    expect(income(theirs, 'USA')).toBe(now);
    // at war the table is not his share: nothing is said
    const atwar = war('USA', JUNE_40);
    setWar(atwar, 'USA', 'GER');
    peaceStepNews(atwar);
    expect(said(atwar, /on war work from this month/)).toBe(0);
  });
});

describe('7. small words', () => {
  it('the cabinet page names the United States a presidential republic whose cabinet answers to Congress; Britain is as it was, and no number moves', () => {
    const g = war('USA', 6);
    const v = government(g, 'USA')!;
    expect(v.form.name).toBe('Presidential republic');
    expect(v.form.blurb).toMatch(/^The cabinet answers to Congress and a free press\./);
    expect(v.form.id).toBe('democracy');
    const uk = government(g, 'UK')!;
    expect(uk.form.name).toBe('Parliamentary democracy');
    expect(uk.form.blurb).toMatch(/answers to a parliament/);
    expect([v.fallsAt, v.rest]).toEqual([uk.fallsAt, uk.rest]);
    expect(GOV.forms.democracy.name).toBe('Parliamentary democracy');
    TC.load(base);
    const page = TC.page('cabinet') as { note?: string } | null;
    if (page && page.note) { expect(page.note).toMatch(/^Presidential republic/); expect(page.note).not.toMatch(/Parliamentary/); }
  });

  it('the YEAR card says "The United States at peace"', () => {
    // December 1939 ends: the card that opens 1940
    const g = loadGame(base)!;
    g.turn = 4;
    TC.load(saveGame(g));
    const r = (TC as unknown as { endMonth: () => { year?: { year: string; title: string } | null } }).endMonth();
    expect(r.year).toBeTruthy();
    expect(r.year!.year).toBe('1940');
    expect(r.year!.title).toBe('The United States at peace');
  }, 600000);

  it('a bargain that gives the use of a base is leased, never sold', () => {
    const rows = (bargains as unknown as { rows: { id: string; name: string; gives: { base?: string } }[] }).rows;
    expect(rows.filter((r) => r.gives.base).map((r) => r.id).sort()).toEqual(['bra-airfields', 'por-azores']);
    // the record's own term: Brazil's airfields go to the United States in January 1941, and the news says "leases the use of"
    const g = war(null, 16);
    for (g.turn = 16; g.turn <= 18; g.turn++) month(g);
    const told = g.headlines.filter((h) => /Brazil's airfields|the Azores/.test(h.text)).map((h) => h.text);
    for (const t of told) expect(t).not.toMatch(/sells (Brazil's airfields|the Azores)/);
    if (told.length) expect(told.join(' ')).toMatch(/leases the use of Brazil's airfields to the United States for a year\./);
  });
});
