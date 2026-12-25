// The game's own rules (Content/Rules/campaign-rules.js, the bundle the 3D game loads) in a pipe, for the live sea battle's
// cloud test: held in a bare engine and called with JSON text as FCampaignSession::CallBattle calls them.
//
//   node serve.mjs <campaign-rules.js>     a line in {"fn":"battleTick","args":[1]}, a line out: + and the answer's JSON
//                                          (null where it answers nothing), or - and why it failed
//   {"fn":"~spec","args":[place, size, "att"|"def", seed, "UK", "GER", night?]}: a battle of his own as the page would send it, the
//   place and the size by their number in TC.customOffer, both fleets picked by the computer
import { readFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import vm from 'node:vm';

const table = vm.createContext({});
vm.runInContext(readFileSync(process.argv[2], 'utf8'), table);
const call = (fn, args) => {
  table.args = JSON.stringify(args);
  return vm.runInContext(`JSON.stringify(TC[${JSON.stringify(fn)}].apply(TC, JSON.parse(args)))`, table) ?? 'null';
};

function spec(place, size, role, seed, me, them, night = false) {
  const offer = JSON.parse(call('customOffer', [{ sea: true, night }]));
  const where = offer.seaPlaces[place % offer.seaPlaces.length], big = offer.sizes[size % offer.sizes.length];
  const own = { domain: 'sea', place: where.id, size: big.id, role, kind: night ? 'night' : 'bomb', seed,
    me: { nat: me, kit: offer.kit, train: 1, buys: {}, works: 0 }, them: { nat: them, kit: offer.kit, train: 1, buys: {}, works: 0 } };
  for (const who of ['me', 'them']) own[who].buys = JSON.parse(call('customArmy', [own, who])).buys;
  return JSON.stringify(own);
}

for await (const line of createInterface({ input: process.stdin })) {
  let out;
  try {
    const { fn, args } = JSON.parse(line);
    out = '+' + (fn === '~spec' ? spec(...args) : call(fn, args));
  } catch (e) {
    out = '-' + String(e && e.message ? e.message : e).replace(/\s+/g, ' ');
  }
  process.stdout.write(out + '\n');
}
