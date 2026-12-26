// The pages of the air war, read and pressed as a new player would (the air battle tester, 26 December 2026): a carrier's
// aircraft stand with their fleet and not at an airfield that is not there, a rule that is the same over every target is
// said once, a raid too small to matter is not called likely to succeed, and "the" stands only before names that take it.
import { describe, expect, it } from 'vitest';
import { afloat } from '../src/campaign/air';
import { switchRaidFog } from '../src/campaign/airfog';
import { airPage, type Page } from '../src/campaign/airpages';
import { SEEN_TWO, planRaid, raidTargets, skyWon } from '../src/campaign/airwar';
import { theUnit } from '../src/campaign/bombers';
import { createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { setStaffPick } from '../src/campaign/staffpick';
import { airGroupJobs, beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

// eslint-disable-next-line @typescript-eslint/no-explicit-any
const TC = (globalThis as any).TC;

/** A grand campaign in the player's first month, his orders open. */
function war(human: string, seed = 3): Game {
  const g = startOpen(createGame(seed, human));
  for (let k = 0; !humanUp(g) && k < 200; k++) stepAI(g);
  beginHuman(g);
  return g;
}
const UK = saveGame(war('UK')), GER = saveGame(war('GER'));
const of = (text: string): Game => loadGame(text)!;
const section = (p: Page, heading: string) => p.sections.find((s) => s.heading === heading);
const lines = (p: Page): string[] => p.sections.flatMap((s) => s.rows.flatMap((r) => r.lines));

describe('a carrier\'s aircraft stand with their fleet', () => {
  const g = of(UK);
  const forces = (): Page => { TC.load(UK); return TC.page('forces') as Page; };

  it('YOUR FORCES lists them under AIRCRAFT CARRIERS, and only fields that hold groups under AIRFIELDS', () => {
    const p = forces();
    const decks = section(p, 'AIRCRAFT CARRIERS')!.rows, fields = section(p, 'AIRFIELDS')!.rows;
    const mine = g.airFleets.filter((f) => f.nat === 'UK' && f.ftr + f.bmr >= 1);
    expect(decks.length).toBe(new Set(mine.filter(afloat).map((f) => f.ship)).size);
    expect(decks.length).toBeGreaterThan(1);
    expect(fields.length).toBe(new Set(mine.filter((f) => !afloat(f)).map((f) => f.base)).size);
    expect(fields.map((r) => r.title)).not.toContain('Highlands');
    for (const r of fields) expect(airPage(g, 'airfield', Number(r.buttons[0].act.split(':')[2]))!.title).not.toContain('NO AIRFIELD');
    expect(p.headline).toContain(`${fields.length} airfield`);
  });

  it('their button opens the aircraft of that fleet', () => {
    const home = section(forces(), 'AIRCRAFT CARRIERS')!.rows.find((r) => r.title === 'Home Fleet')!;
    expect(home.lines[0]).toMatch(/^2 air groups aboard its carriers: \d+ fighters, \d+ bombers\.$/);
    const wings = TC.page(home.buttons[0].act.slice('open:'.length)) as Page;
    expect(wings.title).toBe('THE AIRCRAFT OF THE HOME FLEET');
    expect(section(wings, 'THE WINGS')!.rows.length).toBe(2);
  });

  it('a kind of aircraft a field has none of is not counted there', () => {
    for (const r of [...section(forces(), 'AIRFIELDS')!.rows, ...section(forces(), 'AIRCRAFT CARRIERS')!.rows]) expect(r.lines[0], r.title).not.toMatch(/[ :]0 /);
  });

  it('a province with no airfield says so and how to lay one out, with no empty list under it', () => {
    const at = g.regions.find((r) => r.name === 'Highlands')!.id;
    const p = airPage(g, 'airfield', at)!;
    expect(p.title).toBe('NO AIRFIELD IN THE HIGHLANDS');
    expect(p.note).toMatch(/An engineer corps standing here can lay one out/);
    expect(p.note).not.toMatch(/fighter group/);
    expect(p.sections).toEqual([]);
  });
});

describe('"the" before a unit or a fleet', () => {
  it('stands only where English puts it: a fleet called by a letter takes none, nor does the wing named for it', () => {
    expect(['Force H', 'Force H strike wing', 'Force Z', 'Home Fleet', 'No. 5 Group', 'Force Publique expedition'].map(theUnit))
      .toEqual(['Force H', 'Force H strike wing', 'Force Z', 'the Home Fleet', 'No. 5 Group', 'the Force Publique expedition']);
  });

  it('an escort order and a group left without its patrol follow it', () => {
    for (const text of [UK, GER]) {
      const g = of(text);
      for (const f of g.airFleets.filter((x) => x.nat === g.human && x.ftr > 0)) for (const j of airGroupJobs(g, f.id)) {
        expect(`${j.label} ${j.forecast}`).not.toMatch(/the (No\. |Force [A-Z]\b|Kampfgeschwader|Jagdgeschwader|I+\. )/);
      }
    }
  });
});

describe('what is the same over every target is said once', () => {
  it('a list of fights for the sky says over its rows what wins one, and no row says it again', () => {
    const g = of(GER);
    const p = airPage(g, 'raid:superiority')!;
    expect(p.note.endsWith(skyWon())).toBe(true);
    expect(lines(p).some((l) => /^Fighter odds /.test(l))).toBe(true);
    expect(lines(p).join(' ')).not.toContain(skyWon());
    // The card of one raid still says it.
    const t = raidTargets(g, 'superiority')[0];
    expect(planRaid(g, 'superiority', t.id).effects.join(' ')).toContain(skyWon());
  });

  it('a list of places to scout says over its rows what a flight shows', () => {
    const g = of(GER);
    switchRaidFog(g, true);
    const p = airPage(g, 'raid:recon')!;
    expect(p.note.startsWith(SEEN_TWO)).toBe(true);
    expect(lines(p).length).toBeGreaterThan(0);
    expect(lines(p).join(' ')).not.toContain('photograph');
  });
});

describe('a raid too small to matter', () => {
  it('on troops: its card gives the exchange, and never calls it likely to succeed', () => {
    let small = 0, real = 0;
    for (const text of [UK, GER]) {
      const g = of(text);
      for (const kind of ['ground', 'line'] as const) for (const t of raidTargets(g, kind)) {
        const p = planRaid(g, kind, t.id);
        if (p.why) continue;
        if (/less than 1%|too few/.test(p.effects.join(' '))) {
          small++;
          expect(p.measure, t.name).toBe('Chance the raid costs the enemy more than it costs you');
          expect(p.verdict).not.toMatch(/succeed/i);
        } else if (!p.measure) real++;
      }
    }
    expect(small + real).toBeGreaterThan(3);
    expect(small).toBeGreaterThan(0);
  });

  it('the staff still names no such raid', () => {
    const g = of(GER);
    setStaffPick(g, true);
    for (const kind of ['ground', 'line']) {
      const head = airPage(g, `raid:${kind}`)?.sections[0];
      if (head?.heading === 'YOUR STAFF SUGGESTS') expect(head.rows.flatMap((r) => r.lines).join(' ')).not.toContain('too small to matter');
    }
  });
});
