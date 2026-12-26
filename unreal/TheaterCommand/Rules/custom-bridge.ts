// A battle of your own (release 2; Brian, 24 November 2026 18:36Z): "an option on the screen just to do an air, land, sea
// battle. you pick the two sides. one you play and the other is the computer. you then pick the units you want for the
// battle or the computer can pick their own. both sides has a certain treasury budget they have to fit in between".
//
// Nothing here decides a battle. It builds a throwaway war (a "sandbox": the grand campaign's own first month, set up
// afresh and never saved) with only the two armies in it, on a battlefield of the real map, and asks the campaign's own
// rules for the battle's ticket, exactly as FIGHT IT YOURSELF and FLY IT YOURSELF do for a campaign's attack or raid. The
// 3D game's land rules and air battle fight it; the odds come from the same causes as every battle in the game.
//
// The core theme (Brian, 23 November 07:13Z): the units decide, with no historical handcuffs. So in a battle of your own
// every cause is his to set and nothing is keyed to a nation's name or the calendar:
//   - forces: what each side buys from the same price list the grand campaign raises corps and wings at;
//   - kit: each side's equipment generation (the tech tree's four eras), picked for each side on its own;
//   - training: one ladder for every nation (raw, trained, seasoned, veteran), its first setting the nation's own record;
//   - doctrine: what that kit generation brings (mobile warfare, battle groups, deep operations, winter kit);
//   - supply: both sides fully supplied; terrain and weather: the battlefield and its month;
//   - air: the fighters and bombers bought, in an air battle.
// A nation's own battle abilities (traits.json), its blitz tempo, slow command and staff limit stay out of it (the
// sandbox's flag 'custom', read in traits.ts): the same army fights the same whichever flag it carries.
//
// The calls, on the global object TC (wired in campaign-bridge.ts):
//   TC.customOffer()          -> what can be picked: nations, kit eras, training, sizes, the price lists, battlefields
//                                and air targets. Static; the 3D game hides a battlefield whose look has not passed.
//   TC.customArmy(spec, side) -> the computer's own pick for side 'me' or 'them' of spec: { buys, works, spent, room }.
//   TC.customCheck(spec)      -> { ok, why, me: { spent, room }, them: { spent, room } }: whether the picks can be fought.
//   TC.customLook(spec)       -> a land battle's { ticket, live } for the 3D game's land rules (TC.landStartTicket), the
//                                player's side named by spec.role; { ticket: null, why } where it cannot be fought.
//   TC.customAirStart(spec)   -> an air battle's { sky, view }, opened on the battle bridge's shared clock (TC.battleTick
//                                and the rest then drive it, as for FLY IT YOURSELF); null with TC.customWhy() saying why.
//   TC.customSeaStart(spec)   -> a sea battle's { field, head, look, view } on the same clock (Battle/SEA-LIVE.md); null with
//                                TC.customWhy(). The sea is offered only to a table that can command it:
//                                TC.customOffer({ sea: true }) opens it, with its price list, its places and what each
//                                nation can sail ('ships' on a nation: the kinds, none where it has no coast). A nation with
//                                'only: sea' (Japan, the dominions) is for a battle at sea alone.
// A spec: { domain: 'land' | 'air' | 'sea', place, size, role: 'att' | 'def', kind?: 'bomb' | 'superiority' (air), 'day' | 'night' (sea), seed?,
//           me: { nat, kit?, train?, buys?, works? }, them: { nat, kit?, train?, buys?, works? } }
// A side's buys: { inf: 2, arm: 1, ... } on land, { ftr: 2, bmr: 3 } in the air, { bb: 1, ca: 3, dd: 2 } at sea (dd: flotillas
// of four); null or absent: the computer picks.

import { addCorps, assess, computeSupply, createGame, frontage, nationOf, setWar, DEFENCE } from '../../../src/campaign/game';
import { startOpen } from '../../../src/campaign/staff';
import { PRODUCTION, corpsName } from '../../../src/campaign/economy';
import { ARSENAL } from '../../../src/campaign/arsenal';
import { STACK, type Corps, type Fleet, type Game, type Kind, type Region } from '../../../src/campaign/types';
import { landTicket } from '../../../src/battle/land/ticket';
import { seaAfter, type FieldLook } from '../../../src/battle/sea/desk';
import { foughtOf } from '../../../src/battle/sea/handoff';
import { DICE, waterOf } from '../../../src/battle/sea/numbers';
import { fleetTicket, nightFor, ownWaterOn, sailorsOn, seaGunsOn, seaOrdersOn, seaTicket, setOwnWater, setSailors, setSeaGuns, setSeaOrders } from '../../../src/battle/sea/ticket';
import { SEA_CLASSES, type SeaClass, type SeaShips, type SeaTicket } from '../../../src/battle/sea/types';
import type { FieldResult } from '../../../src/battle/core/types';
import { openCarriers } from '../../../src/campaign/carriers';
import { NAVY, addFleet, fleetAction, fleetPower, seaField, seaRng } from '../../../src/campaign/navy';
import { techMul } from '../../../src/campaign/research';
import { kitYear } from '../../../src/campaign/tech';
import { setTankStand, setTankWorth, tankStandOn, tankWorthOn } from '../../../src/campaign/tankcard';
import { gunsByResearchOn, setGunsByResearch } from '../../../src/campaign/support';
import { staffOnly } from '../../../src/battle/land/offered';
import { foundAirFleet } from '../../../src/campaign/air';
import { riverBetween } from '../../../src/campaign/rivers';
import { realLuckFor, setRealLuck } from '../../../src/campaign/realluck';
import { airAct } from '../../../src/campaign/airpages';
import { afterCard, type FoughtAir } from '../../../src/campaign/airfought';
import { turnToDate } from '../../../src/core/ticket';
import techData from '../../../data/campaign/tech.json';
import nationsData from '../../../data/campaign/nations.json';
import grandData from '../../../data/campaign/grand.json';
import worldData from '../../../data/campaign/world.json';
import farWorldData from '../../../data/campaign/far-world.json';
import farPacificData from '../../../data/campaign/far-seats-pacific.json';

// ---- What can be picked ------------------------------------------------------------------------------------------

type Domain = 'land' | 'air' | 'sea';
type Role = 'att' | 'def';

export interface CustomSide { nat: string; kit?: number; train?: number; buys?: Record<string, number> | null; works?: number }
export interface CustomSpec {
  domain: Domain; place: string; size: string; role: Role; kind?: string; seed?: number; me: CustomSide; them: CustomSide;
  /** Fought with luck like real battles (release 2, src/campaign/realluck.ts). The table's own call lays it (customCalls); absent, as the rules stood before it. */
  luck?: boolean;
  /** The campaign switches it follows, by their Options ids (CUSTOM_RULES). */
  rules?: string[];
}

/**
 * The campaign switches a battle of your own follows, by their Options ids: those the spec names in 'rules', so its card is
 * reckoned as a war's is. The table's own call names them (customCalls). An id not here is a war's alone and is passed
 * over; no 'rules', and the sandbox is the one it always was.
 */
export const CUSTOM_RULES: Record<string, { set: (g: Game) => unknown; on: (g: Game) => boolean }> = {
  tankstandrule: { set: (g) => setTankStand(g, true), on: tankStandOn },
  tankworthrule: { set: (g) => setTankWorth(g, true), on: tankWorthOn },
  // (each side's anti-tank guns and armour by its own kit, not the newer kit's year: with that a better tank made the attack worse)
  gunsbyresearchrule: { set: (g) => setGunsByResearch(g, true), on: gunsByResearchOn },
};
/**
 * Those rules as the table fights a battle of his own: each on, as it ships, unless the war he has open was given the
 * switch and he has turned it off there ('r2:' and its id: campaign-bridge.ts r2Ship).
 */
export const customRules = (war: Game | null): string[] =>
  Object.keys(CUSTOM_RULES).filter((id) => !war || war.flags['r2:' + id] !== 1 || CUSTOM_RULES[id].on(war));

/**
 * And the switches of the sea field a sea battle of his own follows: his captains mind their own side's torpedoes as they
 * do in his war, his orders count and guns that are hit stay silent as they do there (each on, as it ships, unless he has
 * turned it off there), and men go into the water only where his war has it.
 */
export const SEA_RULES: Record<string, (g: Game) => void> = {
  ownwaterrule: (g) => setOwnWater(g, true),
  sailorsrule: (g) => setSailors(g, true),
  seaordersrule: (g) => setSeaOrders(g, true),
  seagunsrule: (g) => setSeaGuns(g, true),
};
export const seaRules = (war: Game | null): string[] => [
  ...(!war || war.flags['r2:ownwaterrule'] !== 1 || ownWaterOn(war) ? ['ownwaterrule'] : []),
  ...(war && sailorsOn(war) ? ['sailorsrule'] : []),
  ...(!war || war.flags['r2:seaordersrule'] !== 1 || seaOrdersOn(war) ? ['seaordersrule'] : []),
  ...(!war || war.flags['r2:seagunsrule'] !== 1 || seaGunsOn(war) ? ['seagunsrule'] : []),
];

const TECH = techData as unknown as {
  eras: string[];
  techs: { id: string; branch: string; tier: number; needs: string[] }[];
  start: Record<string, string[]>;
};
const NATIONS = nationsData as unknown as Record<string, { name?: string; adj?: string; color?: string; quality?: number; dormant?: boolean }>;
const GRAND = grandData as unknown as { nations: { id: string; small?: boolean }[] };

interface Abroad { nations: Record<string, { name?: string; adj?: string; color?: string; quality?: number }>; fleets: { nat: string; ships: Partial<Record<string, number>> }[] }
/** The campaign's books of the wider world: its nations and their fleets of the first day, whichever chart is in play. */
const ABROAD = [worldData, (farWorldData as unknown as { world: Abroad }).world, (farPacificData as unknown as { world: Abroad }).world] as unknown as Abroad[];
/**
 * The sea powers of the wider world, for a battle at sea alone (no battlefield of theirs is on the chart): Japan, the
 * dominions, and whoever else those books give a warship. A nation's row says so: 'only: sea'.
 */
const SEA_NATIONS: Abroad['nations'] = Object.fromEntries(ABROAD.flatMap((w) => Object.entries(w.nations))
  .filter(([id, n]) => !!n?.name && !NATIONS[id] && (!!plansOf(id) || firstDay(id).some((s) => (s.bb ?? 0) + (s.ca ?? 0) + (s.dd ?? 0) > 0))));
const nationRow = (id: string) => NATIONS[id] ?? SEA_NATIONS[id];
/** A nation's fleets of the first day, by the campaign's books. */
function firstDay(nat: string): Partial<Record<string, number>>[] {
  return [NAVY as unknown as Abroad, ...ABROAD].flatMap((w) => w.fleets.filter((f) => f.nat === nat).map((f) => f.ships));
}
/** The great power whose plans a nation builds its ships by, or null: its own, or its mother country's (arsenal.json 'plans'). */
function plansOf(nat: string): string | null {
  const { great, kin } = (ARSENAL as unknown as { plans: { great: string[]; kin: Record<string, string> } }).plans;
  return great.includes(nat) ? nat : kin[nat] ?? null;
}

/** The equipment generations, as the tech tree's own eras name them: a side fields everything its era and those before bring. */
export const KITS = [1, 2, 3, 4].map((tier) => ({ tier, name: TECH.eras[tier] ?? `Era ${tier}`, year: [1939, 1940, 1941, 1943, 1944][tier] }));

/**
 * Training: one ladder for every nation (the design director's ladder for release 2's 'Units decide', 0.85/1.05/1.25 by
 * rows, with a raw rung under it). It stands where the grand campaign keeps a nation's quality. A side's first setting
 * is its own nation's record, the highest rung at or under it; he can change it either way.
 */
export const TRAINING = [
  { id: 'raw', name: 'Raw', q: 0.7, blurb: 'Short training and few experienced officers.' },
  { id: 'trained', name: 'Trained', q: 0.85, blurb: 'A full course of training; officers who know their trade.' },
  { id: 'seasoned', name: 'Seasoned', q: 1.05, blurb: 'Hard training, good officers and sergeants, drill that holds under fire.' },
  { id: 'veteran', name: 'Veteran', q: 1.25, blurb: 'The best-trained army of its day: initiative at every level.' },
];

/** How big a battle: each side's treasury, in the campaign's production points (the screens show them times a hundred). */
export const SIZES = [
  { id: 'clash', name: 'A clash', land: 120, air: 60, blurb: 'Two or three corps a side, or a raid of a few hundred aircraft.' },
  { id: 'battle', name: 'A battle', land: 200, air: 100, blurb: 'Three or four corps a side, or a raid of five or six hundred aircraft.' },
  { id: 'great', name: 'A great battle', land: 300, air: 150, blurb: 'As many corps as the ground has room for, or a raid of near a thousand aircraft.' },
];
/**
 * The same sizes at sea, in the arsenal's price of ships: set so that a navy of cruisers and destroyers can buy about the
 * weight a battle fleet does (measured: tests/custom-sea.test.ts), but for the great battle, where battleships tell.
 */
const SEA_SIZES: Record<string, { sea: number; seaBlurb: string }> = {
  clash: { sea: 100, seaBlurb: 'A battleship a side, or a few cruisers, with destroyers.' },
  battle: { sea: 140, seaBlurb: 'Two battleships a side, with cruisers and destroyers.' },
  great: { sea: 200, seaBlurb: 'The battle fleets: three battleships and a carrier a side, with their cruisers and destroyers.' },
};

/** The land price list: the grand campaign's own corps (production.json builds and the arsenal's guns and engineers). */
const LAND_KINDS: Kind[] = ['inf', 'mtn', 'mot', 'arm', 'art', 'eng'];
type Buy = { kind: string; label: string; divs: number; cost: number; blurb: string; fights: boolean; count?: number };
function landBuys(): Buy[] {
  const builds = PRODUCTION.builds as Record<string, { label: string; divs: number; cost: number; blurb: string }>;
  const arsenal = (ARSENAL as unknown as { land: Record<string, { label: string; divs: number; cost: number; blurb: string }> }).land;
  return LAND_KINDS.map((k) => {
    const b = builds[k] ?? arsenal[k];
    return { kind: k, label: b.label, divs: b.divs, cost: b.cost, blurb: b.blurb, fights: k !== 'art' && k !== 'eng' };
  });
}
/** Fieldworks: the defence dug in before the battle, at the price of the campaign's first level of fortification. */
const WORKS_COST = (PRODUCTION.fort as unknown as { cost: number[] }).cost[1] ?? 24;

/** The air price list: the arsenal's wings, a hundred aircraft each. */
function airBuys(): Buy[] {
  const air = ARSENAL.air as Record<string, { label: string; count: number; cost: number; blurb: string }>;
  return (['ftr', 'bmr'] as const).map((k) => ({ kind: k, label: air[k].label, divs: 0, count: air[k].count, cost: air[k].cost, blurb: air[k].blurb, fights: true }));
}
/** Anti-aircraft guns round the target, a level at a time: the arsenal's own works. */
const FLAK = (ARSENAL.works as unknown as Record<string, { cost: number[] }>).aa;
/** Levels of guns cost what the arsenal charges for each level in turn (8, 12, 18): k levels, the first k summed. */
const flakCost = (k: number): number => { let s = 0; for (let i = 1; i <= Math.min(3, k); i++) s += FLAK?.cost?.[i] ?? 10; return s; };
const FLAK_COST = flakCost(1);

/**
 * The battlefields: real places on the campaign map, each fought in one month of the year (its season and weather). The
 * 3D game works out each one's look as the attack card does (LandScape::Pick from its latitude, longitude, terrain and
 * month) and offers it only once that look has passed the Mac's 45 frames a second and the art director
 * (Content/Rules/fight-yourself-looks.txt): so the list grows by itself as looks pass. 'from' is the province next
 * door the attack comes from.
 */
export const LAND_PLACES = [
  { id: 'maine', region: 'Maine', from: 'Orleans', month: 6, name: 'The hedgerows of Maine', blurb: 'Small fields boxed in by tall hedges and sunken lanes: short sight lines and close fighting.' },
  { id: 'pomorze', region: 'Pomorze', from: 'Poznan', month: 9, name: 'The Pomeranian plain', blurb: 'Open farmland and villages at harvest time: room for tanks to move and guns to see.' },
  { id: 'voronezh', region: 'Voronezh', from: 'Kursk', month: 7, name: 'The fields before Voronezh', blurb: 'High summer on the open farmland of the Don: long views and little cover.' },
  { id: 'orel', region: 'Orel', from: 'Kursk', month: 1, name: 'Orel in deep winter', blurb: 'Snow on open farmland. The cold slows any army without winter kit.' },
  { id: 'valdai', region: 'Valdai', from: 'Novgorod', month: 12, name: 'The Valdai woods in winter', blurb: 'Snow, forest and frozen lakes: hard going for the attack.' },
  { id: 'sidi-barrani', region: 'Sidi Barrani', from: 'Mersa Matruh', month: 9, name: 'The desert at Sidi Barrani', blurb: 'Flat open desert with no flanks: whatever moves on wheels or tracks can go round.' },
  { id: 'tobruk', region: 'Tobruk', from: 'Bardia', month: 5, name: 'The desert before Tobruk', blurb: 'Stony desert and a ridge or two: little cover and a long way to see.' },
  { id: 'calabria', region: 'Calabria', from: 'Apulia', month: 9, name: 'The hills of Calabria', blurb: 'Steep mountain country with few roads: room for only a few corps, and hard on tanks.' },
  { id: 'algiers', region: 'Algiers', from: 'Oran', month: 12, name: 'The hills above Algiers', blurb: 'Mediterranean hills, olive groves and terraces in the winter rains.' },
  { id: 'monterrey', region: 'Monterrey', from: 'Nuevo Laredo', month: 6, name: 'The dry hills of Monterrey', blurb: 'Scrub and dry ground under a hot sun.' },
  // (offered once their looks pass: the open steppe, the jungle)
  { id: 'kalmyk', region: 'Kalmyk Steppe', from: 'Astrakhan', month: 8, name: 'The Kalmyk steppe', blurb: 'Bare rolling grassland to the horizon: nowhere to hide.' },
  { id: 'panama', region: 'Panama City', from: 'Colon', month: 9, name: 'The jungle at Panama', blurb: 'Thick jungle and rain: fighting at a few metres.' },
];

/**
 * The air targets: places the 3D air battle has been seen over and passed (the art director's raid stills of 24
 * November), each in its month. The raid comes from 'from', the defending fighters rise from the target itself.
 */
export const AIR_PLACES = [
  { id: 'brussels', region: 'Brussels', from: 'Kent', month: 6, name: 'Over Brussels', blurb: 'A city and its railway yards, with the Channel behind the raid.' },
  { id: 'rhineland', region: 'Rhineland', from: 'Lorraine', month: 5, name: 'Over the Rhineland', blurb: 'Factories and towns along the Rhine, far inland.' },
  { id: 'hampshire', region: 'Hampshire', from: 'Normandy', month: 1, name: 'Over Hampshire', blurb: 'Ports and airfields on the south coast of England, in winter.' },
  { id: 'dnepropetrovsk', region: 'Dnepropetrovsk', from: 'Zaporozhye', month: 6, name: 'Over the Dnieper bend', blurb: 'Steelworks and bridges on the great river, deep inland.' },
  { id: 'epirus', region: 'Epirus', from: 'Apulia', month: 4, name: 'Over Epirus', blurb: 'Mountains running down to the Ionian Sea.' },
];

/**
 * The seas: open water of the world's, each in one month, by the places the campaign's charts give them. 'key' is the
 * sea's own on the charts and 'sea' its name there; the far seas are on the whole-world chart alone, so a battle here
 * carries its sea's name, place and water with it and asks nothing of the chart in play. No coast is in it: neither
 * side's aircraft reach it from the land.
 */
export const SEA_PLACES = [
  { id: 'nsea', key: 'nsea', sea: 'North Sea', at: [56.3, 3.2], month: 5, name: 'The North Sea', blurb: 'Grey, shallow water between narrow coasts, under quick-changing skies.' },
  { id: 'norw', key: 'norw', sea: 'Norwegian Sea', at: [66.2, 4.0], month: 3, name: 'The Norwegian Sea in winter', blurb: 'Cold, rough water far to the north, and short grey days.' },
  { id: 'channel', key: 'channel', sea: 'English Channel', at: [50.1, -1.2], month: 6, name: 'The English Channel', blurb: 'Narrow water in the long light of June.' },
  { id: 'ionian', key: 'ionian', sea: 'Ionian Sea', at: [37.3, 18.3], month: 7, name: 'The Ionian Sea', blurb: 'Blue Mediterranean water in high summer: ships are seen from far off.' },
  { id: 'atlantic', key: 'midnatl', sea: 'North Atlantic', at: [47.5, -33.0], month: 10, name: 'The open Atlantic', blurb: 'A long autumn swell, a thousand miles from any harbour.' },
  { id: 'caribbean', key: 'caribbean', sea: 'Caribbean Sea', at: [15.2, -75.5], month: 2, name: 'The Caribbean', blurb: 'Warm blue water and a steady trade wind.' },
  { id: 'coral', key: 'coral', sea: 'Coral Sea', at: [-15.0, 152.0], month: 5, name: 'The Coral Sea', blurb: 'Tropical water between the reefs and the islands.' },
  { id: 'philippine', key: 'philippine', sea: 'Philippine Sea', at: [19.0, 132.0], month: 10, name: 'The wide Pacific', blurb: 'Deep, warm, empty ocean to every horizon.' },
];

const byId = <T extends { id: string }>(list: T[], id: string): T | undefined => list.find((x) => x.id === id);

/** A nation's own place on the training ladder: the highest rung at or under its record (nations.json quality). */
export function trainingOf(nat: string): number {
  const q = nationRow(nat)?.quality ?? 0.85;
  let at = 0;
  TRAINING.forEach((t, i) => { if (t.q <= q + 1e-6) at = i; });
  return at;
}

/** The nations that can fight: every one the campaign knows, the great powers first in the grand campaign's order. */
function nationList(more: typeof NATIONS = {}) {
  // (Japan with them at sea: a great power by the arsenal's own word)
  const order = [...GRAND.nations.filter((n) => !n.small).map((n) => n.id), ...Object.keys(more).filter((id) => plansOf(id) === id)];
  return Object.entries({ ...NATIONS, ...more })
    .filter(([id, n]) => !id.startsWith('_') && !!n?.name)
    .map(([id, n]) => ({ nat: id, name: n.name!, adj: n.adj ?? id, color: n.color ?? '#888888', major: order.includes(id), train: trainingOf(id) }))
    .sort((a, b) => (a.major !== b.major ? (a.major ? -1 : 1) : a.major ? order.indexOf(a.nat) - order.indexOf(b.nat) : a.name.localeCompare(b.name)));
}

/** The light a sea battle of his own is fought in. */
const SEA_KINDS = [
  { id: 'day', name: 'By day', blurb: 'The two fleets see each other from the first minute.' },
  { id: 'night', name: 'By night', blurb: 'Nobody shoots at what he cannot see: creep close with silent guns, or light the enemy up with star shells. Carriers stay in port.' },
];

/** Why the sea is shown and locked at a table that cannot command it. */
const SEA_SHUT = 'Sea battles of your own come once the 3D sea battle can be commanded and has passed the Mac\'s speed check and the art director.';

/** 'can.sea': the table can command a fleet (the 3D game's row `seacommand`), and the sea is offered with the rest.
 *  'can.night': it can fight a fleet action by night too (its row `seanights`), and the sea is offered by day or by night. */
export function customOffer(can?: { sea?: boolean; night?: boolean }) {
  const sea = !!can?.sea;
  return {
    nations: sea ? nationList(SEA_NATIONS).map((n) => ({ ...n, ships: shipsOf(n.nat), ...(SEA_NATIONS[n.nat] ? { only: 'sea' } : {}) })) : nationList(),
    kits: KITS,
    kit: 3,
    training: TRAINING.map(({ id, name, blurb }) => ({ id, name, blurb })),
    sizes: sea ? SIZES.map((x) => ({ ...x, ...SEA_SIZES[x.id] })) : SIZES,
    size: 'battle',
    land: { buys: landBuys(), works: { label: 'Fieldworks', cost: WORKS_COST, blurb: 'The defence digs in before the battle: trenches, wire and gun pits. Only the defending side can have them.' } },
    air: {
      buys: airBuys(),
      flak: { label: 'Anti-aircraft guns', costs: [1, 2, 3].map(flakCost), most: 3, blurb: 'Levels of heavy guns round the target. Only the defending side can have them.' },
      kinds: [
        { id: 'bomb', name: 'A bombing raid by day', blurb: 'Bombers, with or without escorts, against the target; fighters rise to meet them.' },
        { id: 'superiority', name: 'A fight for the sky', blurb: 'Fighters sweep over the target to bring the defending fighters up and beat them.' },
      ],
    },
    places: LAND_PLACES.map(({ id, region, month, name, blurb }) => ({ id, region, month, name, blurb })),
    airPlaces: AIR_PLACES.map(({ id, region, month, name, blurb }) => ({ id, region, month, name, blurb })),
    // (the sea: shown and locked, with why, until the table says it can command one)
    sea: sea ? { open: true, why: '', buys: seaBuys(), ...(can?.night ? { kinds: SEA_KINDS } : {}) } : { open: false, why: SEA_SHUT },
    ...(sea ? { seaPlaces: SEA_PLACES.map(({ id, sea: region, month, name, blurb }) => ({ id, region, month, name, blurb })) } : {}),
  };
}

// ---- The rooms and the prices --------------------------------------------------------------------------------------

function budgetOf(spec: CustomSpec): number {
  const s = byId(SIZES, spec.size) ?? SIZES[1];
  return spec.domain === 'sea' ? SEA_SIZES[s.id].sea : spec.domain === 'air' ? s.air : s.land;
}

const landCost = (kind: string): number => landBuys().find((b) => b.kind === kind)?.cost ?? Infinity;
const airCost = (kind: string): number => airBuys().find((b) => b.kind === kind)?.cost ?? Infinity;

/** The ships' price list: the arsenal's own, destroyers in flotillas of four. Submarines fight no fleet action. */
const SHIPS = ARSENAL.ships as Record<string, { label: string; count: number; cost: number; blurb: string }>;
function seaBuys(): Buy[] {
  return SEA_CLASSES.map((k) => ({ kind: k, label: SHIPS[k].label, divs: 0, count: SHIPS[k].count, cost: SHIPS[k].cost, blurb: SHIPS[k].blurb, fights: k !== 'cv' }));
}
const seaCost = (kind: string): number => (SEA_CLASSES.includes(kind as SeaClass) ? SHIPS[kind].cost : Infinity);
const costFor = (spec: CustomSpec): ((kind: string) => number) => (spec.domain === 'sea' ? seaCost : spec.domain === 'air' ? airCost : landCost);
/**
 * The most ships a side can bring: with both sides full, the ships of the biggest action the 3D sea has been shown and
 * timed with (the recording off Samar, thirty-six in all).
 */
const SEA_ROOM = 18;
/** Ships in a side's buys: a flotilla is four. */
const shipsIn = (buys: Record<string, number> | null | undefined): number => SEA_CLASSES.reduce((n, k) => n + Math.max(0, Math.floor(buys?.[k] ?? 0)) * SHIPS[k].count, 0);

/**
 * What a nation can sail, by the campaign's own rules: battleships and carriers are the great powers', and those who hold
 * a great power's plans (the dominions Britain's, Vichy and Free France the French); a smaller navy has a battleship only
 * where its fleet of the first day has one. Cruisers and destroyers are any nation's with a coast of its own. None for a
 * nation with no coast.
 */
export function shipsOf(nat: string): SeaClass[] {
  readTerrain();
  const plans = plansOf(nat), first = firstDay(nat);
  if (!plans && !SEA_NATIONS[nat] && !COAST.has(nat)) return [];
  return SEA_CLASSES.filter((k) => k === 'ca' || k === 'dd' || plans || first.some((f) => (f[k] ?? 0) > 0));
}

/** The most air groups a side can bring: each a wing of a hundred, as the campaign's arsenal sells them. */
const AIR_ROOM = 9;

/**
 * How many corps a side can bring onto the field: the defence as many as a province holds (5); the attack as many as the
 * roads from one province carry onto that ground (frontage: plains 4, mountains 2, else 3), and two corps of guns more
 * against a dug-in defence, as the grand campaign lets guns join over the infantry's heads.
 */
function roomOf(spec: CustomSpec, who: 'me' | 'them', terrain: string, defWorks: boolean): number {
  if (spec.domain === 'air') return AIR_ROOM;
  if (spec.domain === 'sea') return SEA_ROOM;
  const attacking = (who === 'me') === (spec.role === 'att');
  if (!attacking) return STACK;
  return frontage({ terrain } as Region) + (defWorks ? DEFENCE.frontage.guns : 0);
}

/** The attack's room for corps that are not guns: the roads alone (the guns' extra room is for guns only). */
function roadsOf(spec: CustomSpec, who: 'me' | 'them', terrain: string): number {
  const attacking = (who === 'me') === (spec.role === 'att');
  return spec.domain === 'land' && attacking ? frontage({ terrain } as Region) : Infinity;
}

function spentOf(spec: CustomSpec, side: CustomSide, defending: boolean): number {
  const cost = costFor(spec);
  let total = 0;
  for (const [k, n] of Object.entries(side.buys ?? {})) total += cost(k) * Math.max(0, Math.floor(n || 0));
  if (defending && side.works && spec.domain !== 'sea') total += spec.domain === 'air' ? flakCost(Math.floor(side.works)) : WORKS_COST * Math.min(1, Math.max(0, Math.floor(side.works)));
  return total;
}

function terrainOf(spec: CustomSpec): string {
  const p = spec.domain === 'air' ? byId(AIR_PLACES, spec.place) : byId(LAND_PLACES, spec.place);
  return p ? (REGION_TERRAIN.get(p.region) ?? 'plains') : 'plains';
}
/** Each battlefield's ground, and the nations with a coast of their own, read once from a fresh campaign (the map's own). */
const REGION_TERRAIN = new Map<string, string>();
const COAST = new Set<string>();
function readTerrain(): void {
  if (REGION_TERRAIN.size) return;
  const g = createGame(1, null);
  for (const r of g.regions) REGION_TERRAIN.set(r.name, r.terrain);
  for (const z of g.seas) for (const id of z.coast) if (!g.regions[id].overseas) COAST.add(g.regions[id].owner);
}

// ---- The computer's own pick ---------------------------------------------------------------------------------------

/**
 * The computer's army: its treasury spent the way a staff that has to win on this ground would spend it. Infantry the
 * backbone; tanks where the ground is open; mountain troops where it is steep; guns against a dug-in defence; the
 * defence digs in first. A share for each kind, filled a corps at a time where it is furthest under its share, while
 * the treasury and the room last. The player's own army is never read: the computer picks for the ground, not to beat
 * what he bought.
 */
function pickLand(budget: number, room: number, roads: number, attacking: boolean, terrain: string, foeWorks: boolean): { buys: Record<string, number>; works: number } {
  const shares: Record<string, number> =
    terrain === 'mountain' ? { mtn: 0.55, inf: 0.25, art: 0.2 }
      : terrain === 'plains' || terrain === 'desert' ? { inf: 0.35, arm: 0.35, mot: 0.2, art: 0.1 }
        : terrain === 'urban' ? { inf: 0.5, art: 0.25, eng: 0.1, arm: 0.15 }
          : { inf: 0.45, arm: 0.2, mot: 0.1, art: 0.25 };
  if (attacking && foeWorks) { shares.art = (shares.art ?? 0) + 0.1; shares.eng = (shares.eng ?? 0) + 0.05; }
  const buys: Record<string, number> = {};
  let left = budget, works = 0;
  // A defence digs in before anything else, where it can still afford a corps after.
  if (!attacking && left >= WORKS_COST + landCost('inf')) { works = 1; left -= WORKS_COST; }
  const spent: Record<string, number> = {};
  let count = 0, fighting = 0;
  for (let guard = 0; guard < 20 && count < room; guard++) {
    const total = Object.values(spent).reduce((a, b) => a + b, 0);
    // The kinds it can still afford, furthest under their share first; the last corps it can bring must fight.
    const lastRoom = count === room - 1 && fighting === 0;
    // (past the roads' room only guns can join, against a dug-in defence)
    const roadsFull = count - (spent.art ?? 0) / landCost('art') >= roads;
    const can = Object.keys(shares).filter((k) => landCost(k) <= left && (!lastRoom || (k !== 'art' && k !== 'eng')) && (!roadsFull || k === 'art'));
    if (!can.length) break;
    // (how far each kind would stand over its share with one more corps of it: the least over first)
    const over = (k: string) => ((spent[k] ?? 0) + landCost(k)) / (total + landCost(k)) - shares[k];
    can.sort((a, b) => over(a) - over(b) || landCost(a) - landCost(b));
    // (the first corps always fights)
    const k = fighting === 0 ? (can.find((x) => x !== 'art' && x !== 'eng') ?? can[0]) : can[0];
    buys[k] = (buys[k] ?? 0) + 1;
    spent[k] = (spent[k] ?? 0) + landCost(k);
    left -= landCost(k);
    count++;
    if (k !== 'art' && k !== 'eng') fighting++;
  }
  return { buys, works };
}

/**
 * The computer's air army: the raid as bombers under as many escorts as it can afford (a fighter to two bombers),
 * or all fighters for a fight for the sky; the defence all fighters, and a level of guns once it has two wings up.
 */
function pickAir(budget: number, attacking: boolean, kind: string): { buys: Record<string, number>; works: number } {
  const f = airCost('ftr'), b = airCost('bmr');
  const buys: Record<string, number> = {};
  let left = budget, works = 0;
  if (attacking && kind === 'bomb') {
    // two bombers' wings to each fighter wing, bombers first
    let nb = 0, nf = 0;
    while (nb + nf < AIR_ROOM) {
      const wantF = nf * 2 < nb;
      if (wantF && left >= f) { nf++; left -= f; } else if (left >= b) { nb++; left -= b; } else if (left >= f) { nf++; left -= f; } else break;
    }
    if (nb) buys.bmr = nb;
    if (nf) buys.ftr = nf;
  } else {
    let nf = 0;
    while (nf < AIR_ROOM && left >= f) {
      nf++; left -= f;
      if (!attacking && nf === 2 && works < 1 && left >= FLAK_COST + f) { works = 1; left -= FLAK_COST; }
    }
    if (nf) buys.ftr = nf;
  }
  return { buys, works };
}

/**
 * The computer's fleet: its treasury spent as an admiralty builds a battle fleet. Battleships its weight where the nation
 * has them, cruisers and a screen of destroyers with them, and a carrier once two battleships stand in front of her; a navy
 * with neither sails cruisers and destroyers. Of every mix the treasury pays for and the sea has room for, the one that
 * leaves the least unspent and stands nearest those shares. Neither side's pick reads the other's.
 */
function pickSea(budget: number, all: SeaClass[], night = false): { buys: Record<string, number>; works: number } {
  const has = night ? all.filter((k) => k !== 'cv') : all; // (nothing flies off a deck in the dark)
  const shares: Record<SeaClass, number> = has.includes('bb') ? { bb: 0.5, cv: has.includes('cv') ? 0.13 : 0, ca: 0.21, dd: 0.16 } : { bb: 0, cv: 0, ca: 0.65, dd: 0.35 };
  const most = (k: SeaClass, left: number, room: number): number => (has.includes(k) ? Math.min(Math.floor(left / seaCost(k)), Math.floor(room / SHIPS[k].count)) : 0);
  let best: Record<string, number> = {}, bestAt = -Infinity;
  for (let bb = 0; bb <= most('bb', budget, SEA_ROOM); bb++) {
    const m1 = budget - bb * seaCost('bb'), r1 = SEA_ROOM - bb;
    for (let cv = 0; cv <= (bb > 1 ? Math.min(1, most('cv', m1, r1)) : 0); cv++) {
      const m2 = m1 - cv * seaCost('cv'), r2 = r1 - cv;
      for (let ca = 0; ca <= most('ca', m2, r2); ca++) {
        const dd = most('dd', m2 - ca * seaCost('ca'), r2 - ca * SHIPS.ca.count);
        if (!dd) continue; // (no fleet sails without a screen)
        const mix: Record<SeaClass, number> = { bb, cv, ca, dd }, spent = SEA_CLASSES.reduce((n, k) => n + mix[k] * seaCost(k), 0);
        const at = 2 * (spent / budget) - SEA_CLASSES.reduce((n, k) => n + Math.abs(mix[k] * seaCost(k) / budget - shares[k]), 0);
        if (at > bestAt + 1e-9) { bestAt = at; best = mix; }
      }
    }
  }
  return { buys: Object.fromEntries(Object.entries(best).filter(([, n]) => n > 0)), works: 0 };
}

export function customArmy(spec: CustomSpec, who: 'me' | 'them' = 'them') {
  readTerrain();
  if (spec.domain === 'sea') {
    const mine = who === 'me' ? spec.me : spec.them, pick = pickSea(budgetOf(spec), shipsOf(mine.nat), spec.kind === 'night');
    return { ...pick, spent: spentOf(spec, { ...mine, ...pick }, false), budget: budgetOf(spec), room: SEA_ROOM };
  }
  const terrain = terrainOf(spec);
  const attacking = (who === 'me') === (spec.role === 'att');
  const other = who === 'me' ? spec.them : spec.me;
  const budget = budgetOf(spec);
  const foeWorks = !attacking ? false : !!(other?.buys && other.works);
  const room = roomOf(spec, who, terrain, attacking ? foeWorks : false);
  const pick = spec.domain === 'air' ? pickAir(budget, attacking, spec.kind ?? 'bomb') : pickLand(budget, room, roadsOf(spec, who, terrain), attacking, terrain, foeWorks);
  const side: CustomSide = { ...(who === 'me' ? spec.me : spec.them), buys: pick.buys, works: pick.works };
  return { buys: pick.buys, works: pick.works, spent: spentOf(spec, side, !attacking), budget, room };
}

// ---- Whether the picks can be fought -------------------------------------------------------------------------------

/** Each side's army as it will fight: its own picks, or the computer's where it left them to the computer. */
function settled(spec: CustomSpec): CustomSpec {
  const out: CustomSpec = { ...spec, me: { ...spec.me }, them: { ...spec.them } };
  // (the defence's works first: the attack's room for guns follows them)
  const order: ('me' | 'them')[] = spec.role === 'att' ? ['them', 'me'] : ['me', 'them'];
  for (const who of order) {
    // (an army left to the computer is null; an empty one is his, with nothing in it yet)
    if (out[who].buys) continue;
    const a = customArmy(out, who);
    out[who] = { ...out[who], buys: a.buys, works: a.works };
  }
  return out;
}

export function customCheck(raw: CustomSpec) {
  readTerrain();
  const spec = settled(raw);
  const budget = budgetOf(spec);
  const terrain = terrainOf(spec);
  const place = spec.domain === 'sea' ? byId(SEA_PLACES, spec.place) : spec.domain === 'air' ? byId(AIR_PLACES, spec.place) : byId(LAND_PLACES, spec.place);
  const defSide = spec.role === 'att' ? spec.them : spec.me;
  const defWorks = !!defSide.works;
  const sideState = (who: 'me' | 'them') => {
    const s = spec[who];
    const defending = (who === 'me') !== (spec.role === 'att');
    const n = spec.domain === 'sea' ? shipsIn(s.buys) : Object.values(s.buys ?? {}).reduce((a, b) => a + Math.max(0, Math.floor(b || 0)), 0);
    const guns = Math.max(0, Math.floor(s.buys?.art ?? 0));
    return { spent: spentOf(spec, s, defending), budget, room: roomOf(spec, who, terrain, defending ? false : defWorks), roads: roadsOf(spec, who, terrain), count: n, guns, buys: s.buys ?? {}, works: s.works ?? 0 };
  };
  const me = sideState('me'), them = sideState('them');
  const why = spec.domain === 'sea' ? whyNotSea(spec, place, me, them) : whyNot(spec, place, me, them);
  return { ok: !why, why, me, them };
}

/** Why the two fleets cannot meet yet, or null: the land's and the air's questions, and what the sea field can fight. */
function whyNotSea(spec: CustomSpec, place: unknown, me: { spent: number; budget: number; room: number; count: number; buys: Record<string, number> }, them: typeof me): string | null {
  if (!place) return 'Pick a sea.';
  if (!nationRow(spec.me.nat)?.name || !nationRow(spec.them.nat)?.name) return 'Pick a nation for each side.';
  if (spec.me.nat === spec.them.nat) return 'Pick two different nations: one for you and one for the computer.';
  const of = (x: typeof me, k: SeaClass): number => Math.max(0, Math.floor(x.buys[k] ?? 0));
  for (const [s, side, who] of [[me, spec.me, 'Your fleet'], [them, spec.them, 'The computer\'s fleet']] as const) {
    const has = shipsOf(side.nat), name = nationRow(side.nat).name!;
    if (!has.length) return `${name} has no coast, and no navy: pick a nation with a harbour.`;
    if (s.count === 0) return `${who} has nothing in it yet.`;
    if (s.spent > s.budget) return `${who} costs ${(s.spent * 100).toLocaleString('en-US')}, more than the treasury of ${(s.budget * 100).toLocaleString('en-US')}.`;
    if (s.count > s.room) return `${who} has ${s.count} ships; there is room in this battle for ${s.room}.`;
    const never = SEA_CLASSES.find((k) => of(s, k) > 0 && !has.includes(k));
    if (never) return `${name} has no ${NAVY.classes[never].many} and could not build one: only a great power's navy can.`;
    if (of(s, 'bb') + of(s, 'ca') + of(s, 'dd') === 0) return `${who} needs ships with guns: carriers cannot hold the sea alone.`;
  }
  if (spec.kind === 'night' && (of(me, 'cv') || of(them, 'cv'))) return 'Aircraft cannot fly off a carrier in the dark: leave the carriers in port, or fight by day.';
  // (the field flies no planes: an action of carriers on both sides with no battleship in it is one the staff settles)
  if (of(me, 'cv') && of(them, 'cv') && !of(me, 'bb') && !of(them, 'bb')) return 'Carriers on both sides and no battleship: the two fleets would never come within gun range. Put a battleship in one of them.';
  return null;
}

function whyNot(spec: CustomSpec, place: unknown, me: { spent: number; budget: number; room: number; roads: number; count: number; guns: number; buys: Record<string, number> }, them: typeof me): string | null {
  if (!place) return 'Pick a battlefield.';
  if (!NATIONS[spec.me.nat]?.name || !NATIONS[spec.them.nat]?.name) return 'Pick a nation for each side.';
  if (spec.me.nat === spec.them.nat) return 'Pick two different nations: one for you and one for the computer.';
  for (const [s, who] of [[me, 'Your army'], [them, 'The computer\'s army']] as const) {
    if (s.count === 0) return `${who} has nothing in it yet.`;
    if (s.spent > s.budget) return `${who} costs ${(s.spent * 100).toLocaleString('en-US')}, more than the treasury of ${(s.budget * 100).toLocaleString('en-US')}.`;
    if (s.count > s.room) return `${who} has ${s.count} ${spec.domain === 'air' ? 'wings' : 'corps'}; there is room on this ground for ${s.room}.`;
    if (s.count - s.guns > s.roads) return `${who} has ${s.count - s.guns} corps on the roads in; there is room for ${s.roads} (only artillery can join past that, against a dug-in defence).`;
    if (spec.domain === 'land' && !Object.entries(s.buys).some(([k, n]) => n > 0 && k !== 'art' && k !== 'eng')) return `${who} needs infantry or tanks: guns and engineers cannot take or hold ground alone.`;
    if (spec.domain === 'air' && spec.kind === 'bomb' && s === (spec.role === 'att' ? me : them) && !(s.buys.bmr > 0)) return 'A bombing raid needs bombers.';
  }
  return null;
}

// ---- The sandbox: a war with only the two armies in it --------------------------------------------------------------

/** The tech tree's land, air, doctrine and naval steps up to a kit era, with the nation's own start. */
function kitTechs(nat: string, tier: number): string[] {
  const out = new Set<string>(TECH.start[nat] ?? []);
  for (const t of TECH.techs) if (t.tier <= tier && ['land', 'air', 'doctrine', 'naval'].includes(t.branch)) out.add(t.id);
  return [...out];
}

/** The month the battle is fought in: the battlefield's month, in the year of the newer of the two kit eras. */
function turnOf(year: number, month: number): number {
  // (turn 1 is September 1939)
  const t = (year - 1939) * 12 + (month - 1) - 7;
  return t >= 1 ? t : t + 12;
}

let lastWhy = '';

interface Sandbox { g: Game; target: Region; from: Region; att: Corps[]; def: Corps[]; attNat: string; defNat: string; spec: CustomSpec }

function setSide(g: Game, nat: string, s: CustomSide): void {
  const n = g.nations[nat];
  n.alive = true;
  // Training stands where the campaign keeps a nation's quality; the national handcuffs stay out (see the head of the file).
  n.quality = TRAINING[Math.max(0, Math.min(TRAINING.length - 1, s.train ?? trainingOf(nat)))].q;
  // (no air force standing behind the army: in a land battle of his own nothing flies over the field but what he buys,
  // and today that is nothing; fighters on call over a land battle are a later step)
  n.air = 0;
  n.blitz = false;
  n.slowCommand = false;
  n.maxAttack = 0;
  // (no league, no bloc: the two are at war with each other and allied to nobody)
  (n as { align?: string | null }).align = null;
  (n as { league?: unknown }).league = undefined;
  n.atWar = [];
  if (n.tech) n.tech = { ...n.tech, done: kitTechs(nat, Math.max(1, Math.min(4, s.kit ?? 3))), work: [] };
}

/**
 * The province the attack comes from: the battlefield's own pick where no river lies between (an attack over a river at
 * these odds is one the staff settles, src/battle/land/offered.ts), else the first province next door on dry ground with
 * none, the same ground first.
 */
function approach(g: Game, target: Region, wanted: Region | undefined): Region | null {
  const dry = (r: Region | undefined): boolean => !!r && target.nb.includes(r.id) && !riverBetween(g, r.id, target.id) && !(r as { sea?: boolean }).sea;
  if (dry(wanted)) return wanted!;
  const next = target.nb.map((i) => g.regions[i]).filter((r) => dry(r));
  next.sort((a, b) => (a.terrain === target.terrain ? 0 : 1) - (b.terrain === target.terrain ? 0 : 1) || a.id - b.id);
  return next[0] ?? (wanted && target.nb.includes(wanted.id) ? wanted : null);
}

/** The grand campaign's first month, set up afresh, in the battle's own month of the newer kit's year. */
function openedWar(seed: number, attSide: CustomSide, defSide: CustomSide, month: number): Game {
  const g = startOpen(createGame(seed, NATIONS[attSide.nat] ? attSide.nat : null), true);
  // (a sea power the chart does not know: a row of its own, with nothing but its name and its workshops)
  for (const { nat } of [attSide, defSide]) {
    if (g.nations[nat]) continue;
    g.nations[nat] = nationOf(nat, SEA_NATIONS[nat], -1);
    g.nations[nat].tech = { ...g.nations.UK.tech! };
    g.order.push(nat);
  }
  const tier = Math.max(attSide.kit ?? 3, defSide.kit ?? 3);
  g.turn = turnOf(KITS[Math.max(0, Math.min(3, tier - 1))].year, month);
  g.flags.custom = 1;
  return g;
}
/** Nobody else's armies, fleets or air in it: the battle is the two sides alone, at war with each other. */
function emptied(g: Game, attSide: CustomSide, defSide: CustomSide): void {
  const attNat = attSide.nat, defNat = defSide.nat;
  g.human = attNat;
  g.order = [attNat, defNat, ...g.order.filter((x) => x !== attNat && x !== defNat)];
  g.phase = 0;
  g.corps = [];
  for (const r of g.regions) r.units = [];
  g.airFleets = [];
  g.fleets = [];
  // (and nobody's sky won before the battle: what flies is what is bought)
  g.sky = {};
  g.raids = {};
  setSide(g, attNat, attSide);
  setSide(g, defNat, defSide);
  setWar(g, attNat, defNat);
}

function buildSandbox(raw: CustomSpec): Sandbox | null {
  lastWhy = '';
  const check = customCheck(raw);
  if (!check.ok) { lastWhy = check.why ?? 'This battle cannot be fought.'; return null; }
  const spec = settled(raw);
  const air = spec.domain === 'air';
  const place = air ? byId(AIR_PLACES, spec.place)! : byId(LAND_PLACES, spec.place)!;
  const attSide = spec.role === 'att' ? spec.me : spec.them, defSide = spec.role === 'att' ? spec.them : spec.me;
  const attNat = attSide.nat, defNat = defSide.nat;
  const seed = (spec.seed ?? 1939) >>> 0;
  // The player's side is the one the attack is ordered for while the ticket is made (landTicket and airTicket make the
  // attack the player could order); the ticket's sides are then marked for who commands which.
  const g = openedWar(seed, attSide, defSide, place.month);
  if (spec.luck) setRealLuck(g, true);
  for (const id of raw.rules ?? []) CUSTOM_RULES[id]?.set(g);
  emptied(g, attSide, defSide);
  const target = g.byName[place.region];
  const from = target ? approach(g, target, g.byName[place.from]) : null;
  if (!target || !from) { lastWhy = `${place.name} is not on this map.`; return null; }
  // The ground: the defence's own (its province, a depot, its town's guard stood down: the field army alone fights), the
  // attack's next door, each fed from where it stands.
  for (const [r, nat] of [[target, defNat], [from, attNat]] as const) {
    r.owner = nat; r.ctrl = nat; r.fort = null as unknown as Region['fort'];
    g.flags['depot:' + r.id] = 1;
    g.flags[`guard:${r.id}`] = 100;
    // (an air base on each, room for every wing either side can buy)
    if (air) g.flags[`af:${r.id}`] = 3;
  }
  const att: Corps[] = [], def: Corps[] = [];
  if (!air) {
    const raise = (nat: string, s: CustomSide, r: Region, out: Corps[], dug: boolean) => {
      let no = 1;
      for (const k of LAND_KINDS) {
        const n = Math.max(0, Math.floor(s.buys?.[k] ?? 0));
        const divs = landBuys().find((b) => b.kind === k)!.divs;
        for (let i = 0; i < n; i++) {
          const c = addCorps(g, nat, corpsName(nat, k, no++), k, divs, r.id, {});
          c.home = r.id;
          if (dug) c.dug = true;
          out.push(c);
        }
      }
    };
    raise(attNat, attSide, from, att, false);
    raise(defNat, defSide, target, def, !!defSide.works);
  }
  g.supplyDirty = true;
  computeSupply(g);
  for (const c of [...att, ...def]) c.supplied = true;
  return { g, target, from, att, def, attNat, defNat, spec };
}

/** A land battle of his own, as the 3D game's land rules take it (TC.landStartTicket), or why not. */
export function customLook(raw: CustomSpec) {
  if (raw?.domain !== 'land') return { ticket: null, why: 'That is not a land battle.' };
  const box = buildSandbox(raw);
  if (!box) return { ticket: null, why: lastWhy };
  const t = landTicket(box.g, box.att, box.target);
  if (!t) return { ticket: null, why: 'The two armies cannot meet on this ground.' };
  const why = staffOnly(t);
  if (why) return { ticket: null, why };
  // The sides: his and the computer's. The attack was made as his while the ticket was written; now it says who is who.
  const meAtt = box.spec.role === 'att';
  const p = LAND_PLACES.find((x) => x.id === box.spec.place)!;
  // (no fog in a battle of his own: both sides' armies are known, so the odds are the card's own, never a staff's band)
  const { seen: _seen, ...reckoning } = t.reckoning;
  // (the card's words on whose tanks are the better name his and theirs: told to the side he takes, not the attack's)
  if (!meAtt && tankWorthOn(box.g)) {
    box.g.human = box.defNat;
    t.lines = assess(box.g, box.att, box.target).lines;
    box.g.human = box.attNat;
  }
  const ticket = {
    ...t,
    reckoning,
    title: `A battle of your own: ${p.name.replace(/^The /, 'the ')}`.replace(/: the /, ': The '),
    att: { ...t.att, human: meAtt },
    def: { ...t.def, human: !meAtt },
    // (no history dial in a sandbox: the computer general fights in the style the situation calls for)
    hist: 4,
    attempt: 0,
  };
  // (Luck like real battles: the enemy's bar is shown against the odds he was shown, which here are the true ones)
  if (ticket.reckoning.spread?.real) ticket.reckoning.spread = realLuckFor(ticket);
  const designYears: Record<string, number> = {}, kitYears: Record<string, number> = {};
  for (const [nat, s] of [[box.attNat, box.spec.role === 'att' ? box.spec.me : box.spec.them], [box.defNat, box.spec.role === 'att' ? box.spec.them : box.spec.me]] as const) {
    designYears[nat] = KITS[Math.max(0, Math.min(3, (s.kit ?? 3) - 1))].year;
    // (each army its own kit, the Battle rules card's ownkit: each side's kit year by its own kit's research, read as a
    // campaign battle's is, never the newer side's for both)
    const k = kitYear(box.g, nat);
    if (k) kitYears[nat] = k;
  }
  return { ticket, live: { fog: false, seen: [], designYears, kitYears }, custom: { place: box.spec.place, region: box.target.id, turn: box.g.turn } };
}

/**
 * The war of its own a land battle of his own is fought on, for a probe or a test to hand a field's result back to (the
 * odds fixer's ODDS-3 test): its game, the two armies and the ground. Null where the battle cannot be fought.
 */
export function customSandbox(raw: CustomSpec): { g: Game; target: Region; att: Corps[]; def: Corps[] } | null {
  const box = raw?.domain === 'land' ? buildSandbox(raw) : null;
  return box ? { g: box.g, target: box.target, att: box.att, def: box.def } : null;
}

/** Why the last sandbox could not be built. */
export const customWhy = (): string => lastWhy;

/**
 * An air battle's sandbox: the raid's groups on airfields next door, the defence's fighters on the target's own fields
 * and its guns round it; for the battle bridge's airStart on this game instead of the campaign's.
 */
export function airSandbox(raw: CustomSpec): { g: Game; kind: string; target: number; ids: number[] } | null {
  if (raw?.domain !== 'air') { lastWhy = 'That is not an air battle.'; return null; }
  const box = buildSandbox(raw);
  if (!box) return null;
  const { g, target, from, attNat, defNat, spec } = box;
  const attSide = spec.role === 'att' ? spec.me : spec.them, defSide = spec.role === 'att' ? spec.them : spec.me;
  const ids: number[] = [];
  const wings = (nat: string, s: CustomSide, r: Region, out: number[] | null) => {
    for (const k of ['bmr', 'ftr'] as const) {
      const n = Math.max(0, Math.floor(s.buys?.[k] ?? 0));
      const count = airBuys().find((b) => b.kind === k)!.count ?? 100;
      for (let i = 0; i < n; i++) {
        const f = foundAirFleet(g, nat, r, `${g.nations[nat].adj} ${k === 'ftr' ? 'Fighter' : 'Bomber'} Wing ${i + 1}`, k, count);
        if (k === 'ftr') { f.ftr = count; f.est = { ftr: count, bmr: 0 }; } else { f.bmr = count; f.est = { ftr: 0, bmr: count }; }
        // (the defence's fighters rise against raids in reach on 'support', as a defending air force's do)
        f.mission = (out ? 'defend' : 'support') as typeof f.mission;
        f.ready = 1;
        out?.push(f.id);
      }
    }
  };
  wings(attNat, attSide, from, ids);
  wings(defNat, defSide, target, null);
  // The guns round the target.
  const flak = Math.max(0, Math.min(3, Math.floor(defSide.works ?? 0)));
  if (flak) g.flags[`wk:aa:${target.id}`] = flak;
  void defNat;
  return { g, kind: spec.kind === 'superiority' ? 'superiority' : 'bomb', target: target.id, ids };
}

/**
 * The raid paid on the war of your own (the raider's order, airAct), its after card told from his side: when he defends,
 * the card is made again with him as the defender ('your fighters', the raiders' losses as the enemy's).
 */
export function customAirSettle(g: Game, kind: string, target: number, ids: number[], me: Role, fought?: FoughtAir): unknown {
  const out = airAct(g, `raid:${kind}:${target}:${ids.join('.')}`, fought);
  if (!out || !out.ok || me !== 'def' || !fought) return out;
  const rep = g.airReports.find((r) => r.id === out.report);
  if (!rep) return out;
  const was = g.human;
  g.human = rep.defNat;
  try { return { ...out, after: afterCard(g, rep, fought) }; } finally { g.human = was; }
}
// ---- At sea --------------------------------------------------------------------------------------------------------

/** A sea battle of his own as the field takes it: its ticket, the war of its own it is booked on, and where it is fought. */
export interface SeaBox { g: Game; ticket: SeaTicket; att: Fleet; def: Fleet; zone: Game['seas'][number]; look: FieldLook; me: Role }

/**
 * A sea battle's sandbox: the two fleets, whole, fit and with full decks, in open water no coast's aircraft reach, and no
 * admiral named on either side. A fleet's weight is its ships' own (the campaign's fleetPower) times its training, from the
 * ladder every nation climbs, and its kit; its flag's record at sea (navy.json quality) and traits stay out of it, as an
 * army's do on land.
 */
export function seaSandbox(raw: CustomSpec): SeaBox | null {
  lastWhy = '';
  if (raw?.domain !== 'sea') { lastWhy = 'That is not a sea battle.'; return null; }
  const check = customCheck(raw);
  if (!check.ok) { lastWhy = check.why ?? 'This battle cannot be fought.'; return null; }
  const spec = settled(raw), place = byId(SEA_PLACES, spec.place)!;
  const attSide = spec.role === 'att' ? spec.me : spec.them, defSide = spec.role === 'att' ? spec.them : spec.me;
  const g = openedWar((spec.seed ?? 1939) >>> 0, attSide, defSide, place.month);
  for (const id of raw.rules ?? []) SEA_RULES[id]?.(g);
  emptied(g, attSide, defSide);
  // (a far sea is not on every chart: the battle is then booked in another, and carries this one's name and water)
  const zone = g.seas.find((z) => z.key === place.key) ?? g.seas[0];
  const fleet = (s: CustomSide): Fleet => {
    const ships: SeaShips & { ss: number } = { bb: 0, cv: 0, ca: 0, dd: 0, ss: 0 };
    for (const k of SEA_CLASSES) ships[k] = Math.max(0, Math.floor(s.buys?.[k] ?? 0)) * SHIPS[k].count;
    const adj = g.nations[s.nat].adj;
    const f = addFleet(g, { nat: s.nat, name: `${adj} Fleet`, base: '', port: 'its home port', home: zone.key, zone: zone.key, duty: 'patrol', ships } as never);
    f.zone = zone.id; f.stance = 'patrol'; f.ready = 1; f.admiral = null;
    return f;
  };
  const att = fleet(attSide), def = fleet(defSide);
  // The carriers' wings, raised with their decks full as a campaign opens them.
  delete g.flags.carriers;
  openCarriers(g);
  // What each fleet weighs beside its ships: its training and its kit, in place of all the campaign multiplies them by.
  const mulOf = (s: CustomSide): number => trainOf(s) * techMul(g, s.nat, 'navy');
  const weigh = (f: Fleet, s: CustomSide): number => (fleetPower(g, f) / fleetTicket(g, f, 'att').mul) * mulOf(s);
  const A = weigh(att, attSide), D = weigh(def, defSide);
  const t = seaTicket(g, { turn: g.turn, zone: zone.id, nat: att.nat, mine: [att.id], met: [def.id], A, D, airA: 0, airD: 0 });
  t.place.fleets[0].mul = mulOf(attSide);
  t.place.fleets[1].mul = mulOf(defSide);
  const water = sailorsOn(g) ? waterOf(place.key, place.month - 1) : null;
  const { sailors: _band, night: _dark, ...rest } = t.place;
  const night = spec.kind === 'night' ? nightFor(g, { turn: g.turn, zone: zone.id, nat: att.nat }, { att: att.nat, def: def.nat }) : null;
  const ticket: SeaTicket = {
    ...t,
    seed: (spec.seed ?? 1939) >>> 0,
    title: `A battle of your own: ${place.name.replace(/^The /, 'the ')}`.replace(/: the /, ': The '),
    place: { ...rest, zoneName: place.sea, ...(water ? { sailors: { water } } : {}), ...(night ? { night } : {}) },
    reckoning: { A, D, odds: A / D, dice: DICE, even: 1 },
    att: { ...t.att, human: spec.role === 'att' },
    def: { ...t.def, human: spec.role === 'def' },
  };
  const { year, month } = turnToDate(g.turn);
  return { g, ticket, att, def, zone, look: { when: { year, month }, latLon: [place.at[0], place.at[1]] }, me: spec.role };
}
const trainOf = (s: CustomSide): number => TRAINING[Math.max(0, Math.min(TRAINING.length - 1, s.train ?? trainingOf(s.nat)))].q;

/**
 * The battle booked on the war of its own, by the campaign's own fleet action, for what the field leaves to it: handed to
 * the staff, the ships their settlement cost each side in all, which the after card then tells.
 */
export function customSeaSettle(box: SeaBox, r: FieldResult): object {
  const { g, att, def, zone, ticket, me } = box;
  let told: Record<Role, SeaShips> | undefined;
  if ((r.extra as { toDice?: boolean } | undefined)?.toDice) {
    const was = seaField.fought, fought = foughtOf(r);
    seaField.fought = () => fought;
    try {
      const rep = fleetAction(g, zone, att.nat, [att], [def], seaRng(g, 'custom'), 0, 0);
      const only = ({ bb, cv, ca, dd }: SeaShips): SeaShips => ({ bb, cv, ca, dd });
      told = { att: only(rep.att[0].sunk), def: only(rep.def[0].sunk) };
    } catch { told = undefined; } finally { seaField.fought = was; }
  }
  return { after: seaAfter(ticket, r, me, { told }) };
}

/**
 * The calls the table takes. 'luck' answers whether a land battle of his own is fought with luck like real battles: the
 * war he has open says so where he switched it, and with none open it is on, as it ships.
 * 'rules': the campaign switches a land battle of his own follows (customRules).
 */
export function customCalls(h: { luck?: () => boolean; rules?: () => string[]; seaRules?: () => string[]; seaStartOn?: (ticket: SeaTicket, P: FieldLook, settle: (r: FieldResult) => object) => unknown; airStartOn?: (g: Game, kind: string, target: number, ids: number[], nat: string, me: Role, settle?: (fought?: FoughtAir) => unknown) => unknown }) {
  return {
    customOffer,
    customArmy: (spec: CustomSpec, who?: 'me' | 'them') => customArmy(spec, who === 'me' ? 'me' : 'them'),
    customCheck,
    customLook: (spec: CustomSpec) => customLook(spec && {
      ...spec, ...(spec.luck === undefined && h.luck ? { luck: h.luck() } : {}),
      ...(spec.rules === undefined && h.rules ? { rules: h.rules() } : {}),
    }),
    customWhy,
    customAirStart(spec: CustomSpec) {
      const box = airSandbox(spec);
      if (!box || !h.airStartOn) return null;
      // (the raid is the attacker's: his when he attacks, the computer's when he defends)
      const me: Role = spec.role === 'def' ? 'def' : 'att';
      return h.airStartOn(box.g, box.kind, box.target, box.ids, box.g.human ?? '', me, (f) => customAirSettle(box.g, box.kind, box.target, box.ids, me, f));
    },
    customSeaStart(spec: CustomSpec) {
      const box = seaSandbox(spec && { ...spec, ...(spec.rules === undefined && h.seaRules ? { rules: h.seaRules() } : {}) });
      return box && h.seaStartOn ? h.seaStartOn(box.ticket, box.look, (r) => customSeaSettle(box, r)) : null;
    },
  };
}
