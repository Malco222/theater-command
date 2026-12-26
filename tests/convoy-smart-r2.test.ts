// A smart night (release 2; Brian, 26 December 2026: "I want them to all play our smart and logically"): the wolf pack
// and the convoy's escorts each fight to a standing plan (src/battle/convoy/sim.ts, "A smart night"). Switched by the
// ticket's place.smart: left out, the night is the one it was (the thirteen files convoy-*-r2 hold it, and the same
// night was compared with the night before this work, event by event, when it was written).
import { describe, expect, it } from 'vitest';
import { StaffRun, staffNights } from '../src/battle/convoy/calibrate';
import { CONVOY_PRACTICE, convoyPracticeTicket } from '../src/battle/convoy/practice';
import { ConvoySim, DEPTH_WORDS, PACK_WORDS, SCREEN_WORDS } from '../src/battle/convoy/sim';
import type { ConvoyTicket } from '../src/battle/convoy/types';
import type { FieldEvent, Side } from '../src/battle/core/types';

const FIRST = 0, RADAR = 1;
/** A practice night's ticket, smart where asked (true, or one side alone). */
function ticket(night: number, seed: number, human: Side | null, smart?: boolean | Side): ConvoyTicket {
  const t = convoyPracticeTicket(CONVOY_PRACTICE[night], seed, human);
  return smart === undefined ? t : { ...t, place: { ...t.place, smart } };
}
/** The night fought out, every event its side's page was told kept. */
function fight(t: ConvoyTicket, as?: Side, each?: (s: ConvoySim, tick: number) => void): { sim: ConvoySim; events: FieldEvent[] } {
  const sim = new ConvoySim(t), events: FieldEvent[] = [];
  let k = 0;
  while (!sim.over && k < 100_000) { each?.(sim, k); sim.advance(); events.push(...sim.view(as).events); k++; }
  return { sim, events };
}
const SEEDS = [11, 7930, 15849, 23768, 31687, 39606];

describe('the switch', () => {
  it('left out, a side has no standing plan and a plan ordered is refused in words', () => {
    const sim = new ConvoySim(ticket(RADAR, 5, 'def'));
    expect(sim.view('def').standing).toBeUndefined();
    expect(sim.command({ do: 'convoy:plan', screen: 'hard' }, 'def')).toBe(false);
    const told = sim.view('def').events.find((e) => e.what === 'sea:order');
    expect(told?.text).toBe('Standing plans are not in use tonight: order each ship herself.');
    expect(told?.extra).toMatchObject({ ok: false, do: 'convoy:plan' });
  });

  it('on, each side sees its own plan and never the other\'s, and the whole picture none', () => {
    const sim = new ConvoySim(ticket(RADAR, 5, 'def', true));
    // (his staff's plan until he gives one of his own)
    expect(sim.view('def').standing).toMatchObject({ by: 'staff', screen: 'balanced', away: 0 });
    expect(sim.view('att').standing).toMatchObject({ by: 'staff', pack: 'will', depth: 'captain', radar: false });
    expect(sim.view('def').standing).not.toHaveProperty('pack');
    expect(sim.view().standing).toBeUndefined();
  });

  it('one side alone can be given its wits, for the tables', () => {
    const sim = new ConvoySim(ticket(RADAR, 5, null, 'def'));
    expect(sim.view('def').standing).toBeDefined();
    expect(sim.view('att').standing).toBeUndefined();
  });

  it('the same smart night twice is the same night', () => {
    const a = fight(ticket(RADAR, 21, null, true)), b = fight(ticket(RADAR, 21, null, true));
    expect(JSON.stringify(a.events)).toBe(JSON.stringify(b.events));
    expect(a.sim.counts).toEqual(b.sim.counts);
  });
});

describe('the escorts', () => {
  it('as they were, his own escorts never leave the screen by themselves; smart, they hunt what they find and say so', () => {
    const old = fight(ticket(RADAR, 11, 'def'), 'def');
    expect(old.sim.tally.hunts).toBe(0);
    const now = fight(ticket(RADAR, 11, 'def', true), 'def');
    expect(now.sim.tally.hunts).toBeGreaterThan(3);
    const left = now.events.filter((e) => e.what === 'sea:order' && (e.extra as { own?: boolean }).own);
    expect(left.length).toBeGreaterThan(0);
    expect(left[0].text).toMatch(/^Escort \d+ leaves the screen to hunt Boat \d+\.$/);
    expect(now.events.some((e) => /gives up the hunt for Boat \d+ and goes back to the convoy\.$/.test(e.text ?? ''))).toBe(true);
  });

  it('smart, they lose far fewer ships to the same wolf pack on a radar night', () => {
    let old = 0, now = 0;
    for (const seed of SEEDS) { old += fight(ticket(RADAR, seed, null)).sim.counts.mv; now += fight(ticket(RADAR, seed, null, 'def')).sim.counts.mv; }
    expect(now).toBeLessThan(old * 0.6);
  });

  it('never more away from the screen than the plan lets go', () => {
    let most = 0, cap = 0;
    fight(ticket(RADAR, 23768, 'def', true), 'def', (s) => {
      const p = s.view('def').standing!;
      // (a boat at the convoy's side is hunted whoever else is away, up to three in four of the guard: sim.ts AWAY_NEAR.
      // Since the periscope rule of 26 December an escort that sights a periscope a few hundred metres off goes for it
      // by that rule too, so this night sees five of six away for a moment)
      const near = Math.ceil(0.75 * s.units.filter((u) => u.kind === 'dd' && u.state !== 'gone').length);
      most = Math.max(most, p.away! - Math.max(p.most!, near - 1));
      cap = Math.max(cap, p.most!);
    });
    // (a hunt that began before the cap fell is run out, so one over is seen; never two)
    expect(most).toBeLessThanOrEqual(1);
    expect(cap).toBeLessThanOrEqual(4);
  });

  it('take the screen\'s plan from him, in his page\'s words, and hand it back', () => {
    const sim = new ConvoySim(ticket(RADAR, 5, 'def', true));
    expect(sim.command({ do: 'convoy:plan', screen: 'hard' }, 'def')).toBe(true);
    expect(sim.view('def').events.at(-1)).toMatchObject({ what: 'sea:order', text: SCREEN_WORDS.hard, extra: { ok: true, do: 'convoy:plan', plan: { screen: 'hard', by: 'player' } } });
    // (the pack's plan is not his to give)
    expect(sim.command({ do: 'convoy:plan', pack: 'hold' }, 'def')).toBe(false);
    expect(sim.view('def').events.at(-1)?.text).toBe('That plan is not your side\'s to give.');
    expect(sim.view('def').standing?.screen).toBe('hard');
  });

  it('an escort ordered back keeps its station a quarter of an hour, and BY THE PLAN frees it at once', () => {
    const sim = new ConvoySim(ticket(RADAR, 5, 'def', true));
    const e = sim.units.find((u) => u.kind === 'dd')!;
    expect(sim.command({ do: 'convoy:screen', units: [e.id] }, 'def')).toBe(true);
    expect(sim.view('def').events.at(-1)?.text).toMatch(/goes back to its station round the convoy, and keeps it for a quarter of an hour\.$/);
    expect(sim.deskOf('def')[e.id].stayFor).toBe(900);
    expect(sim.command({ do: 'convoy:free', units: [e.id] }, 'def')).toBe(true);
    expect(sim.view('def').events.at(-1)?.text).toBe(`${e.name} is free to hunt by the screen's plan again.`);
    expect(sim.deskOf('def')[e.id].stayFor).toBeUndefined();
    // (and on a night without plans the order is refused in words)
    const old = new ConvoySim(ticket(RADAR, 5, 'def'));
    expect(old.command({ do: 'convoy:free', units: [e.id] }, 'def')).toBe(false);
    expect(old.view('def').events.at(-1)?.text).toBe(`${e.name} can't follow a standing plan: none is in use tonight.`);
  });
});

describe('the wolf pack', () => {
  it('smart, it sinks more of a radar-screened convoy than the pack that kept surfacing into the radar', () => {
    let old = 0, now = 0;
    for (const seed of SEEDS) { old += fight(ticket(RADAR, seed, null)).sim.counts.mv; now += fight(ticket(RADAR, seed, null, 'att')).sim.counts.mv; }
    expect(now).toBeGreaterThan(old * 1.2);
  });

  it('learns of the escorts\' radar by being found from beyond sight, is told so once, and goes under from then', () => {
    const { sim, events } = fight(ticket(RADAR, 11, 'att', true), 'att');
    const learnt = events.filter((e) => e.what === 'sea:plan' && /the escorts have radar/.test(e.text ?? ''));
    expect(learnt.length).toBe(1);
    expect(learnt[0].text).toMatch(/^Boat \d+ is found on the surface from beyond any lookout's sight: the escorts have radar\. From now on each captain left to his own call attacks submerged\.$/);
    expect(sim.view('att').standing?.radar).toBe(true);
    // (the page's own event, not the scene's: the whole picture's views never carry it)
    expect(fight(ticket(RADAR, 11, null, true)).events.some((e) => e.what === 'sea:plan')).toBe(false);
  });

  it('with no radar against it, never learns of any and stays on the surface plan', () => {
    const { sim } = fight(ticket(FIRST, 11, 'att', true), 'att');
    expect(sim.view('att').standing?.radar).toBe(false);
  });

  it('HOLD OFF keeps every boat out of the attack until SEND THEM IN NOW', () => {
    const t = ticket(FIRST, 11, 'att', true);
    const held = fight(t, 'att', (s, k) => { if (k === 0) s.command({ do: 'convoy:plan', pack: 'hold' }, 'att'); });
    expect(held.sim.tally.salvoes).toBe(0);
    expect(held.sim.counts.mv).toBe(0);
    let sent = -1;
    const go = fight(t, 'att', (s, k) => {
      if (k === 0) s.command({ do: 'convoy:plan', pack: 'hold' }, 'att');
      if (sent < 0 && (s.view('att').standing?.waiting ?? 0) >= 3) { expect(s.command({ do: 'convoy:plan', go: true }, 'att')).toBe(true); sent = k; }
    });
    expect(sent).toBeGreaterThan(0);
    expect(go.events.some((e) => e.what === 'sea:plan' && /^Boats? .* go(es)? in /.test(e.text ?? ''))).toBe(true);
    expect(go.sim.tally.salvoes).toBeGreaterThan(0);
  });

  it('takes the pack\'s plan in his page\'s words, and refuses SEND THEM IN with no boat waiting', () => {
    const sim = new ConvoySim(ticket(FIRST, 5, 'att', true));
    expect(sim.command({ do: 'convoy:plan', pack: 'together', depth: 'under' }, 'att')).toBe(true);
    expect(sim.view('att').events.at(-1)?.text).toBe(`${PACK_WORDS.together} ${DEPTH_WORDS.under}`);
    expect(sim.command({ do: 'convoy:plan', go: true }, 'att')).toBe(false);
    expect(sim.view('att').events.at(-1)?.text).toBe('No boat is waiting to go in.');
    expect(sim.command({ do: 'convoy:plan', staff: true }, 'att')).toBe(true);
    expect(sim.view('att').standing?.by).toBe('staff');
  });

  it('a boat under his order is his until HER CAPTAIN\'S OWN hands her back', () => {
    const sim = new ConvoySim(ticket(FIRST, 5, 'att', true));
    for (let k = 0; k < 40; k++) sim.advance();
    const b = sim.view('att').units.find((u) => u.kind === 'ss' && u.state === 'steady')!;
    expect(sim.command({ do: 'convoy:dive', units: [b.id] }, 'att')).toBe(true);
    expect(sim.view('att').units.find((u) => u.id === b.id)!.extra.order).toBe('dive');
    expect(sim.command({ do: 'convoy:free', units: [b.id] }, 'att')).toBe(true);
    const v = sim.view('att');
    expect(v.events.at(-1)?.text).toBe(`${b.name} is her captain's to fight again.`);
    expect(v.units.find((u) => u.id === b.id)!.extra.order).toBeUndefined();
    expect(sim.command({ do: 'convoy:free', units: [b.id] }, 'att')).toBe(true);
    expect(sim.view('att').events.at(-1)?.text).toBe(`${b.name} is her captain's to fight already.`);
  });

  it('says which tubes fired, for the scene: the bow\'s, or the stern\'s for one torpedo at a ship abaft the beam', () => {
    const { events } = fight(ticket(FIRST, 11, null, true));
    const tubes = events.filter((e) => e.what === 'sea:torpedo').map((e) => (e.extra as { tube?: string }).tube);
    expect(tubes.length).toBeGreaterThan(5);
    for (const t of tubes) expect(['bow', 'stern']).toContain(t);
  });
});

describe('both sides smart', () => {
  it('about a ship a boat or fewer on a radar night, and the hunters win where they are many and trained', () => {
    let sunk = 0;
    for (const seed of SEEDS.slice(0, 4)) sunk += fight(ticket(RADAR, seed, null, true)).sim.counts.mv;
    // (eight boats: the design's "about one ship sunk per attacking boat a night", convoy.json)
    expect(sunk / 4).toBeGreaterThan(2);
    expect(sunk / 4).toBeLessThan(12);
    const hunted = fight(ticket(4, 11, null, true)).sim;
    expect(hunted.over!.winner).toBe('def');
    expect(Object.values(hunted.counts.ss).reduce((a, b) => a + b, 0)).toBeGreaterThanOrEqual(2);
  });
});

describe('the night\'s pace', () => {
  it('is quiet at dusk, and a scene from a torpedo hit that both sides are told of', () => {
    const sim = new ConvoySim(ticket(FIRST, 11, 'def', true));
    expect(sim.tempo('def')).toBe('quiet');
    let hit = false, k = 0;
    while (!sim.over && !hit && k++ < 100_000) { sim.advance(); hit = sim.view('def').events.some((e) => e.what === 'sea:torpedoHit'); }
    expect(hit).toBe(true);
    expect(sim.tempo('def')).toBe('scene');
    expect(sim.tempo('att')).toBe('scene');
  });

  it('reading it changes nothing: the night asked every tick is the night never asked', () => {
    const t = ticket(RADAR, 21, 'def', true);
    const a = fight(t, 'def'), b = fight(t, 'def', (s) => { s.tempo('def'); s.tempo('att'); s.deskOf('def'); void s.centre; });
    expect(JSON.stringify(b.events)).toBe(JSON.stringify(a.events));
  });
});

describe('the staff\'s own nights, fought a little at a time', () => {
  it('come to the same as fought all at once, however they are cut up', () => {
    const t = ticket(FIRST, 77, 'def', true);
    const whole = staffNights(t, 4);
    const run = new StaffRun(t, 4);
    let calls = 0;
    expect(run.share).toBe(0);
    while (!run.work(977)) { calls++; expect(run.share).toBeGreaterThan(0); expect(run.share).toBeLessThan(1); }
    expect(calls).toBeGreaterThan(10);
    expect(run.share).toBe(1);
    expect(run.finish()).toEqual(whole);
  });
});
