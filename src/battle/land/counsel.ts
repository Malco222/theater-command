// An opening the chief of staff points out while the player commands (release 2, the land rule row `opening`): one order,
// for one block of his, that his staff has thought through and expects much of. Every half minute it takes the battle as
// it stands, as far as his side knows it, and fights each likely order out on copies of it (ahead.ts) a minute on, with
// other dice; where one clearly beats leaving things as they are, that is the opening. He gives the order, or lets it go.
//
// Why so and by no rule of thumb: in test battles orders given by a simple rule (always the flank, always two on one, all
// at one enemy) won him FEWER battles than giving none. Orders thought through so, with only what his side could see and
// time for him to read them, won him 272 of 420 battles instead of 226, with fewer than two orders a battle.
//
// Like a chess player's second who whispers only when he sees a strong move, and has played it out in his head first.
//
// It gives no order and writes nothing in the battle, nor draws its dice: with it or without it the same battle is fought
// until he follows it (tests/land-counsel.test.ts). The work is done in small pieces, between the battle's own steps.

import { aspectOf, dist } from '../core/geometry';
import type { Side } from '../core/types';
import { hashString } from '../../core/rng';
import { aheadOf } from './ahead';
import { outlook, type OutlookWord } from './outlook';
import type { LandBattle } from './sim';
import type { LandUnit } from './units';

/** What makes it an opening, for the words: the first of these that is true as it is told. */
export type OpeningWhy = 'wavering' | 'flank' | 'held' | 'apart' | 'near';

export interface Opening {
  /** Counts up from 1 in a battle: a new number is a new opening. */
  n: number;
  /** The battle time it was found at, and until when it is offered. */
  t: number;
  until: number;
  /** His block, the enemy it should attack, and his other block that is on that enemy (`held`, `flank`). */
  unit: number;
  target: number;
  by?: number;
  why: OpeningWhy;
  /** What the attack would be like, as his pointer says it (outlook.ts); none where that has no honest word. */
  word?: OutlookWord;
}

export const COUNSEL = {
  /** Battle seconds: the first look, from one look's start to the next, and how long an opening is offered. */
  from: 20, every: 30, offered: 15,
  /** An opening found later than this after its look began is let go: the field has moved on. */
  stale: 12,
  /** In the thinking the order goes this long after the look (he has to read it), and is fought out for `ahead` in all. */
  late: 12, ahead: 60,
  /** The likely orders tried, the nearest first; an enemy that is already on another of his blocks counts as `shared` metres nearer. */
  tries: 6, reach: 1300, shared: 400,
  /** Those that did best go again with other dice, this many of them; the first round has one set of dice, the second two
   * more. (Four of them won no more battles, 74 of the same 120, for half as much work again.) */
  again: 2, dice: 3,
  /** Only an attack his pointer would call one of these is thought through: the staff does not send him where his own screen says it is a bad trade. */
  words: ['good', 'even'] as readonly OutlookWord[],
  /** The least that must be won for it to be told: his lead in how near the armies are to breaking, on average. */
  least: 0.02,
  /** Nothing within this of a known enemy: nobody to send. */
  near: 900,
  /** What an end counts for, either way, against a lead of 0 to 1.2 while both still stand. */
  end: 1.5, most: 1.2,
};

const stands = (u: LandUnit): boolean => u.state === 'steady' || u.state === 'wavering';

/** The enemy blocks his staff may count on: met, in sight, standing (a battery known only by its fire's circle is not). */
const foesOf = (b: LandBattle, me: Side): LandUnit[] => b.units.filter((e) => e.side !== me && stands(e) && !e.hid && b.known(e) && !b.ring(e));

/** His blocks that could be sent: standing, no guns, no fort, no small team, and none that is about an order of his own. */
const free = (b: LandBattle, me: Side): LandUnit[] =>
  b.units.filter((u) => u.side === me && stands(u) && u.kind !== 'art' && u.kind !== 'fort' && !u.team && !(u.taken && (u.order || u.orderAt !== undefined)));

interface Try { unit: number; target: number; sum: number; n: number }

export class Counsel {
  /** The opening offered now, if any. */
  opening: Opening | null = null;
  /** The copy the look under way is thought through on, and when it was taken. */
  private at: LandBattle | null = null;
  private lookAt = -Infinity;
  /** When an opening on offer was last held against his pointer's word. */
  private askedAt = -Infinity;
  private tries: Try[] = [];
  /** Left alone, by set of dice; and the copies as they stand at the moment the order goes, for up to there nothing differs. */
  private base: number[] = [];
  private alone: LandBattle[] = [];
  private jobs: { t: Try | null; die: number }[] = [];
  private again = false;
  private run: { b: LandBattle; job: { t: Try | null; die: number }; until: number } | null = null;
  private told = 0;

  constructor(private readonly me: Side) {}

  /**
   * Goes on thinking, at most `steps` steps of a copy, and looks after the opening offered. True while there is more to do
   * at once; false where it waits for the battle to go on.
   */
  work(b: LandBattle, steps: number): boolean {
    this.keep(b);
    if (b.over || b.setup || b.aftermath || b.t <= 0) { this.drop(); this.opening = null; return false; }
    if (!this.at) {
      if (b.t < COUNSEL.from || b.t - this.lookAt < COUNSEL.every || this.opening) return false;
      if (!this.look(b)) return false;
    }
    if (b.t - this.lookAt > COUNSEL.stale) { this.drop(); return false; }
    try {
      return this.think(b, steps);
    } catch {
      // (a copy that could not be fought on without what was taken out of it: this look says nothing)
      this.drop();
      return false;
    }
  }

  private drop(): void { this.at = null; this.run = null; this.jobs = []; this.tries = []; this.base = []; this.alone = []; this.again = false; }

  /**
   * An opening is offered while it is one: in time, both blocks standing, the enemy in sight, his block still free, and
   * (asked once a battle second) his own pointer not calling it a bad trade by now: 5 of 34 offers turned so before their
   * fifteen seconds were up (the land testers, 26 December 2026).
   */
  private keep(b: LandBattle): void {
    const o = this.opening;
    if (!o) return;
    const asks = b.t - this.askedAt >= 1;
    if (asks) this.askedAt = b.t;
    if (b.t > o.until || !this.holds(b, o.unit, o.target) || (asks && !this.said(b, o.unit, o.target))) this.opening = null;
  }
  /** His pointer's word on that attack now, where it is one the staff may point out. */
  private said(b: LandBattle, unit: number, target: number): OutlookWord | undefined {
    const word = outlook(b, [unit], target, this.me)?.word;
    return word && COUNSEL.words.includes(word) ? word : undefined;
  }
  private holds(b: LandBattle, unit: number, target: number): boolean {
    return free(b, this.me).some((u) => u.id === unit) && foesOf(b, this.me).some((e) => e.id === target);
  }

  /** A look begins: the copy, and the likely orders. False where there is nobody to send, or nobody to send him at. */
  private look(b: LandBattle): boolean {
    const mine = free(b, this.me), foes = foesOf(b, this.me);
    if (!mine.some((u) => foes.some((e) => dist(u.x, u.y, e.x, e.y) < COUNSEL.near))) return false;
    const likely: { unit: number; target: number; far: number }[] = [];
    for (const u of mine) {
      const by = foes.map((e) => ({ e, d: dist(u.x, u.y, e.x, e.y) })).filter((x) => x.d < COUNSEL.reach).sort((x, y) => x.d - y.d || x.e.id - y.e.id).slice(0, 2);
      for (const { e, d } of by) {
        // (what it is doing already is no news)
        if (u.order?.kind === 'attack' && u.order.target === e.id && u.engaged === e.id) continue;
        if (!this.said(b, u.id, e.id)) continue;
        likely.push({ unit: u.id, target: e.id, far: d - (e.engaged !== undefined && e.engaged !== u.id ? COUNSEL.shared : 0) });
      }
    }
    this.lookAt = b.t;
    if (!likely.length) return false;
    this.at = aheadOf(b);
    this.at.asKnownTo(this.me);
    this.tries = likely.sort((x, y) => x.far - y.far || x.unit - y.unit || x.target - y.target).slice(0, COUNSEL.tries).map(({ unit, target }) => ({ unit, target, sum: 0, n: 0 }));
    this.jobs = [...Array.from({ length: COUNSEL.dice }, (_, die) => ({ t: null, die })), ...this.tries.map((t) => ({ t, die: 0 }))];
    return true;
  }

  /** The copies fought on; the next one begun, the second round, and at the end the opening. */
  private think(b: LandBattle, steps: number): boolean {
    for (let left = steps; left > 0;) {
      if (!this.run) {
        const job = this.jobs.shift();
        if (!job) {
          if (this.again || !this.tries.length) { this.tell(b); return false; }
          this.again = true;
          this.tries = this.tries.sort((x, y) => y.sum - x.sum).slice(0, COUNSEL.again);
          for (const t of this.tries) for (let die = 1; die < COUNSEL.dice; die++) this.jobs.push({ t, die });
          continue;
        }
        // (left alone from the look on; with an order from the moment it goes, out of the same dice's copy left alone)
        const c = aheadOf(job.t ? this.alone[job.die] : this.at!);
        if (!job.t) c.rollAnew(hashString(`counsel:${b.ticket.seed}:${Math.round(this.lookAt * 10)}:${job.die}`));
        // (an order the rules would not take is none)
        else if (!c.over && !c.aftermath && !c.command({ do: 'attack', units: [job.t.unit], target: job.t.target }, this.me)) { this.tries = this.tries.filter((t) => t !== job.t); this.jobs = this.jobs.filter((j) => j.t !== job.t); continue; }
        this.run = { b: c, job, until: this.lookAt + COUNSEL.ahead };
      }
      const R = this.run, c = R.b;
      if (!R.job.t && !this.alone[R.job.die] && (c.t >= this.lookAt + COUNSEL.late - 1e-6 || c.over || c.aftermath)) this.alone[R.job.die] = aheadOf(c);
      // (once an army has broken the day is decided, and with the row `pursue` the copy waits there for the player's word)
      if (!c.over && !c.aftermath && c.t < R.until - 1e-6) { c.step(); left--; continue; }
      const v = this.lead(c);
      if (R.job.t) { R.job.t.sum += v - this.base[R.job.die]; R.job.t.n++; } else this.base[R.job.die] = v;
      this.run = null;
    }
    return true;
  }

  /** How the battle stands for him: how much nearer the other army is to breaking than his own. */
  private lead(c: LandBattle): number {
    const winner = c.over?.winner ?? c.aftermath?.winner;
    if (winner) return winner === this.me ? COUNSEL.end : -COUNSEL.end;
    return Math.min(COUNSEL.most, c.breaking(this.me === 'att' ? 'def' : 'att')) - Math.min(COUNSEL.most, c.breaking(this.me));
  }

  /** The look is over: the best of them is the opening, where it is worth telling and still there. */
  private tell(b: LandBattle): void {
    const best = this.tries.map((t) => ({ ...t, gain: t.sum / t.n })).sort((x, y) => y.gain - x.gain)[0];
    this.drop();
    if (!best || best.gain <= COUNSEL.least || !this.holds(b, best.unit, best.target)) return;
    // (the thinking took its seconds: what looked good then may be COSTLY by his own pointer now)
    const word = this.said(b, best.unit, best.target);
    if (!word) return;
    this.askedAt = b.t;
    const u = b.unit(best.unit)!, e = b.unit(best.target)!, other = b.units.find((x) => x.side === this.me && x !== u && stands(x) && x.kind !== 'art' && !x.team && (e.engaged === x.id || x.engaged === e.id));
    const from = (x: LandUnit): string => aspectOf(e.face, e.x, e.y, x.x, x.y), side = !!other && from(other) === 'front' && from(u) !== 'front';
    const apart = !b.units.some((x) => x !== e && x.side === e.side && stands(x) && b.known(x) && !x.hid && x.kind !== 'art' && dist(x.x, x.y, e.x, e.y) < COUNSEL.near);
    const why: OpeningWhy = e.state === 'wavering' ? 'wavering' : side ? 'flank' : other ? 'held' : apart ? 'apart' : 'near';
    this.opening = { n: ++this.told, t: b.t, until: b.t + COUNSEL.offered, unit: u.id, target: e.id, ...(other ? { by: other.id } : {}), why, word };
  }
}
