// A live convoy night for the order desk's cloud test (Tools/convoy_desk/run.sh), from the game's own bridge: the very
// calls the 3D game makes (Rules/convoy-bridge.ts on the battle bridge's shared clock), a line in and a line out, so the
// desk in the test reads what it will read in the game and its orders are taken as the game takes them.
//
//   node live.mjs serve <night> <seed> <att|def>
//     night 0 to 4: the five set nights (TC.convoyOffer's). 5: the most a night of his own holds (20 boats, 16 escorts).
//     6: as great as a campaign's night has been (20 boats against 45 escorts), opened from a ticket as a campaign's is.
//   in:  {"tick":s}  {"speed":s}  {"order":{...}}  {"pace":{...}}  {"count":ms}  {"end":1}
//   out: TC.battleTick's view, TC.battleSpeed's answer, TC.convoyOrder's, TC.convoyPace's, TC.convoyCount's, TC.battleEnd's
//        (null before the night is over); { threw, at } where the bridge threw
import { createInterface } from 'node:readline';
import { nightAfter } from '../../../../src/battle/convoy/desk';
import { plainConvoyTicket } from '../../../../src/battle/convoy/ticket';
import '../../Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (globalThis as unknown as { TC: Record<string, Call> }).TC;
const NIGHTS = ['first-pack', 'radar', 'winter', 'trained', 'hunted'];

function open(which: number, seed: number, me: 'att' | 'def'): unknown {
  if (which < NIGHTS.length) return TC.convoyNightStart({ role: me, night: NIGHTS[which], seed });
  if (which === 5) return TC.convoyNightStart({ role: me, boats: 20, escorts: 16, radar: true, seed });
  const kit = { asdic: true, radar: true, hedgehog: false, groups: false };
  const t = plainConvoyTicket({
    title: 'A great convoy', sea: 'natl', year: 1941, month: 10, ships: 44,
    boats: [{ name: 'Pack', nat: 'GER', n: 20 }], escorts: [{ name: 'Escort force', nat: 'UK', n: 45 }],
    kit: { UK: kit, GER: { asdic: true, radar: false, hedgehog: false, groups: false } },
  }, seed, me);
  t.place.smart = true;
  type Settle = (sim: Parameters<typeof nightAfter>[0], night: { staff: { finish(): Parameters<typeof nightAfter>[2] } }, side: 'att' | 'def') => object;
  const settle: Settle = (sim, night, side) => ({ booked: false, after: nightAfter(sim, side, night.staff.finish(), false) });
  return TC.convoyStartOn(t, { open: true }, settle);
}

const [, , mode, which, seed, side] = process.argv;
if (mode === 'serve') {
  const say = (x: unknown): void => { process.stdout.write(`${JSON.stringify(x ?? null)}\n`); };
  say(open(Number(which), Number(seed), side === 'def' ? 'def' : 'att'));
  createInterface({ input: process.stdin }).on('line', (l) => {
    const q = JSON.parse(l) as { tick?: number; speed?: number; order?: Record<string, unknown>; pace?: Record<string, number>; count?: number; end?: number };
    // (a call the bridge throws at is answered too, so that the test can say which it was)
    try {
      if (q.tick !== undefined) say(TC.battleTick(q.tick));
      else if (q.speed !== undefined) say(TC.battleSpeed(q.speed));
      else if (q.order) say(TC.convoyOrder(q.order));
      else if (q.pace) say(TC.convoyPace(q.pace));
      else if (q.count !== undefined) say(TC.convoyCount(q.count));
      else say(TC.battleEnd());
    } catch (e) { say({ threw: String(e), at: l.slice(0, 200) }); }
  });
}
