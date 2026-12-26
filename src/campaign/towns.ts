/**
 * Cities and towns: where the valuable places are, and what taking one earns.
 *
 * Every province has a chief place: the city it is named for, or the chief town of the stretch of country it is. This
 * module gives both interfaces the same list to draw (name, size, where it stands in the province, the signs it
 * carries for factories, harbour, oilfield, fortress, shipyard and airfield, and what it is worth), and the same
 * answer to the question a player asks before an attack: what do I get if I take it?
 *
 * Nothing here changes the war. It reads what is already true of each province and says it in one place. The names
 * and the size rules are in data/campaign/towns.json.
 */
import './far-rows'; // the far side's rows are laid over the data before anything reads it (off unless stage.json says so)
import data from '../../data/campaign/towns.json';
import placesData from '../../data/campaign/places.json';
import mapData from '../generated/campaign-map.json';
import americasMap from '../generated/world-americas.json';
import wholeMap from '../generated/world-whole.json';
import { FAR_STAGE } from './stage';
import { stationed } from './far';
import type { Game, Region } from './types';
import { damageOf } from './citydamage';
import { allied, atWar, placeName, theName } from './game';
import { beachSays } from './secondwave';
import { BUDGET, budgeted, colonyPurse, farColony, farShare, landFactor, landShare, provinceYield, courtOf } from './economy';
import { workLevel, yardLevel } from './arsenal';
import { railsAt, workingFactories } from './rails';
import { fieldOverseas, fieldYield, resRules } from './resources';
import { monthsEnd, whyNoReturn, whyNotFreedBy } from './liberation';

/** The wider world's chart: the Americas with their cities, or the whole world once the far stage is on (stage.ts). */
const worldMap = FAR_STAGE ? wholeMap : americasMap;

export const TOWNS = data as unknown as {
  sizes: { city: { vp: number; fac: number }; town: { vp: number } };
  ranks: number[];
  words: Record<string, string>;
  names: Record<string, string>;
  /** The chief harbour of a port province named for a stretch of country (towns.json 'harbours'). */
  harbours?: Record<string, string>;
};

export type TownSize = 'capital' | 'city' | 'town' | 'village';
export type TownSign = 'factory' | 'harbour' | 'oil' | 'fort' | 'yard' | 'airfield';

/** The chief place of a province: its own name if it is named for a city, otherwise its chief town. */
export const townName = (r: Region): string => TOWNS.names[r.name] ?? r.name;
/** Where in a province, in running text: "in the Ruhr", "in Bavaria", "in Colorado" for one named for a stretch of
 * country (it names its chief town under 'names', is on places.json's 'in' list, or takes "the"), "at Berlin" for one
 * named for its town (the UI director, 22 November). */
const IN_PLACES = new Set((placesData as { in?: string[] }).in ?? []);
export const inOrAt = (r: Region): string => (TOWNS.names[r.name] !== undefined || IN_PLACES.has(r.name) || placeName(r.name) !== r.name ? `in ${placeName(r.name)}` : `at ${r.name}`);

const PLACE_LISTS = placesData as { on?: string[]; inIsles?: string[] };
const ON_PLACES = new Set(PLACE_LISTS.on ?? []), IN_ISLES = new Set(PLACE_LISTS.inIsles ?? []);
/** The words that aim at a place: "strikes at Lorraine" stays. */
const AIMED = /(?:aim|aims|aimed|strike|strikes|struck|look|looks|looking|point|points|pointed|directed|blow|effort|thrust|drive|offensive|fire|fires|fired)$/;
let placeWords: { regions: Region[]; at: RegExp; on: RegExp; said: Map<string, string> } | null = null;

/**
 * A finished sentence with its places as English says them: "The airfield in Lorraine is bombed", "troops surrender in
 * Latvia", "the corps on the Riviera", "is besieged on Malta". The rules' sentences say "at" of every province, right
 * for one named for its town and wrong for one named for a stretch of country: one or two lines of every month's report
 * (the wars of 25 December 2026, read whole). Display only, for a line on its way to the screen: what the rules store and
 * read again keeps its words.
 */
export function placesSaid(g: Game, text: string): string {
  if (!/\b[AaIi][tn] /.test(text)) return text;
  if (placeWords?.regions !== g.regions) {
    const said = new Map<string, string>();
    for (const r of g.regions) {
      const words = inOrAt(r);
      if (words.startsWith('in ')) said.set(r.name, (ON_PLACES.has(r.name) || (r.nb.length === 0 && !IN_ISLES.has(r.name)) ? 'on ' : 'in ') + words.slice(3));
    }
    const names = (xs: string[]): string => xs.sort((a, b) => b.length - a.length).map((x) => x.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')).join('|');
    // (Not where the name goes on, "at Kent's side", "at Virginia Beach".)
    const over = "(?![\\w\\u00C0-\\u024F'\\u2019-]| [A-Z])";
    placeWords = { regions: g.regions, said, at: new RegExp(`\\b([Aa])t (?:the )?(${names([...said.keys()]) || '(?!)'})${over}`, 'g'), on: new RegExp(`\\b([Ii])n (the (?:${names([...ON_PLACES]) || '(?!)'}))${over}`, 'g') };
  }
  const { at, on, said } = placeWords;
  return text
    .replace(at, (whole, a: string, name: string, i: number) => {
      if (AIMED.test(text.slice(0, i).trimEnd())) return whole;
      const words = said.get(name)!;
      return a === 'A' ? words.charAt(0).toUpperCase() + words.slice(1) : words;
    })
    .replace(on, (_, i: string, name: string) => `${i === 'I' ? 'O' : 'o'}n ${name}`);
}

/**
 * The harbour of a port province, for a sentence that names where ships gather or sail from (the Japan playtest of 15
 * December 2026, finding 6: "American shipping gathering at Oregon"): its chief harbour where the province is named
 * for a stretch of country ("Portland" for Oregon), else its own name ("Kure", "Guam").
 */
export const harbourName = (r: Region): string => TOWNS.harbours?.[r.name] ?? r.name;

/** How big the chief place of a province is. A capital is the seat of a government that still stands. */
export function townSize(g: Game, r: Region): TownSize {
  const seat = g.nations[r.owner];
  if (r.cap && seat && seat.capital === r.id && seat.alive) return 'capital';
  const S = TOWNS.sizes;
  if (r.cap || r.vp >= S.city.vp || r.fac >= S.city.fac || r.terrain === 'urban') return 'city';
  if (r.vp >= S.town.vp || r.fac > 0 || r.port || r.oil) return 'town';
  return 'village';
}

// ---- Where the town stands in its province ------------------------------------------------------

type Ring = [number, number][];

function inRing(x: number, y: number, ring: Ring): boolean {
  let inside = false;
  for (let i = 0, j = ring.length - 1; i < ring.length; j = i++) {
    const [xi, yi] = ring[i], [xj, yj] = ring[j];
    if ((yi > y) !== (yj > y) && x < ((xj - xi) * (y - yi)) / (yj - yi) + xi) inside = !inside;
  }
  return inside;
}

const inside = (polys: Ring[][], x: number, y: number): boolean => polys.some((p) => p.length > 0 && inRing(x, y, p[0]) && !p.slice(1).some((hole) => inRing(x, y, hole)));

/**
 * Places for a town beside the centre of its province, where the army's flag stands: up and to the left of the flag
 * first, as a map sets a city's mark beside its name, then to the right, above, and at its foot. The first that lies
 * well inside the province is taken.
 */
const SPOTS: [number, number][] = [[-22, -8], [22, -8], [-18, -9], [18, -9], [0, -22], [-24, 5], [24, 5], [-15, -10], [15, -10], [0, -16], [0, 34]];
/** Where a province is too small for any of those, nearer in, and at the last on its centre. */
const TIGHT: [number, number][] = [[-12, -7], [12, -7], [0, -10], [-9, 2], [9, 2], [0, 0]];
const ROOM = 3.5;

// The wider world's provinces follow Europe's in number (world.ts), so one list serves every game.
const SITES: [number, number][] = ([...(mapData as any).regions, ...(worldMap as any).regions] as { x: number; y: number; polys: Ring[][] }[]).map((r) => {
  const fits = (dx: number, dy: number, room: number): boolean => {
    const x = r.x + dx, y = r.y + dy;
    return inside(r.polys, x, y) && (room === 0 || [[-room, 0], [room, 0], [0, -room], [0, room]].every(([a, b]) => inside(r.polys, x + a, y + b)));
  };
  const spot = SPOTS.find(([dx, dy]) => fits(dx, dy, ROOM)) ?? SPOTS.find(([dx, dy]) => fits(dx, dy, 0)) ?? TIGHT.find(([dx, dy]) => fits(dx, dy, 0)) ?? [0, 0];
  return [Math.round((r.x + spot[0]) * 10) / 10, Math.round((r.y + spot[1]) * 10) / 10];
});

/** Where the town of a province stands on the map: a fixed place beside the province's centre, the same in every interface. */
export const townSite = (region: number): [number, number] => SITES[region] ?? [0, 0];

// ---- The list for a map -------------------------------------------------------------------------

export interface TownView {
  region: number;
  /** The town, and the province it is the chief place of (the same word where the province is named for its city). */
  name: string;
  province: string;
  size: TownSize;
  sizeWord: string;
  x: number;
  y: number;
  owner: string;
  holder: string;
  /** What the province pays its own country a month when all is well, in money as the interface shows it, and that worth ranked 0 to 5. */
  worth: number;
  rank: number;
  signs: TownSign[];
  factories: number;
  vp: number;
  /** Damaged cities (grand campaign): the share of the town in ruins, 0 to 0.8, where it has been hit and not repaired. */
  damage?: number;
}

/** What a province pays its own country a month at its best: land, harbour, oilfield, factories, and the seat of government. */
export function worthOf(g: Game, r: Region): number {
  if (!budgeted(g)) return Math.round(r.fac * BUDGET.scale);
  // (What it truly pays: a colony on the far side of the world a tenth, Korea and Formosa as home ground, the Soviet
  // Union's ground beyond the old chart at its share. The rider b462 to ruling 231 and ruling b466; economy.ts.)
  const k = colonyPurse(r) ? BUDGET.overseas : 1;
  const far = farColony(r) ? BUDGET.farColony : null;
  const seat = g.nations[r.owner];
  const capital = r.cap && seat && seat.capital === r.id ? courtOf(g, r.owner) : 0;
  // Ruling 214: a smaller power's land and harbours pay by its worth, and the town shows what it truly pays: never
  // nothing where it pays something.
  // (One cut, not two: where the far colony's tenth is taken, the factor is not. Ruling 234(e)3; economy.ts.)
  const f = far ? 1 : landFactor(r);
  const pays = (BUDGET.land[r.terrain] * k * f * landShare(r, !!far) * (far?.land ?? 1) + (r.port ? BUDGET.port * k * f * (far?.port ?? 1) : 0) + (r.oil ? BUDGET.oil * k * (far?.oil ?? 1) : 0)
    + r.fac * (far?.fac ?? 1)) * farShare(r) + capital;
  return pays > 0 ? Math.max(1, Math.round(pays * BUDGET.scale)) : 0;
}

const rankOf = (worth: number): number => TOWNS.ranks.filter((x) => worth >= x).length;

function signsOf(g: Game, r: Region): TownSign[] {
  const out: TownSign[] = [];
  if (r.fac > 0) out.push('factory');
  if (r.port) out.push('harbour');
  if (r.oil) out.push('oil');
  if (r.fort) out.push('fort');
  if (yardLevel(g, r) > 0) out.push('yard');
  if (workLevel(g, 'field', r.id) > 0) out.push('airfield');
  return out;
}

export function townAt(g: Game, region: number): TownView | null {
  const r = g.regions[region];
  if (!r) return null;
  const size = townSize(g, r);
  const [x, y] = townSite(region);
  const worth = worthOf(g, r);
  const view: TownView = {
    region, name: townName(r), province: r.name, size, sizeWord: TOWNS.words[size], x, y, owner: r.owner, holder: r.ctrl,
    worth, rank: rankOf(worth), signs: signsOf(g, r), factories: r.fac, vp: r.vp,
  };
  const d = damageOf(g, r);
  if (d > 0) view.damage = d;
  return view;
}

/** Every city, town and village on the map, for an interface to draw. */
export const townsOf = (g: Game): TownView[] => g.regions.map((r) => townAt(g, r.id)!);

// ---- The prize ----------------------------------------------------------------------------------

export interface PrizeItem { key: string; label: string; text: string }

export interface Prize {
  region: number;
  town: string;
  nat: string;
  /** 'yours' if the nation holds it already, 'ally' if an ally does, 'taken' if taking it would make it the nation's own to hold, 'restored' if it would go back to an allied owner or to a fallen country it frees. */
  kind: 'yours' | 'ally' | 'taken' | 'restored';
  /** Who would hold the province afterwards. */
  to: string;
  /** Money a month to the nation's treasury if it holds the province (as the interface shows money), and what the present holder draws from it now. */
  income: number;
  incomeNow: number;
  factories: number;
  /** Oil a month to the nation's depots, and what the present holder draws now (the grand campaign; 0 elsewhere). */
  oil: number;
  oilNow: number;
  harbour: boolean;
  yard: number;
  airfield: number;
  fort: number;
  vp: number;
  /** The nation whose seat of government this is, if it still stands; and the fallen country that taking the place would bring back. */
  capitalOf: string | null;
  frees: string | null;
  /** How many railway lines meet here (the grand campaign). */
  rails: number;
  items: PrizeItem[];
  /** One sentence: "Taking Lodz is worth 59 a month to you: a factory and 1 of Poland's 17 victory points." */
  line: string;
}

const listed = (xs: string[]): string => (xs.length <= 1 ? xs.join('') : `${xs.slice(0, -1).join(', ')} and ${xs[xs.length - 1]}`);
const plural = (n: number, one: string, many = `${one}s`): string => `${n} ${n === 1 ? one : many}`;
/** A country's name as the owner of something: "Canada's", "the United States'". */
export const whoseIs = (n: { name: string }): string => `${theName(n as Parameters<typeof theName>[0])}${/s$/.test(n.name) ? "'" : "'s"}`;
/**
 * A town's share of its country's victory points (the UI director, review-1441x878, 18 November): the count before
 * the owner, "2 of Canada's 13 victory points"; a town that holds them all, "Panama's only victory point" or "all 3
 * of X's victory points". `row` is the form under the row's own label, which names them: "Panama's only one".
 */
function vpShare(vp: number, all: number, owner: { name: string }, row = false): string {
  const of = whoseIs(owner);
  if (vp >= all) return all === 1 ? (row ? `${of} only one` : `${of} only victory point`) : row ? `All ${all} of ${of}` : `all ${all} of ${of} victory points`;
  return row ? `${vp} of ${of} ${all}` : `${vp} of ${of} ${all} victory points`;
}

/** What holding a province is worth to a nation: what it has there if it is its own, or what taking it would bring. */
export function prizeOf(g: Game, region: number, nat: string | null = g.human): Prize | null {
  const r = g.regions[region];
  if (!r || !nat || !g.nations[nat]) return null;
  const owner = g.nations[r.owner], holder = g.nations[r.ctrl];
  const mine = r.ctrl === nat;
  const friendly = !mine && allied(g, nat, r.ctrl);
  // A fallen country whose capital this is, and which this nation's taking it would bring back into the war.
  let frees: string | null = null;
  if (!mine && !friendly) {
    for (const X of Object.values(g.nations)) {
      if (X.alive || X.capital !== r.id || X.id === nat) continue;
      if (!whyNoReturn(g, X.id) && !whyNotFreedBy(g, X.id, nat, true)) frees = X.id;
    }
  }
  // Ground taken from an enemy goes back to its own country if that country is an ally still in the war, or is freed by it.
  const restored = !mine && !friendly && (frees !== null || (r.owner !== nat && owner.alive && allied(g, nat, r.owner)));
  const kind: Prize['kind'] = mine ? 'yours' : friendly ? 'ally' : restored ? 'restored' : 'taken';
  const to = kind === 'restored' ? (frees ?? r.owner) : kind === 'ally' ? r.ctrl : nat;
  const scale = BUDGET.scale;
  // (Ground that pays something is never said to pay nothing: under one rounds up to one, as a town's worth does.)
  const pay = (v: number): number => (v > 0 ? Math.max(1, Math.round(v * scale)) : 0);
  const income = pay(provinceYield(g, r, to === nat ? nat : to).total);
  // What its holder stands to lose for good: a siege that stops its pay for now is left out of account.
  const incomeNow = pay(provinceYield(g, r, r.ctrl, true).total);
  const oil = resRules(g) ? fieldYield(g, r, to) : 0, oilNow = resRules(g) ? fieldYield(g, r, r.ctrl) : 0;
  const factories = workingFactories(g, r);
  const yard = yardLevel(g, r), airfield = workLevel(g, 'field', r.id), fort = r.fort?.lv ?? 0;
  const capitalOf = r.cap && owner.capital === r.id && owner.alive ? r.owner : null;
  const rails = g.flags.open === 1 ? railsAt(r.id).length : 0;
  let vpAll = 0;
  for (const x of g.regions) if (x.owner === r.owner && !x.overseas) vpAll += x.vp;

  const town = townName(r);
  const items: PrizeItem[] = [];
  const whose = to === nat ? 'your treasury' : `${theName(g.nations[to])}'s treasury`;
  if (budgeted(g) || factories) {
    const y = provinceYield(g, r, to);
    // (Its parts add up to the total beside them: each is rounded down and the units left go to the largest remainders,
    // never to a part under a half; a part left under one says so, as the province card does.)
    const named = ([['land', y.land], ['harbour', y.port], ['oilfield', y.oil], [plural(factories, 'factory', 'factories'), y.fac], ['seat of government', y.capital]] as [string, number][]).filter(([, v]) => v > 0);
    const exact = named.map(([, v]) => v * scale), whole = exact.map(Math.floor);
    let left = income - whole.reduce((a, b) => a + b, 0);
    for (const i of exact.map((_, i) => i).filter((i) => exact[i] >= 0.5).sort((a, b) => exact[b] - whole[b] - (exact[a] - whole[a]) || a - b)) { if (left <= 0) break; whole[i]++; left--; }
    const parts = named.map(([word], i) => `${word} ${whole[i] < 1 ? 'under 1' : whole[i]}`);
    // (Ground that pays nothing says so in words, not as 0 a month: the UI director, review-1441x878 section 7.)
    items.push({ key: 'income', label: 'Money', text: `${income ? `${income} a month` : 'Nothing'} to ${whose}${parts.length ? ` (${parts.join(', ')})` : ''}${to !== r.owner ? `. ${stationed(g, r) && to === r.ctrl ? 'Ground held by agreement' : 'Conquered ground'} pays less than it pays its own country` : ''}` });
  }
  if (r.fac > 0) items.push({ key: 'factory', label: 'Industry', text: `${plural(r.fac, 'factory', 'factories')}${factories < r.fac ? `, ${r.fac - factories} wrecked by bombing` : ''}${to !== r.owner ? '. Working for a conqueror they turn out less, and heavy equipment can only be built at home' : ''}` });
  if (r.oil) items.push({ key: 'oil', label: 'Oil', text: resRules(g) && !fieldOverseas(r) ? `An oilfield: ${Math.round(oil * 10) / 10} a month to ${to === nat ? 'your' : `${g.nations[to].adj}`} depots${to !== r.owner ? ', less than its owner draws' : ''}` : 'An oilfield' });
  if (r.port) items.push({ key: 'harbour', label: 'Harbour', text: yard > 0 ? `A harbour with a shipyard of level ${yard}: a base for fleets, and a port for supply and for landings` : 'A harbour: a base for fleets, and a port for supply and for landings' });
  // (Release 2, secondwave.ts: a coast just taken from the sea takes more troops for some months without a port. Empty with that switch off.)
  const beach = beachSays(g, nat, r);
  if (beach) items.push({ key: 'beach', label: 'Beach', text: beach });
  if (airfield > 0) items.push({ key: 'airfield', label: 'Airfield', text: `An airfield of level ${airfield} to fly from` });
  if (rails >= 3) items.push({ key: 'rail', label: 'Railway', text: `A junction where ${rails} lines meet` });
  if (r.vp > 0 && !r.overseas) items.push({ key: 'vp', label: 'Victory points', text: `${vpShare(r.vp, vpAll, owner, true)}: a country that has lost its capital and enough of these gives up the war` });
  if (capitalOf && capitalOf !== nat && !allied(g, nat, capitalOf)) items.push({ key: 'capital', label: 'Capital', text: `The capital of ${theName(owner)}. Its fall may knock ${owner.name} out of the war, and shakes the morale of every corps it has` });
  // (A fallen country returns at a month's end, with no enemy corps in or next to its capital: ruling 229, part 2.)
  if (frees) items.push({ key: 'frees', label: 'Liberation', text: `The capital of ${theName(g.nations[frees])}, which has fallen. Take it and hold it to ${monthsEnd(g, g.nations[frees])}, with no enemy corps in or next to it, and ${g.nations[frees].name} returns to the war on your side` });
  if (fort > 0 && !mine && !friendly) items.push({ key: 'fort', label: 'Fortress', text: `Works of level ${fort} stand in the way` });

  const gains = [
    // (A count of one is "a", and the harbour reads as its own row does, so the list has one "and": the UI director.)
    factories ? (factories === 1 ? 'a factory' : plural(factories, 'factory', 'factories')) : '', r.oil ? 'an oilfield' : '', r.port ? (yard > 0 ? 'a harbour with a shipyard' : 'a harbour') : '',
    r.vp > 0 && !r.overseas ? vpShare(r.vp, vpAll, owner) : '',
  ].filter(Boolean);
  const tail = gains.length ? `: ${listed(gains)}` : '';
  const line = kind === 'yours' ? `${town} pays ${income ? `${income} a month` : 'nothing'} into your treasury${tail}.`
    : kind === 'ally' ? `${town} is held by ${theName(holder)}, your ally, and pays ${incomeNow ? `${incomeNow} a month` : 'nothing'} into its treasury${tail}.`
    : frees ? `Taking ${town} frees ${g.nations[frees].name} if you hold it at ${monthsEnd(g, g.nations[frees])} with no enemy corps in or next to it: ${g.nations[frees].name} returns to the war on your side and takes its capital back. ${theName(holder, true)} loses ${incomeNow} a month${tail}.`
    : kind === 'restored' ? `Taking ${town} gives it back to ${theName(owner)}, your ally, and takes ${incomeNow} a month from ${theName(holder)}${tail}.`
    : `Taking ${town} is worth ${income} a month to you and costs ${theName(holder)} ${incomeNow}${tail}.${capitalOf && atWar(g, nat, capitalOf) ? ` It is ${theName(owner)}'s capital.` : ''}`;
  return { region, town, nat, kind, to, income, incomeNow, factories, oil, oilNow, harbour: r.port, yard, airfield, fort, vp: r.vp, capitalOf, frees, rails, items, line };
}

/**
 * The richest prizes a nation could take next: enemy-held provinces that border ground it or its allies hold, or that
 * its troops stand beside, the most valuable first. A capital, and a capital whose fall frees a country, come ahead of
 * money; among the rest, money to the treasury, then victory points.
 */
export function prizesInReach(g: Game, nat: string | null = g.human, most = 5): Prize[] {
  if (!nat || !g.nations[nat]?.alive) return [];
  const out: Prize[] = [];
  for (const r of g.regions) {
    if (!atWar(g, nat, r.ctrl)) continue;
    const near = r.nb.some((j) => {
      const x = g.regions[j];
      return x.ctrl === nat || x.units.some((c) => c.nat === nat && !c.dead);
    });
    if (!near) continue;
    const p = prizeOf(g, r.id, nat);
    if (p) out.push(p);
  }
  const weight = (p: Prize): number => (p.frees ? 2000 : 0) + (p.capitalOf ? 1000 : 0) + Math.max(p.income, p.incomeNow / 2) + p.vp * 25 + (p.oil > 0 ? 60 : 0);
  return out.sort((a, b) => weight(b) - weight(a) || a.region - b.region).slice(0, most);
}
