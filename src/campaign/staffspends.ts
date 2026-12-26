// A staff that spends what it is given, and says so (release 2; the campaign playtest of 24 December 2026, third round,
// find 2: "Handing over to the staff is the cure for the chores, and the staff hoards the money". Romania with
// recruitment and towns at the default share of 50% ordered its first corps after fourteen months and held 60,905
// unspent after seventy-two; at 100% it still held 53,445. By hand it held 4,391.)
//
// The causes were three. The share was a share of the treasury as it stood, so that at 50% a small country had to save
// twice a corps' price. The staff's builders set a tenth of the month's income aside and worked with one gang. And the
// staff bought corps of full size or none, so that a country short of men or money raised nobody at all.
//
// With the rule on (its own switch: the flag 'spend:on', the act 'staffspendsrule'), and only where the player has
// handed RECRUITMENT to his staff (a computer country never reads any of it):
// 1. The share is a share of what comes in. Each month the staff may spend its share of the month's gain (income less
//    what the forces cost to keep), and with it whatever lay in the treasury before that month's money came in over a
//    reserve of about three months of upkeep. It never takes the treasury under the reserve every staff keeps, nor under
//    a month's replacements for the whole army. The rest of the month's gain is the player's to spend; what he leaves
//    lying goes to work the month after. Where he runs his towns himself, the staff takes only its share of what lies
//    over the reserve too: the rest is what he saves for them.
//    (Round five's playtest, find 3: for a small country that reserve is two months of its income, and with an enemy on
//    his own ground there is none.)
// 2. The next corps too dear or too big for the men there are is raised smaller, by the order the BUILD board's card for a
//    smaller corps gives (unitcards.ts sizeTerms), of the kind his staff would raise next (economy.ts buildPick). For a
//    corps of full size it saves two months at most, unless that much comes in within two months anyway. With an
//    enemy at his door the corps comes before the towns, and up to a year is saved for one; in peace while a goal of his
//    asks for divisions, and in a war nobody brings to him, it does too, and after each the towns have some months.
// 3. What recruitment leaves goes into the home towns where those are with the staff too: the staff's own building plan
//    (buildings.ts civicPlan), the building that pays for itself soonest first; for one of those it saves two months too.
// 4. The month's one line of news says what was spent, on what, and what is left.
//
// Nothing here is a rule of the calendar: it reads the treasury, the men and the towns as they stand.

import { byHand, capOf, capPct, depthRules, DEPTH, staffRuns } from './depth';
import { armySize, atWar } from './game';
import { GOAL_KEYS, goalChecks, goalOf, goalState } from './goals';
import { BUDGET, PRODUCTION, buildPick, canRaiseKind, corpsCost, corpsUpkeep, income, incomeBook, isHome, lineFactories, orderCorps, raiseSite, specOf, upkeepTotal } from './economy';
import { sightOf } from './intel';
import { whatIf } from './look';
import { menLeft, menSpare, menWords } from './manpower';
import { SIZES, ownCorpsOn, sizeTerms } from './unitcards';
import { CIVIC, civicPlan, governorsOf, orderCivic, type CivicOrder } from './buildings';
import { isTeam } from './teams';
import { armyIdle } from './world';
import { staffSells } from './staffsells';
import { coastsNamed } from './reserves';
import { tooClose } from './townworth';
import { fillsUp, meantFor, whyNoPlace } from './billets';
import { offers } from './arsenal';
import { shipsHold } from './shipsnext';
import { wishMen, wishMoney } from './wish';
import { MEN_PER_DIV, type Build, type Game } from './types';

/** The figures of the rule (depth.json, 'spends'). */
const S = (DEPTH as unknown as { spends: { months: number; save: number; pays: number; window: number; keep: number; first: number; turn: number } }).spends;

export const staffSpendsOn = (g: Game): boolean => g.flags.open === 1 && g.flags['spend:on'] === 1;

/**
 * Turns the rule on or off in a campaign under way; it takes hold with the staff's next month. False outside the grand
 * campaign and in a war nobody plays: there is no staff of a player's there, so nothing is set and the war's save is the
 * same with the switch on or off.
 */
export function setStaffSpends(g: Game, on: boolean): boolean {
  if (g.flags.open !== 1 || (!g.human && g.flags.seat === undefined)) return false;
  if (on) g.flags['spend:on'] = 1;
  else for (const k of Object.keys(g.flags)) if (k.startsWith('spend:')) delete g.flags[k];
  return true;
}

/** True where the staff works by this rule: the player's own country, with recruitment on the staff's desk. */
export const spendsNow = (g: Game, nat: string): boolean => staffSpendsOn(g) && depthRules(g) && staffRuns(g, nat, 'build');

/** What the treasury gains in a month: what comes in, less what the forces cost to keep. */
const gainOf = (g: Game, nat: string): number => Math.max(0, income(g, nat) - upkeepTotal(g, nat));

/** Whether an enemy stands on his own ground: a province of his country that a country at war with him holds, or whose town its army stands round. */
const invaded = (g: Game, nat: string): boolean => g.nations[nat].atWar.length > 0 && g.regions.some((r) => r.owner === nat && !r.overseas && (atWar(g, nat, r.ctrl) || r.units.some((u) => !u.dead && atWar(g, nat, u.nat))));

/**
 * What the staff never touches: the reserve every staff keeps, and never less than a month's replacements for the whole
 * army. (The playtest of round five, find 3: that reserve is one sum for every country, two months of what Romania earns
 * and ten of Bulgaria's, the price of a small corps. So for a small country it is two months of its income; and with the
 * enemy on his own ground there is nothing to keep it for.)
 */
const staffFloor = (g: Game, nat: string): number => Math.max(invaded(g, nat) ? 0 : Math.min(PRODUCTION.aiReserve, S.keep * income(g, nat)), PRODUCTION.manpower * armySize(g, nat) * PRODUCTION.replacementCost);
/** What it leaves lying out of earlier months: about three months of the forces' upkeep, unless the enemy is in the country. */
export const staffReserve = (g: Game, nat: string): number => Math.max(staffFloor(g, nat), invaded(g, nat) ? 0 : S.months * upkeepTotal(g, nat));

/** Whether a campaign goal of his that is still open asks for more divisions than he has. */
const goalAsks = (g: Game, nat: string): boolean => nat === g.human && GOAL_KEYS.some((key) => {
  const goal = goalOf(g, nat, key);
  return !!goal && goalState(g, key) === 'open' && goalChecks(g, nat, goal).some((c) => c.kind === 'div' && !c.done);
});
/** Whether an enemy is at his door: on or beside ground of his or beside an army of his, or named by the coast watch, this month or last, as within reach of a coast of his. */
const atTheDoor = (g: Game, nat: string): boolean => {
  const foe = (id: number): boolean => atWar(g, nat, g.regions[id].ctrl) || g.regions[id].units.some((u) => !u.dead && atWar(g, nat, u.nat));
  return invaded(g, nat) || coastsNamed(g, nat, 2).length > 0 || g.regions.some((r) => (r.ctrl === nat || r.units.some((u) => !u.dead && u.nat === nat)) && (foe(r.id) || r.nb.some(foe)));
};
/**
 * Whether the army comes before the towns this month, however many months of saving a corps takes (the same find: Greece
 * had its first corps in month 29 and eight new buildings, Yugoslavia and Portugal none in 36 months, because whatever
 * gathered went into a farm before it reached a corps' price). With an enemy at his door, always; otherwise while he is at
 * war or a goal of his asks for divisions, and not for some months after each new corps: those are the towns'.
 * (The replay of that playtest, find 1: Norway, at war with Germany from its eighth month and never attacked, had five new
 * corps in 34 months and not one building. A war nobody brings to him leaves the towns their months, as peace does.)
 */
export const armyFirst = (g: Game, nat: string): boolean => (g.nations[nat].atWar.length > 0 && atTheDoor(g, nat)) || (g.turn - (g.flags['spend:corps'] ?? -99) >= S.turn && (g.nations[nat].atWar.length > 0 || goalAsks(g, nat)));

// (The playtester's last look, 24 December 2026: "The staff spends next month what he puts by over its reserve, and the
// BUILD card's SAVE 1 TURN doesn't know it": Hungary's artillery corps came after four turns where the card said two, and
// at a share of 100% never. "A press 'save for this' that keeps the price out of the staff's hands would be the friendly
// way.") What the player saves for on the BUILD screen: one unit at a time, 'spend:for' its price and 'spend:for:<unit>'
// the month he began. Until it is ordered, or he thinks better of it, no desk of his staff spends the treasury below it.
// (Played again the same evening, find 1: "The money is kept, the men are not." Hungary, Bolivia and Greece had saved
// enough and let a year of quiet months pass, and the staff's corps of one division each took the men the unit was to be
// filled with.) So its men stay in the reserve as its price stays in the treasury: 'spend:men', in divisions' worth.
const FOR = 'spend:for', FOR_UNIT = 'spend:for:', FOR_MEN = 'spend:men';
/** The price the staff leaves in the treasury because the player saves for a unit of his own, what it puts by itself for the units he has told it to bring about (wish.ts), and the next troopship his landing waits for (shipsnext.ts); 0 where there is none of them. */
export const putBy = (g: Game, nat: string): number => (nat === g.human && staffSpendsOn(g) ? g.flags[FOR] ?? 0 : 0) + wishMoney(g, nat) + shipsHold(g, nat);
/** The men of that unit, in divisions' worth, which no desk of his staff puts into another. The armies in the field are made good before it all the same, and with an enemy on his own ground the staff takes every man there is. */
export const menBy = (g: Game, nat: string): number => (putBy(g, nat) && !invaded(g, nat) ? (staffSpendsOn(g) ? g.flags[FOR_MEN] ?? 0 : 0) + wishMen(g, nat) : 0);
/** What he saves for, by the key of the BUILD screen's card, and its price as last read; null for nothing. */
export function savesFor(g: Game): { key: string; cost: number } | null {
  if (!g.human || !staffSpendsOn(g) || !g.flags[FOR]) return null;
  const k = Object.keys(g.flags).find((f) => f.startsWith(FOR_UNIT));
  return k ? { key: k.slice(FOR_UNIT.length), cost: g.flags[FOR] } : null;
}
/** What is left of an allowance once the price he saves for is kept out of it. */
export const besides = (g: Game, nat: string, may: number): number => { const by = putBy(g, nat); return by ? Math.max(0, Math.min(may, g.nations[nat].pp - by)) : may; };
/** He saves for this unit from now on, in place of any other: its price, and the men it takes in divisions' worth; null to stop. */
export function setSavesFor(g: Game, key: string | null, cost = 0, men = 0): void {
  const since = key !== null ? g.flags[FOR_UNIT + key] ?? g.turn : 0;
  for (const k of Object.keys(g.flags)) if (k === FOR || k === FOR_MEN || k.startsWith(FOR_UNIT)) delete g.flags[k];
  if (key === null || cost <= 0 || !staffSpendsOn(g)) return;
  g.flags[FOR] = cost; g.flags[FOR_UNIT + key] = since;
  if (men > 0) g.flags[FOR_MEN] = men;
}

/** What the staff may spend in a month that begins with `had` in the treasury and brings `gain` more: its share of the gain, and what `had` holds over the reserve; never a coin of what it never touches, or of what the player saves for. */
function mayOf(g: Game, nat: string, had: number, gain: number): number {
  const share = capOf(g), over = Math.max(0, had - staffReserve(g, nat));
  return Math.max(0, Math.min(had + gain - Math.max(staffFloor(g, nat), putBy(g, nat)), share * gain + (staffRuns(g, nat, 'towns') ? 1 : share) * over));
}

/** What the staff may spend this month, asked before it has spent anything. */
export function staffMay(g: Game, nat: string): number {
  const pp = Math.max(0, g.nations[nat].pp), gain = Math.min(pp, gainOf(g, nat));
  return mayOf(g, nat, pp - gain, gain);
}

// ---- The smaller corps, and what the staff saves for ---------------------------------------------------

const forming = (g: Game, nat: string): Build[] => g.nations[nat].queue.filter((b) => b.what === 'corps' && b.kind !== 'eng' && !isTeam({ kind: b.kind ?? '' }));

/**
 * After the staff's own production has run (economy.ts aiProduction, which buys corps of full size alone): the next corps
 * it would raise, at the size the money and the men there are allow, where little is forming: nothing at all in peace,
 * fewer than its production has in hand at a time in war. `free` is what is left of the month's money and `all` the
 * whole treasury. Returns true while recruitment is saving for a corps no more than two months away, or, where the army comes
 * first (armyFirst), up to a year: the towns then wait.
 * `bought`: production has ordered a corps this month, and any saving begins anew.
 */
export function smallerCorps(g: Game, nat: string, free: number, all: number, bought: boolean): boolean {
  // The month it began to save for the corps of full size it is saving for.
  const since = bought ? g.turn : g.flags['spend:since'] ?? g.turn;
  if (bought) g.flags['spend:corps'] = g.turn;
  delete g.flags['spend:near']; delete g.flags['spend:since'];
  const n = g.nations[nat], cap = g.regions[n.capital];
  if (!cap || byHand(g, nat, 'build') || !isHome(g, nat, cap) || armyIdle(g, nat)) return false;
  const home = lineFactories(g, nat), most = n.atWar.length ? (PRODUCTION.aiLine ? Math.max(2, Math.floor(home / PRODUCTION.aiLine)) : 2) : 1;
  const now = forming(g, nat);
  if (now.length >= most) return false;
  let { kind, at } = buildPick(g, nat, home, cap.id);
  // (Every place at home taken, and no corps of that arm for its divisions to join: infantry finds one sooner.)
  if (kind !== 'inf' && whyNoPlace(g, nat, kind, SIZES.least, at) !== null) { kind = 'inf'; at = raiseSite(g, nat, kind, cap.id); }
  const own = specOf(g, kind)?.divs ?? 0;
  if (own <= 0 || !canRaiseKind(g, nat, g.regions[at], kind)) return false;
  // As for every order of a staff's: nothing its treasury could not keep in the field afterwards, nor with men the armies in the field wait for.
  const gain = gainOf(g, nat), spare = income(g, nat) - upkeepTotal(g, nat) - n.queue.reduce((t, b) => t + (b.what === 'corps' ? corpsUpkeep(b.kind!, b.divs!) : 0), 0);
  const men = Math.min(menSpare(g, nat), menLeft(g, nat));
  // (Nor one that would find no room at home: billets.ts.)
  const fits = (d: number): boolean => men >= d - 1e-9 && spare >= corpsUpkeep(kind, d) * BUDGET.debt.aiMargin && whyNoPlace(g, nat, kind, d, at) === null;
  // In how many months the staff's money covers a price, if nothing else is bought: what staffMay will be then.
  const near = (price: number, most: number): boolean => {
    for (let k = 1; k <= most; k++) if (mayOf(g, nat, all + (k - 1) * gain, gain) >= price - 1e-9) { g.flags['spend:near'] = k; return true; }
    return false;
  };
  // (Losses to make good can eat what was laid by: after two months of saving it is a smaller one all the same. But a
  // country that earns a corps of full size in so many months raises no smaller one for want of money: it waits while its reserve fills.)
  const whole = corpsCost(g, nat, kind), earns = gain * S.save >= whole;
  if (fits(own) && whole > free && (earns || g.turn - since < S.save) && near(whole, earns ? 12 : S.save)) { g.flags['spend:since'] = since; return true; }
  // (In a war nobody brings to him the towns' months after a corps are theirs: a smaller one, always within reach, would take each of them.)
  if (n.atWar.length && staffRuns(g, nat, 'towns') && !armyFirst(g, nat)) return false;
  if (!ownCorpsOn(g)) return false;
  for (let d = Math.min(own - 1, SIZES.most); d >= SIZES.least; d--) {
    const t = sizeTerms(g, nat, kind, d);
    const b = t && t.cost <= free && fits(d) ? orderCorps(g, nat, kind, at, undefined, t) : null;
    if (!b) continue;
    // (In a small country it fills up a corps that stands rather than take one of the last places: billets.ts.)
    if (b.joins === undefined && fillsUp(g, nat, kind, d, at)) meantFor(g, nat, b, false);
    g.flags['spend:corps'] = g.turn;
    return false;
  }
  const least = sizeTerms(g, nat, kind, SIZES.least);
  return !!least && fits(SIZES.least) && near(least.cost, armyFirst(g, nat) ? S.first : S.save);
}

// ---- The towns -------------------------------------------------------------------------------------------

/** The months a building of the plan takes to pay for itself, by the income ledger as it would stand with it built; Infinity for one that brings no money. */
function paysBack(g: Game, nat: string, o: CivicOrder, now: number): number {
  const k = `cv:${o.line}:${o.region}`, had = g.flags[k], any = g.flags['cv:any'];
  g.flags[k] = (had ?? 0) + 1; g.flags['cv:any'] = 1;
  let gain = 0;
  try { gain = whatIf(() => incomeBook(g, nat)).now - now; } finally {
    if (had === undefined) delete g.flags[k]; else g.flags[k] = had;
    if (any === undefined) delete g.flags['cv:any']; else g.flags['cv:any'] = any;
  }
  return gain > 1e-6 ? o.cost / gain : Infinity;
}

/**
 * What recruitment has left, `free`, goes into the home towns by the staff's own building plan (buildings.ts civicPlan):
 * the plan is asked for some buildings more than the money pays for, those that pay for themselves within three years
 * are ordered first, soonest first, and then the rest in the plan's own order. For one that pays for itself and is no
 * more than two months of money away it saves, and buys nothing of less use meanwhile. `all` is the whole treasury.
 * Nothing is begun in a town the enemy is too close to (townworth.ts tooClose; the playtest of 25 December 2026: a merchant
 * quarter for 1,000 at Paramushiro with an Australian corps round it, a month before it fell).
 */
export function spendOnTowns(g: Game, nat: string, free: number, all: number, keeps: boolean): void {
  const n = g.nations[nat];
  const least = Math.min(...CIVIC.lines.map((l) => Math.min(...l.cost))) * CIVIC.bombed.price;
  if (byHand(g, nat, 'towns') || n.capital < 0 || free < least) return;
  const pp = n.pp;
  let plan: CivicOrder[] = [];
  const seen = n.atWar.length ? sightOf(g, nat) : null;
  n.pp = free + S.window;
  try { plan = civicPlan(g, nat, 0, keeps, seen ? (region) => tooClose(g, nat, region, seen) : undefined); } finally { n.pp = pp; }
  const now = incomeBook(g, nat).now, gain = gainOf(g, nat);
  const rows = plan.map((o, i) => ({ o, i, back: paysBack(g, nat, o, now) }));
  rows.sort((a, b) => (a.back <= S.pays || b.back <= S.pays ? Math.min(a.back, S.pays + 1) - Math.min(b.back, S.pays + 1) : 0) || a.i - b.i);
  for (const { o, back } of rows) {
    if (o.cost > free + 1e-9) {
      if (back <= S.pays && mayOf(g, nat, all + (S.save - 1) * gain, gain) >= o.cost) return;
      continue;
    }
    const b = orderCivic(g, nat, o.region, o.line);
    if (b) { free -= b.cost; all -= b.cost; }
  }
}

// ---- What the player reads -------------------------------------------------------------------------------

const money = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');
const inHand = (pp: number): string => Math.max(0, Math.floor(pp * BUDGET.scale + 1e-6)).toLocaleString('en-US');
const low = (s: string): string => (/^[A-Z][a-z]/.test(s) ? `${s[0].toLowerCase()}${s.slice(1)}` : s);
const listAnd = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
const WORD = ['', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve'];
const count = (k: number): string => WORD[k] ?? String(k);
const an = (s: string): string => `${/^[aeiou]/i.test(s) ? 'an' : 'a'} ${s}`;

/** The month's orders in as few words as will do: like things together, one of a kind with its place. */
export function boughtWords(g: Game, fresh: Build[], single: (b: Build) => string): string[] {
  const groups = new Map<string, { what: string; many: string; at: Set<string>; k: number; one: string }>();
  for (const b of fresh) {
    const at = g.regions[b.region]?.name ?? '';
    let what = '', many = '', where = at;
    // ("An infantry division for XIV Corps": it bears the name of the corps it fills up, billets.ts.)
    if (b.joins !== undefined) { groups.set(`#${b.id}`, { what: '', many: '', at: new Set(), k: 1, one: b.divs === 1 ? an(low(b.name)) : low(b.name) }); continue; }
    if (b.what === 'corps' && b.kind && !b.elite && b.cadre === undefined && !isTeam({ kind: b.kind })) {
      const spec = specOf(g, b.kind), size = spec && b.divs !== spec.divs ? ` of ${count(b.divs ?? 0)} division${b.divs === 1 ? '' : 's'}` : '';
      const name = low(spec?.label ?? 'Corps');
      what = `${an(name)}${size}`; many = `${name}${size}`;
    } else if (b.what === 'civic') {
      const cut = b.name.lastIndexOf(' at ');
      const name = low(cut < 0 ? b.name : b.name.slice(0, cut));
      where = cut < 0 ? at : b.name.slice(cut + 4);
      what = /s$/.test(name) ? name : an(name); many = /s$/.test(name) ? name : /y$/.test(name) ? `${name.slice(0, -1)}ies` : `${name}s`;
    }
    if (!what) { groups.set(`#${b.id}`, { what: '', many: '', at: new Set(), k: 1, one: single(b) }); continue; }
    const row = groups.get(what) ?? { what, many, at: new Set<string>(), k: 0, one: '' };
    row.k++; row.at.add(where); groups.set(what, row);
  }
  return [...groups.values()].map((x) => (x.one ? x.one : x.k === 1 ? `${x.what} at ${[...x.at][0]}`
    : /s$/.test(x.what) && !/^an? /.test(x.what) ? `${x.many} in ${count(x.at.size)} towns` : `${count(x.k)} ${x.many}${x.at.size === 1 ? ` at ${[...x.at][0]}` : ''}`));
}

/** "spent 4,200: an infantry corps at Bucharest and two market halls. 3,100 kept back.": the month's line of a desk, less who did it. `also` is what cost nothing, `later` what another desk spends after it in the same month. */
export function spentLine(g: Game, nat: string, spent: number, bought: string[], also: string[], later = 0): string {
  const most = 4, things = bought.length > most ? [...bought.slice(0, most - 1), `${count(bought.length - most + 1)} more`] : bought;
  return `spent ${money(spent)}${things.length ? `: ${listAnd(things)}` : ' in your towns'}. ${inHand(g.nations[nat].pp - later)} kept back.${also.length ? ` It also ${listAnd(also)}.` : ''}`;
}

/** What a line of spentLine's says was spent, and on what, for the lines that a run of quiet months leaves him with; null for any other line. */
export function spentOf(text: string): { sum: number; on: string } | null {
  const m = / spent ([\d,]+)(?:: (.+?)| in your towns)\. [\d,]+ kept back\./.exec(text);
  return m ? { sum: Number(m[1].replace(/,/g, '')), on: m[2] ?? '' } : null;
}

/** A unit of the BUILD screen as a sentence names one: "an artillery corps", "paratroopers", "XIV Corps"; "a unit of your own" where the arsenal lists it no more. */
export function unitWords(g: Game, nat: string, key: string): string {
  const o = offers(g, nat, -1).find((x) => x.key === key.split('@')[0]);
  if (!o) return 'a unit of your own';
  if (o.key.startsWith('cadre:')) return o.label.replace(/, a cadre$/, '');
  if (o.key.startsWith('abroad:')) return low(o.label); // ("tanks from Italy")
  return /s$/.test(o.label) && !/corps$/i.test(o.label) ? low(o.label) : an(low(o.label));
}
/** That his staff keeps its hands off what he saves for himself, money and men; '' where he saves for nothing. */
const leavesWords = (g: Game): string => {
  const f = savesFor(g), men = g.human ? menBy(g, g.human) : 0;
  return f ? ` Your staff leaves ${money(f.cost)}${men > 0 ? ` and ${menWords(men * MEN_PER_DIV)} men` : ''} alone while you save for ${unitWords(g, g.human!, f.key)}.` : '';
};
/** Whether recruitment is saving for a corps just now, for its row on the staff's page, or he is himself; '' when neither is. */
export function savingWords(g: Game): string {
  if (leavesWords(g)) return leavesWords(g);
  const k = g.flags['spend:near'];
  return k ? ` Your staff is saving for the next corps, about ${k === 1 ? 'a month' : `${count(k)} months`} away.` : '';
}

/** What the staff may spend, in one sentence for the staff's page; null where the share is still a share of the treasury. */
export function mayWords(g: Game, nat: string): string | null {
  if (!spendsNow(g, nat)) return null;
  const pct = capPct(g), both = staffRuns(g, nat, 'towns'), keep = inHand(staffReserve(g, nat)), floor = inHand(staffFloor(g, nat));
  const mine = pct < 100 ? ` The other ${100 - pct}% is left to you for the month.` : '';
  return `Your staff may spend ${pct}% of what comes in each month, once the forces are paid for, and ${both ? '' : `${pct}% of `}what lies in the treasury from earlier months over a reserve of ${keep}${keep === floor ? ', which it never touches' : `. It never leaves less than ${floor} there`}.${mine}${leavesWords(g)}`;
}
export const shareTip = (pct: number): string => `Let the staff spend up to ${pct}% of what comes in each month, and what is left over from earlier months, down to its reserve.`;
export const shareNote = (pct: number): string => `Your staff may spend up to ${pct}% of what comes in each month, and what is left over from earlier months, down to its reserve.`;

/** A desk's own description, true to the rule: the share it names is a share of what comes in. */
export function runsTrue(g: Game, nat: string | null, text: string): string {
  if (!nat || !staffSpendsOn(g)) return text;
  return text.replace(/, inside the share of the treasury you allow it\.$/, '. It spends the share of the month\'s money you allow it, raises a smaller corps where a full one is out of reach, and lets no money pile up beyond a reserve.')
    .replace(/, inside the same share of the treasury\.$/, `${spendsNow(g, nat) ? ', with what recruitment leaves of the same share.' : ', inside the share of the treasury you allow them.'}${
      staffRuns(g, nat, 'towns') ? staffSells(g) ? ' Bids for goods of yours that you leave standing for a month they take, half to each side of the war where both have bid.' : '' : ''}`);
}

/** The governors a staff has named since `was`, for its line. */
export const newGovernors = (g: Game, nat: string, was: number[]): string[] => governorsOf(g, nat).filter((id) => !was.includes(id)).map((id) => `a governor at ${g.regions[id].name}`);
export const governorsNow = (g: Game, nat: string): number[] => [...governorsOf(g, nat)];
