// (The Pacific playtest, 24 December 2026.) The words of advice to corps that have no supplies. Words only: nothing
// here decides who is fed, and no rule reads it. The 3D game's to-do list prints it (campaign-bridge.ts).
import { shipWords } from './forgotten';
import { allied, byLorry, storesEnd } from './game';
import { closedTo, numberWord } from './navy';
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
  const far = new Map<string, number>(), back = new Set<string>(), barred = new Set<string>();
  let road = false, bySea = false, off = 0;
  const eaten = s.supply?.[me], near = new Set<string>();
  for (const id of [...new Set(regs)]) {
    const seen = new Set<number>([id]), q = [id], from = new Map<number, number>();
    for (let i = 0; i < q.length && q.length < 600; i++) for (const k of s.regions[q[i]].nb) if (!seen.has(k) && ours(s.regions[k])) { seen.add(k); q.push(k); from.set(k, q[i]); }
    // (The newcomer's playtest of 26 December 2026: Italian corps at Wad Medani, five provinces inland, were told to "keep a
    // fleet on the Red Sea" or to be lifted off by sea. The harbour was open: no lorry goes that far from it.)
    if (storesEnd(s, me, s.regions[id])) {
      far.set(s.regions[id].name, byLorry(s.regions[id], me));
      // (Ground that is still fed as the month ends, for that is when they are counted: Kassala, the next province back, lost
      // its lorries that very month, and the corps that had marched there laid down its arms all the same.)
      const eats = (k: number): boolean => k !== id && !!s.supply[me]?.[k], fed = q.find((k) => eats(k) && !storesEnd(s, me, s.regions[k], true)) ?? q.find(eats);
      if (fed !== undefined) back.add(s.regions[fed].name);
      continue;
    }
    const last = q.find((k) => k !== id && eaten?.[k] === 1);
    if (last !== undefined) {
      let n = 0;
      for (let k = last; k !== id; k = from.get(k)!) n++;
      near.add(s.regions[last].name); off = Math.max(off, n);
      continue;
    }
    const ports = q.map((k) => s.regions[k]).filter((r) => r.port && r.seas.length > 0);
    if (ports.length) {
      bySea = true;
      const shut = ports.flatMap((r) => r.seas).filter((z) => closedTo(s, z, me));
      if (shut.length) for (const z of shut) shutSeas.add(seaWhat(s.seas[z].name)); else {
        // (The same Italians: the Red Sea was open and Suez shut, so no fleet there would have brought a ship in.)
        const way = shipWords(s, me, s.regions[id]);
        if (way) barred.add(way); else openSeas.add(seaWhat(s.seas[ports[0].seas[0]].name));
      }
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
  if (far.size) {
    const all = [...far.keys()], alone = far.size === new Set(regs).size, who = !alone ? list(all.slice(0, 3)) : one ? 'It' : 'They', at = alone ? (one ? 'stands' : 'stand') : all.length > 1 ? 'lie' : 'lies';
    out.push(`${who} ${at} too far from your last railway or port: on such ground lorries carry supplies ${numberWord(Math.max(...far.values()))} provinces past it. March ${it} back${back.size ? ` towards ${[...back].slice(0, 2).join(' or ')}` : ' to ground your supplies reach'}.`);
    if (far.size === new Set(regs).size) return out[0];
  }
  if (near.size) out.push(`Supplies do not reach that far from your railways and harbours. March ${it} back to ${list([...near].slice(0, 3))}, the nearest ground they reach${near.size > 1 ? '' : `, ${off === 1 ? 'next door' : `${off} provinces away`}`}.`);
  if (road && far.size) out.push(`Enemy ground cuts the road to the others: take ${take.size > 0 && take.size <= 3 ? [...take].join(' or ') : 'it'}, or march them back as well.`);
  else if (road) out.push(take.size > 0 && take.size <= 3 ? `March ${it} back to ground your supplies reach, or take ${[...take].join(' or ')}: enemy ground there cuts the road.` : `March ${it} back to ground your supplies reach, or take the ground that cuts the road.`);
  // (Said once for all of them, and only where no sea he could open himself is named.)
  if (barred.size && !shutSeas.size && !openSeas.size) out.push([...barred][0]);
  if (shutSeas.size) out.push(`${road ? 'For those across the water, no' : 'No'} supply ship gets through: the enemy holds ${list([...shutSeas].slice(0, 3))}. Put a fleet there to open it, or lift ${road ? 'them' : it} off by sea.`);
  else if (openSeas.size) out.push(`${road ? 'Those across the water are' : far.size ? 'The others are' : one ? 'It is' : 'They are'} fed by sea: keep a fleet on ${list([...openSeas].slice(0, 3))} so the supply ships get through, or lift ${road ? 'them' : it} off by sea.`);
  if (bare.size && !shutSeas.size && !openSeas.size && !barred.size) out.push(`There is no harbour at ${list([...bare].slice(0, 3))} to land supplies: lift ${it} off by sea, or take a harbour.`);
  return out.length ? out.join(' ') : `March ${it} back to ground your supplies reach, or take the ground that cuts the road.`;
}

