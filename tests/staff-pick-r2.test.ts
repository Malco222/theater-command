// Your staff suggests a raid (release 2, src/campaign/staffpick.ts; the air battle tester, 26 December 2026). A list of
// targets is in order of distance, and the nearest had a chance of one in ten. On, the pages of raids start with the raid
// that wins the most for what it should cost and the groups it needs. It is words on the player's pages: no war changes.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { airPage, type Page } from '../src/campaign/airpages';
import { switchRaidFog } from '../src/campaign/airfog';
import { scout, type RaidKind, type RaidPlan } from '../src/campaign/airwar';
import { createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { STAFFPICK, fewestFighters, netOf, setStaffPick, staffPick, staffPickOn, staffPicks, sureChance, topChance } from '../src/campaign/staffpick';
import { beginHuman, endHuman, humanUp, previewRaid, raidTargetsFor, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = (globalThis as any).TC;
const SAYS = 'YOUR STAFF SUGGESTS';

/** Germany at war with its neighbors in the summer of 1940 or soon after, the player's month open. */
const WAR: string = (() => {
  const g = startOpen(createGame(3, 'GER'));
  for (let m = 0; m < 14; m++) {
    let guard = 0;
    while (!humanUp(g) && guard++ < 200) stepAI(g);
    beginHuman(g);
    if (m > 3 && raidTargetsFor(g, 'bomb').length > 5) break;
    endHuman(g);
  }
  return saveGame(g);
})();
const war = (on = true, fog = false): Game => {
  const g = loadGame(WAR)!;
  switchRaidFog(g, fog);
  setStaffPick(g, on);
  return g;
};
const head = (p: Page | null): Page['sections'][number] | null => (p?.sections[0]?.heading === SAYS ? p.sections[0] : null);
const LISTED: RaidKind[] = ['bomb', 'night', 'superiority', 'ground', 'airfield', 'strike'];

describe('your staff suggests a raid', () => {
  it('off, the pages are what they were; on, only the head is new, and opening them writes nothing', () => {
    const off = war(false), on = war();
    expect([staffPickOn(off), staffPickOn(on)]).toEqual([false, true]);
    let heads = 0;
    for (const id of ['raids', ...LISTED.map((k) => `raid:${k}`)]) {
      const a = airPage(off, id)!, b = airPage(on, id)!;
      expect(head(a), id).toBeNull();
      if (head(b)) { heads++; b.sections.shift(); }
      // (Its rows name who flies as the head does, and say what a strike at shipping costs: the figures are the same.)
      const bare = (p: Page): Page => ({ ...p, sections: p.sections.map((s) => ({ ...s, rows: s.rows.map((r) => ({ ...r, lines: r.lines.filter((l) => !/ships? .*(waters|there for the enemy)/.test(l)).map((l) => l.replace(/^With .+?: /, '')) })) })) });
      if (!a) { expect(b, id).toBeNull(); continue; }
      expect(bare(b), id).toEqual(bare(a));
    }
    expect(heads).toBeGreaterThan(3);
    delete on.flags.staffpick;
    expect(saveGame(on)).toBe(saveGame(off));
  });

  it('puts its name only to a raid that should succeed and win more than it costs, and to the best there is', () => {
    const g = war();
    let picks = 0;
    for (const kind of LISTED) {
      const all = raidTargetsFor(g, kind), x = staffPick(g, kind, all);
      if (!all.length) continue;
      const cards = all.map((t) => previewRaid(g, kind, t.id)).filter((p) => !p.why);
      const good = cards.filter((p) => sureChance(p) >= STAFFPICK.least && netOf(p) > 0);
      if (!x.pick) { expect(good, kind).toEqual([]); continue; }
      picks++;
      expect(sureChance(x.pick.plan), kind).toBeGreaterThanOrEqual(STAFFPICK.least);
      expect(netOf(x.pick.plan), kind).toBeGreaterThan(0);
      if (kind !== 'ground') for (const p of good) expect(netOf(p), `${kind} ${p.place}`).toBeLessThanOrEqual(netOf(x.pick.plan) * 1.1 + 1);
    }
    expect(picks).toBeGreaterThan(1);
  });

  it('one press opens the card of just that raid, with the same groups, chance and losses', () => {
    const g = war();
    let seen = 0;
    for (const id of ['raids', ...LISTED.map((k) => `raid:${k}`)]) for (const row of head(airPage(g, id))?.rows ?? []) {
      const b = row.buttons[0];
      expect(b).toMatchObject({ label: 'PLAN THIS RAID', ok: true });
      const [, kind, target, picked] = b.act.slice('open:'.length).split(':');
      const p = previewRaid(g, kind as RaidKind, Number(target), picked.split('.').map(Number));
      expect(p.why).toBeNull();
      expect(p.picked.join('.')).toBe(picked);
      expect(row.lines[1]).toContain(`${Math.round(p.success * 100)}%`);
      expect(airPage(g, b.act.slice('open:'.length))!.note).toContain(`${Math.round(p.success * 100)}%`);
      for (const line of [row.title, ...row.lines]) expect(line).not.toMatch(/undefined|NaN|\u2014|Infinity/);
      seen++;
    }
    expect(seen).toBeGreaterThan(3);
  });

  it('who flies is named as a sentence names a group, three of them at the most', () => {
    const g = war();
    const lines = ['raids', ...LISTED.map((k) => `raid:${k}`)].flatMap((id) => (airPage(g, id)?.sections ?? []).flatMap((s) => s.rows.flatMap((r) => r.lines))).filter((l) => l.startsWith('With '));
    expect(lines.length).toBeGreaterThan(20);
    for (const l of lines) {
      expect(l).not.toMatch(/^With [^:]*(?:^With|, | and )(?:\d+(?:st|nd|rd|th) |[A-Z][a-z]+ Fleet)/);
      expect(l.slice(0, l.indexOf(': ')).split(/, | and /).length).toBeLessThanOrEqual(4);
    }
  });

  it('a strike at shipping says what it costs in ships and in trade, never "0%", and the staff names none that does neither', () => {
    const g = war();
    let trade = 0, small = 0;
    for (const f of [1, 0.3, 0.05]) {
      const h = loadGame(saveGame(g))!;
      for (const a of h.airFleets) if (a.nat === 'GER') a.bmr = Math.round(a.bmr * f);
      const all = raidTargetsFor(h, 'strike');
      for (const t of all) {
        const p = previewRaid(h, 'strike', t.id), words = p.effects[0];
        if (p.why) continue;
        expect(words).not.toMatch(/(?<![\d.])0%|undefined|NaN/);
        expect(/Warships caught/.test(words)).toBe(Math.round(p.figures.ships! * 100) > 0);
        const m = /erchant ships sunk in those waters should cost (.+) (less than 0\.1|\d+\.\d)% of a month's production\.$/.exec(words);
        expect(!!m).toBe(!!p.figures.trade);
        if (m) { trade++; if (m[2] !== 'less than 0.1') expect(Number(m[2])).toBeCloseTo(p.figures.trade!.share * 100, 0); }
      }
      const x = staffPick(h, 'strike', all);
      if (!x.pick) { small++; continue; }
      expect(Math.round(x.pick.plan.figures.ships! * 100) > 0 || x.pick.plan.figures.trade!.share >= STAFFPICK.trade).toBe(true);
    }
    expect(trade).toBeGreaterThan(3);
    expect(small).toBeGreaterThan(0);
  });

  it('the way there: a button at the head of YOUR FORCES, and back to where he came from', () => {
    const doors = (on: boolean): string[] => { const g = war(on); TC.load(saveGame(g)); return TC.page('forces').top.map((b: { label: string }) => b.label); };
    expect(doors(true)).toContain('PLAN A RAID');
    expect(doors(false)).not.toContain('PLAN A RAID');
    const g = war(), field = g.airFleets.find((f) => f.nat === 'GER')!.base;
    expect(airPage(g, 'raids', -1)!.top[0]).toMatchObject({ label: 'BACK TO YOUR FORCES', act: 'open:forces' });
    expect(airPage(g, 'raids', field)!.top[0]).toMatchObject({ label: 'BACK TO THE AIRFIELD', act: 'open:airfield' });
  });

  it('the page PLAN A RAID has at most three, of different kinds, the greatest gain first', () => {
    const g = war(), x = staffPicks(g);
    expect(x.length).toBeGreaterThan(0);
    expect(x.length).toBeLessThanOrEqual(3);
    expect(new Set(x.map((y) => y.kind)).size).toBe(x.length);
    for (let i = 1; i < x.length; i++) expect(x[i].pick!.gain).toBeLessThanOrEqual(x[i - 1].pick!.gain);
    expect(head(airPage(g, 'raids'))!.rows).toHaveLength(x.length);
  });

  it('where nothing is worth its losses it says so with the best chance, and by day it knows of a better raid by night', () => {
    const g = war();
    // (Every place on the list has fighters of its own, and none goes along with the bombers.)
    for (const f of g.airFleets) if (f.nat === 'GER') f.ftr = 0;
    const all = raidTargetsFor(g, 'bomb');
    for (const t of all) {
      const like = g.airFleets.find((f) => f.nat === t.holder && f.ftr > 0)!;
      g.airFleets.push({ ...structuredClone(like), id: g.nextAir++, base: t.id, ftr: 400, est: { ftr: 400, bmr: 0 }, ready: 1 });
    }
    const x = staffPick(g, 'bomb', all), h = head(airPage(g, 'raid:bomb'))!;
    expect(all.length).toBeGreaterThan(5);
    expect(x.pick).toBeNull();
    expect(h.text).toMatch(/^None of these is worth its losses this month\. The best chance is \d+%, at .+\. (Wait until|By night there is a better raid:)/);
    expect(h.rows.length).toBe(/better raid:$/.test(h.text) ? 1 : 0);
  });

  it('a raid that is sure to succeed and still no use is not called the best chance', () => {
    const g = war();
    // (Not an enemy aircraft left: the sky is his for certain, and nothing comes of a fight for it.)
    g.airFleets = g.airFleets.filter((f) => f.nat === 'GER');
    const all = raidTargetsFor(g, 'superiority'), x = staffPick(g, 'superiority', all);
    expect(x.pick).toBeNull();
    expect(all.map((t) => previewRaid(g, 'superiority', t.id)).some((p) => !p.why && p.success >= STAFFPICK.least)).toBe(true);
    expect(head(airPage(g, 'raid:superiority'))!.text).toMatch(/^None of these would do enough to be worth the flight this month\. /);
  });

  it('where the best may be good and nobody has scouted it, it says to scout it, and the raid flies the same month', () => {
    const g = war(true, true);
    let asked = 0;
    for (const f of [1, 0.5, 0.25]) for (const kind of LISTED) {
      const h = loadGame(saveGame(g))!;
      for (const a of h.airFleets) if (a.nat === 'GER') { a.ftr = Math.round(a.ftr * f); a.bmr = Math.round(a.bmr * f); }
      const s = head(airPage(h, `raid:${kind}`)), b = s?.rows[0]?.buttons[0];
      if (b?.label !== 'SEND THE FLIGHT') continue;
      asked++;
      const [, id, target] = b.act.split(':').map(Number);
      expect(s!.text).toContain('nobody has scouted it');
      const was = previewRaid(h, kind, target);
      expect(sureChance(was)).toBeLessThan(STAFFPICK.least);
      expect(topChance(was)).toBeGreaterThanOrEqual(STAFFPICK.least);
      expect(scout(h, id, target).ok).toBe(true);
      const now = previewRaid(h, kind, target);
      expect(now.why).toBeNull();
      expect(sureChance(now)).toBe(topChance(now));
    }
    expect(asked).toBeGreaterThan(0);
  });

  it('out of sight it goes by the low end of the card\'s band, the worst that may wait there', () => {
    const g = war(true, true);
    let hidden = 0;
    for (const kind of LISTED) {
      const all = raidTargetsFor(g, kind), x = staffPick(g, kind, all);
      for (const t of all) {
        const p = previewRaid(g, kind, t.id);
        if (p.why || !p.fog || p.fog.live) continue;
        hidden++;
        expect(sureChance(p)).toBe(p.fog.success[0]);
      }
      if (x.pick) expect(sureChance(x.pick.plan)).toBeGreaterThanOrEqual(STAFFPICK.least);
    }
    expect(hidden).toBeGreaterThan(3);
  });

  it('sends as few fighter groups along as do it', () => {
    const base = { success: 0.2, bombers: 100, bomberLossN: 40, why: null } as unknown as RaidPlan;
    const at = (n: number): RaidPlan => ({ ...base, success: Math.min(0.9, 0.2 + 0.25 * n), bomberLossN: Math.max(10, 40 - 10 * n) }) as RaidPlan;
    expect(fewestFighters(base, 9, at)).toMatchObject({ send: 3, few: 2 });
    expect(fewestFighters(base, 1, at)).toMatchObject({ send: 1 });
    expect(fewestFighters(base, 4, () => ({ ...base, why: 'No' }) as RaidPlan)).toBeNull();
  });

  it('a card weighed for a list is the card itself without the line on meeting up', () => {
    const g = war();
    let massed = 0;
    for (const t of raidTargetsFor(g, 'bomb')) {
      const full = previewRaid(g, 'bomb', t.id), brief = previewRaid(g, 'bomb', t.id, undefined, true);
      if (full.massed) massed++;
      expect(brief).toEqual({ ...full, massed: '' });
    }
    expect(massed).toBeGreaterThan(0);
  });
});

describe('the switch', () => {
  it('act staffpickrule:on and :off in any month, in plain words, and the ship list turns it on for a new war', () => {
    TC.load(WAR);
    const before = TC.save().text;
    expect(TC.view().staffpick).toBe(false);
    expect(TC.act('staffpickrule:on')).toMatchObject({ ok: true, note: STAFFPICK.says.on });
    expect(TC.view().staffpick).toBe(true);
    expect(TC.page('raids').sections[0].heading).toBe(SAYS);
    expect(TC.act('staffpickrule:off')).toMatchObject({ ok: true, note: STAFFPICK.says.off });
    expect(TC.save().text).toBe(before);
    TC.r2Ship(['staffpickrule']);
    expect(TC.view().staffpick).toBe(true);
    for (const note of [STAFFPICK.says.on, STAFFPICK.says.off]) expect(note).not.toMatch(/staffpick|\bflag|undefined|NaN|\u2014/);
  });

  it("the Options row, the picture's field and the ship list name the same switch", () => {
    const src = (p: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/${p}`, import.meta.url), 'utf8') as string;
    const pc = src('Campaign/CampaignPlayerController.cpp');
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("staffpick"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("staffpickrule"\), (true|false), TEXT\("Your staff suggests a raid[^\n]*"\), false \},/);
    expect(pc).toContain('Add(TEXT("staffpickrule"), TEXT("Your staff suggests a raid")');
    expect(pc).toContain('Now.bStaffPick ? TEXT("ON") : TEXT("OFF"), Now.bStaffPick);');
    expect(pc).toContain('Id == TEXT("staffpickrule") ? Now.bStaffPick');
    expect(pc).toContain('|| Id == TEXT("staffpickrule")');
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("staffpick"), Out.bStaffPick)');
    expect(src('Campaign/CampaignView.h')).toContain('bool bStaffPick = false;');
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("staffpickrule"), TEXT("month") }');
  });
});
