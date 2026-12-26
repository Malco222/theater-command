// Plays both doors into a live sea battle through the bundled rules (see run.sh).
import { readFileSync } from 'node:fs';
import vm from 'node:vm';

const [, , bundle, ...rest] = process.argv;
const words = rest.includes('words');
const code = readFileSync(bundle, 'utf8');

let checks = 0, failed = 0;
const ok = (is, what, got) => { checks++; if (!is) { failed++; console.log('FAILED ' + what + (got === undefined ? '' : ': ' + JSON.stringify(got).slice(0, 400))); } };
const say = (...a) => { if (words) console.log(...a); };

/** The rules as the game holds them: a bare engine, and calls that take and give JSON text (FCampaignSession::CallBattle). */
function table() {
  const c = vm.createContext({});
  vm.runInContext(code, c);
  return (fn, ...args) => {
    c.args = JSON.stringify(args);
    const out = vm.runInContext(`JSON.stringify(TC[${JSON.stringify(fn)}].apply(TC, JSON.parse(args)))`, c);
    return out === undefined ? null : JSON.parse(out);
  };
}
const text = (x) => typeof x === 'string' && x.length > 0;
const isCard = (after) => !!after && text(after.level) && Array.isArray(after.lines) && after.lines.length > 0 && after.lines.every(text) && text(after.expected);

/** A live battle from its opening to its hand back, as ASeaBattle drives it: his fleet sent at the enemy, four seconds a tick. */
function fight(TC, st, { staffAt = Infinity } = {}) {
  ok(st && st.field && st.head && st.look && st.view && st.view.sea, 'a start answers field, head, look and view', st && Object.keys(st));
  ok(text(st.head.title) && text(st.head.date) && st.head.att.ships && st.head.def.ships, 'the head names the battle and its ships', st.head);
  ok(Number.isFinite(st.look.lat) && Number.isFinite(st.look.lon) && st.look.when.year > 1930 && st.look.when.month >= 0 && st.look.when.month < 12, 'the look has its place and month', st.look);
  const units = st.view.units, me = st.view.me, his = units.filter((u) => u.side === me), foes = units.filter((u) => u.side !== me);
  ok(his.length > 0 && foes.length > 0 && units.every((u) => text(u.nat)), 'both sides have ships, each with whose she is');
  TC('battleSpeed', 1);
  ok(TC('battleOrder', { do: 'attack', units: his.map((u) => u.id), target: foes[0].id }).ok === true, 'his fleet takes an order');
  let v = st.view, n = 0, handed = false;
  while (!v.over && n < 600) {
    if (n === 1) ok(his.some((u) => v.sea.orders[u.id]) && !foes.some((u) => v.sea.orders[u.id]), 'the view says his orders and none of the enemy\'s');
    if (!handed && v.t >= staffAt) { ok(TC('battleOrder', { do: 'dice' }).ok === true, 'the staff takes the rest'); handed = true; }
    v = TC('battleTick', 4); n++;
    ok(v && v.sea && v.sea.chance >= 0 && v.sea.chance <= 1, 'every view has the desk\'s part', v && v.sea);
  }
  ok(!!v.over, 'the battle ends by itself', { t: v.t, n });
  const end = TC('battleEnd');
  ok(end && isCard(end.after), 'the hand back has its card', end);
  if (end && end.after) say(`   ${end.after.level}. ${end.after.lines.join(' ')} ${end.after.expected}`);
  return end;
}

// ---- A battle of his own -------------------------------------------------------------------------------------------
function ownBattle() {
  const TC = table();
  const shut = TC('customOffer'), offer = TC('customOffer', { sea: true });
  ok(shut.sea.open === false && text(shut.sea.why) && !shut.seaPlaces, 'without the switch the sea is shown and locked');
  ok(offer.sea.open === true && offer.sea.buys.length === 4 && offer.seaPlaces.length > 0, 'with it the sea is open');
  ok(offer.sea.buys.every((b) => text(b.kind) && text(b.label) && text(b.blurb) && b.cost > 0), 'the price list has names, words and prices', offer.sea.buys);
  ok(offer.sizes.every((s) => s.sea > 0 && text(s.seaBlurb)), 'each size has a treasury at sea');
  ok(offer.nations.every((n) => Array.isArray(n.ships)), 'each nation says what it can sail');
  const sail = offer.nations.filter((n) => n.ships.length > 0), two = sail[0].nat !== 'UK' ? [sail[0].nat, 'UK'] : ['UK', sail[1].nat];
  let fought = 0;
  for (const size of offer.sizes) for (const role of ['att', 'def']) {
    const place = offer.seaPlaces[(fought * 3) % offer.seaPlaces.length];
    const spec = { domain: 'sea', place: place.id, size: size.id, role, kind: 'bomb', me: { nat: two[0], kit: offer.kit, train: 1, buys: {}, works: 0 }, them: { nat: two[1], kit: offer.kit, train: 1, buys: {}, works: 0 } };
    ok(TC('customCheck', spec).ok === false, 'an empty fleet cannot sail');
    for (const who of ['them', 'me']) { const pick = TC('customArmy', spec, who); ok(pick.spent <= pick.budget && Object.keys(pick.buys).length > 1 && pick.works === 0, 'the computer picks a fleet inside its treasury', pick); spec[who].buys = pick.buys; }
    const check = TC('customCheck', spec);
    ok(check.ok === true && check.why === null && check.me.budget === size.sea && check.me.count <= check.me.room, 'the pick can sail', check);
    say(`${size.name}, ${place.name}, ${role}: ${JSON.stringify(spec.me.buys)}`);
    const start = TC('customSeaStart', { ...spec, seed: 1000 + fought });
    fight(TC, start, fought % 3 === 2 ? { staffAt: 60 } : {});
    fought++;
  }
  // A pick that cannot sail: nothing starts, and the rules say why in a sentence he can read.
  const bad = { domain: 'sea', place: 'nsea', size: 'clash', role: 'att', me: { nat: 'UK', buys: { bb: 5 } }, them: { nat: 'GER', buys: null } };
  ok(TC('customSeaStart', bad) === null && /treasury/.test(TC('customWhy')), 'a fleet over its treasury does not sail, and says why', TC('customWhy'));
}

// ---- The card at a month's end -------------------------------------------------------------------------------------
function month() {
  const TC = table();
  // Germany's grand campaign from its first day: his fleets are at sea against Poland's, and later Britain's.
  TC('start', { human: 'GER', from: 1, view: 'grand', seed: 7 });
  ok(TC('seaMode', 'never').mode === 'never' && TC('seaMode', 'ask').mode === 'ask', 'the month asks when told to');
  let met = 0, after = 0, fallen = false;
  const shown = [];
  for (let k = 0; k < 24 && after < 3 && !fallen; k++) {
    const before = TC('save').text;
    let out = TC('endMonth');
    ok(Array.isArray(out.steps) && 'month' in out && Array.isArray(out.headlines), 'a month\'s answer has its shape, met or not');
    if (met) after++;
    if (!out.sea) { ok(!!out.view, 'a month that met nobody ends with its view'); fallen = !!out.fallen; continue; }
    met++;
    const s = out.sea;
    ok(!out.view && out.month === null && out.steps.length === 0, 'a stopped month has no view: the table stands');
    ok(TC('save').text === before, 'nothing of the month has happened yet');
    ok([s.key, s.title, s.date, s.zoneName, s.words, s.staff, s.mine.line, s.theirs.line, s.mine.name, s.theirs.name].every(text), 'the card has its words', s);
    ok(s.chance >= 0 && s.chance <= 1, 'and the staff\'s chance', s.chance);
    say(`${s.date}: ${s.title}. ${s.words} You: ${s.mine.line}. They: ${s.theirs.line}. ${s.staff}`);
    shown.push(s.key);
    if (met === 1) {
      // Left to the staff on a second table: the month as if nobody had asked.
      const other = table(); other('load', before); other('seaMode', 'ask');
      let left = other('endMonth'); for (let n = 0; left.sea && n < 4; n++) left = other('seaLeave', left.sea.key);
      const never = table(); never('load', before); const was = never('endMonth');
      ok(JSON.stringify(left) === JSON.stringify(was) && other('save').text === never('save').text, 'left to the staff, it is the month it would have been');
      // Asked not to be asked again, on a third, after a battle that opened and was never handed back.
      const third = table(); third('load', before); third('seaMode', 'ask');
      const again = third('endMonth'); third('seaStart', again.sea.key); third('battleTick', 4);
      const gone = third('seaLeave', again.sea.key, { rest: true });
      ok(gone && !gone.sea && !!gone.view, 'a battle given up is the staff\'s, and the month goes on');
      ok(third('seaMode', 'ask').rest === true && !third('endMonth').sea, 'the war remembers not to ask');
      ok(third('seaMode', 'ask', true).rest === false, 'until the row is switched on by hand');
      ok(third('seaMode', 'ask', false).rest === true && third('seaMode', 'ask', true).rest === false, 'and the tick on a card he commands says the same');
    }
    // Fought by hand.
    const end = fight(TC, TC('seaStart', s.key));
    ok(end.key === s.key, 'the hand back says which action it was', end && end.key);
    // The game closed on the result's card, and the war opened again: the month ends as if it had stayed open.
    const kept = TC('save').text, opened = table();
    opened('load', kept); opened('seaMode', 'ask');
    ok(kept.includes('seaFought') && opened('save').text === kept, 'the save carries the battle he has fought');
    out = TC('endMonth');
    const late = opened('endMonth');
    ok(JSON.stringify(late) === JSON.stringify(out) && opened('save').text === TC('save').text, 'and the month then ends as it does with the game left open');
    for (let n = 0; out && out.sea && n < 4; n++) { ok(!shown.includes(out.sea.key), 'no action is met twice', out.sea.key); shown.push(out.sea.key); out = TC('seaLeave', out.sea.key); }
    ok(!!out && !!out.view && out.month !== undefined, 'the month ends after it, with its view');
    fallen = !!(out && out.fallen);
  }
  ok(met >= 1, 'his fleet met an enemy in these months', met);
  ok(TC('seaLeave', 'nothing') === null, 'an action that is not there is answered with null, and the C++ ends the month itself');
}

// ---- His own attack ------------------------------------------------------------------------------------------------
function attacks() {
  const TC = table();
  TC('start', { human: 'UK', from: 1, view: 'grand', seed: 5 });
  let commanded = 0, asked = 0, none = 0, fallen = false;
  for (let k = 0; k < 24 && commanded < 4 && !fallen; k++) {
    TC('seaMode', 'ask');
    for (const f of JSON.parse(TC('save').text).fleets?.filter((x) => x.nat === 'UK') ?? []) {
      const hand = TC('fleetInHand', f.id), target = hand && hand.attack && hand.attack[0];
      if (!(target >= 0) || commanded >= 4) continue;
      const card = TC('page', `fleetattack:${f.id}:${target}`, -1), button = card.top.find((b) => b.label === 'COMMAND THE FLEET');
      asked++;
      if (!button) { none++; continue; }
      ok(button.act === `fleetcommand:${f.id}:${target}` && button.ok && text(button.tip), 'the card offers him the fleet', button);
      const before = TC('save').text, start = TC('seaAttack', f.id, target);
      ok(TC('save').text === before, 'opening his attack changes nothing in the war');
      if (!start) {
        const said = TC('act', `fleetattack:${f.id}:${target}:staff`, -1);
        ok(said.ok && said.outcome !== 'fought' && text(said.note), 'an attack that finds nobody says so', said.note);
        say(said.note);
        continue;
      }
      const end = fight(TC, start, commanded % 2 ? { staffAt: 60 } : {}), kept = TC('save').text;
      ok(kept !== before, 'the order is given as his battle ends');
      const said = TC('act', `fleetattack:${f.id}:${target}`, -1);
      ok(said.ok && said.outcome === 'fought' && said.seaFight >= 0 && text(said.note) && !!said.view && Array.isArray(said.sunk), 'the map is told what came of it', said.note);
      ok(TC('save').text === kept, 'and nothing is ordered twice');
      say(`   ${said.note}`);
      ok(!!end, 'his attack has a card');
      commanded++;
    }
    TC('seaMode', 'never');
    fallen = !!TC('endMonth').fallen;
  }
  say(`${asked} attacks asked for, ${commanded} commanded, ${none} the staff's alone`);
  ok(commanded >= 1, 'he commanded an attack of his own in these months', { asked, none });
}

const t0 = Date.now();
ownBattle();
month();
attacks();
console.log(`sea_offer: ${checks - failed} of ${checks} checks hold (${((Date.now() - t0) / 1000).toFixed(0)} s)`);
process.exit(failed ? 1 : 0);
