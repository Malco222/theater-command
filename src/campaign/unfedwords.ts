// (The Pacific playtest, 24 December 2026.) The words of advice to corps that have no supplies. Words only: nothing
// here decides who is fed, and no rule reads it. The 3D game's to-do list prints it (campaign-bridge.ts).
import { allied } from './game';
import { closedTo } from './navy';
import { seaWhat } from './sea-words';
import type { Game, Region } from './types';

const list = (l: string[]): string => (l.length <= 1 ? l[0] ?? '' : `${l.slice(0, -1).join(', ')} and ${l[l.length - 1]}`);

/**
 * (The Pacific playtest, 24 December 2026.) What would feed corps that have no supplies, read from the map: the row
 * told an island's garrison to "march it back" and to "take the ground that cuts the road". Where the ground a corps
 * can walk without a fight holds a harbour of its own side, or is a whole island, its supplies come by sea: the sea
 * that is shut is named (navy.ts closedTo, the rule the supply ships sail by), with the two ways out the sea gives.
 * Where it holds no harbour, the road is cut: the enemy ground beside it that is a harbour, or that lies between it
 * and more ground of its own side, is named. Words only: nothing here decides who is fed.
 *
 * (The second night of whole campaigns, 26 December 2026: two Japanese corps at Kiating in Szechwan, a thousand miles up
 * the country and joined by road to Canton, were told that they are "fed by sea: keep a fleet on the South China Sea".)
 * Where that same ground holds a place his supplies do reach, they have gone past the end of the road: the nearest such
 * place is named, and how far it is.
 */
export function unfedAdvice(s: Game, me: string, regs: number[], one: boolean): string {
  const ours = (r: Region): boolean => r.ctrl === me || allied(s, r.ctrl, me);
  const it = one ? 'it' : 'them';
  const shutSeas = new Set<string>(), openSeas = new Set<string>(), bare = new Set<string>(), take = new Set<string>();
  let road = false, bySea = false, far = 0;
  const fed = s.supply?.[me], near = new Set<string>();
  for (const id of [...new Set(regs)]) {
    const seen = new Set<number>([id]), q = [id], from = new Map<number, number>();
    for (let i = 0; i < q.length && q.length < 600; i++) for (const k of s.regions[q[i]].nb) if (!seen.has(k) && ours(s.regions[k])) { seen.add(k); q.push(k); from.set(k, q[i]); }
    const back = q.find((k) => k !== id && fed?.[k] === 1);
    if (back !== undefined) {
      let n = 0;
      for (let k = back; k !== id; k = from.get(k)!) n++;
      near.add(s.regions[back].name); far = Math.max(far, n);
      continue;
    }
    const ports = q.map((k) => s.regions[k]).filter((r) => r.port && r.seas.length > 0);
    if (ports.length) {
      bySea = true;
      const shut = ports.flatMap((r) => r.seas).filter((z) => closedTo(s, z, me));
      if (shut.length) for (const z of shut) shutSeas.add(seaWhat(s.seas[z].name)); else openSeas.add(seaWhat(s.seas[ports[0].seas[0]].name));
    } else if (!q.some((k) => s.regions[k].nb.some((n) => !seen.has(n)))) {
      // Ground that ends at the water on every side, with no harbour on it.
      bySea = true;
      bare.add(s.regions[id].name);
    } else {
      road = true;
      for (const k of q) for (const n of s.regions[k].nb) {
        const r = s.regions[n];
        if (!seen.has(n) && !ours(r) && (r.port || r.nb.some((m) => !seen.has(m) && ours(s.regions[m])))) take.add(r.name);
      }
    }
  }
  const out: string[] = [];
  if (near.size) out.push(`Supplies do not reach that far from your railways and harbours. March ${it} back to ${list([...near].slice(0, 3))}, the nearest ground they reach${near.size > 1 ? '' : `, ${far === 1 ? 'next door' : `${far} provinces away`}`}.`);
  if (road) out.push(take.size > 0 && take.size <= 3 ? `March ${it} back to ground your supplies reach, or take ${[...take].join(' or ')}: enemy ground there cuts the road.` : `March ${it} back to ground your supplies reach, or take the ground that cuts the road.`);
  if (shutSeas.size) out.push(`${road ? 'For those across the water, no' : 'No'} supply ship gets through: the enemy holds ${list([...shutSeas].slice(0, 3))}. Put a fleet there to open it, or lift ${road ? 'them' : it} off by sea.`);
  else if (openSeas.size) out.push(`${road ? 'Those across the water are' : one ? 'It is' : 'They are'} fed by sea: keep a fleet on ${list([...openSeas].slice(0, 3))} so the supply ships get through, or lift ${road ? 'them' : it} off by sea.`);
  if (bare.size && !shutSeas.size && !openSeas.size) out.push(`There is no harbour at ${list([...bare].slice(0, 3))} to land supplies: lift ${it} off by sea, or take a harbour.`);
  return out.length ? out.join(' ') : `March ${it} back to ground your supplies reach, or take the ground that cuts the road.`;
}

