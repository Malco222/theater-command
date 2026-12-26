// Snow lying on a land battle's field, reckoned once on the rules' side (release 2, the row `snowquiet`; Brian, 28 November
// 2026: "in winter, gunfire and engines carry half as far, so ambushes get closer before they're heard"; the design
// director's ruling DD-0236, form 2: "one fact, snow lying on this field").
//
// Until this row the 3D game alone knew whether a field lay under snow: Battle/LandScape.cpp's SnowOf, from the place, the
// month, the campaign's weather word and the battle's seed. This is that same reckoning, read off the same recording's
// header the 3D game reads, so the rules can know what is drawn. With the row on, the header carries the answer
// (field.snow) and the 3D game lays the snow it is sent; it never works out a second one. With the row off nothing here is
// asked, no word of it is sent, and the 3D game lays its own as ever.
//
// It is a copy of LandScape.cpp's ClimateOf, CountryOf, Pick, WinterOf and SnowOf, and of Battle/WorldClimate.h's table, in
// their words and their order: change one side and the other must change with it. tests/land-snowquiet.test.ts holds the
// table to the header row by row, and Tools/land_live/snow.sh holds every answer to the 3D game's own code.

/** What the reckoning reads of a recording's header (LiveBattle.header, and any recording LandFeed reads). */
export interface SnowField {
  seed: number;
  date: string;
  weather?: string;
  sky?: { latLon?: [number, number] };
  field: { ground: ArrayLike<number>; grounds: readonly string[]; place: { terrain?: string }; look?: string; snow?: number; steppe?: { fields?: { xs?: ArrayLike<number>; ys?: ArrayLike<number> } } | null };
}

type Look = 'bocage' | 'steppe' | 'desert' | 'med' | 'jungle' | 'island' | 'farmland' | 'drysteppe' | 'rice' | 'america' | 'plain' | 'city';
const LOOKS: readonly Look[] = ['bocage', 'steppe', 'desert', 'med', 'jungle', 'island', 'farmland', 'drysteppe', 'rice', 'america', 'plain', 'city'];
/** A recording's other words for a look (LandScape::LookOf). */
const LOOK_WORDS: Record<string, Look> = {
  mediterranean: 'med', drysouth: 'med', italy: 'med', pacific: 'island', beach: 'island', atoll: 'island', dry: 'drysteppe', mongolia: 'drysteppe',
  khalkhin: 'drysteppe', paddy: 'rice', paddies: 'rice', china: 'rice', monsoon: 'rice', usa: 'america', midwest: 'america', cornbelt: 'america',
  northamerica: 'america', dryplain: 'plain', manchuria: 'plain', northchina: 'plain', india: 'plain', ruins: 'city', urban: 'city', town: 'city',
};

/** The world's climates, Battle/WorldClimate.h's Boxes: [climate, west, east, south, north], a later box over an earlier one. */
export const CLIMATES: readonly (readonly [string, number, number, number, number])[] = [
  ['tundra', -180, 180, 66, 90], // the far north
  ['taiga', -180, 180, 50, 66], // the northern forest belt
  ['temperate', -180, 180, 30, 50], // the middle latitudes
  ['savanna', -180, 180, 8, 30], // the northern tropics, where no other box says otherwise
  ['jungle', -180, 180, -8, 8], // the equator
  ['savanna', -180, 180, -25, -8], // the southern tropics
  ['drysouth', -180, 180, -35, -25], // the southern dry belt
  ['temperate', -180, 180, -47, -35], // the southern middle latitudes
  ['steppe', -180, 180, -60, -47], // the far south
  ['temperate', -11, 60, 50, 57.5], // Britain to central Russia
  ['temperate', 4, 20, 55, 60], // southern Scandinavia
  ['tundra', 14, 42, 67.5, 72], // Lapland and Kola
  ['drysouth', -10, 45, 34, 44], // the Mediterranean
  ['prairie', 28, 42, 45, 51], // the Ukraine
  ['steppe', 42, 60, 44, 51], // the lower Volga
  ['desert', -18, 40, 16, 33], // the Sahara
  ['drysouth', -10, 12, 33.5, 37.5], // the Maghreb coast
  ['desert', 34, 60, 12, 33], // Arabia and the Syrian desert
  ['steppe', 44, 62, 26, 38], // the Iranian plateau
  ['desert', 52, 61, 28, 35], // the Iranian salt deserts
  ['jungle', -14, 10, 4, 8.5], // the Guinea coast
  ['jungle', 8, 30, -6, 5.5], // the Congo basin
  ['savanna', 30, 42, -12, 6], // East Africa
  ['steppe', 40, 52, -1, 12], // the Horn of Africa
  ['desert', 11, 20, -30, -16], // the Namib
  ['steppe', 19, 27, -28, -19], // the Kalahari
  ['prairie', 24, 31, -31, -25], // the veld
  ['drysouth', 17, 26, -35, -31], // the Cape
  ['monsoon', 29, 33, -31, -26], // the Natal coast
  ['jungle', 47.5, 51, -25, -12], // eastern Madagascar
  ['steppe', 47, 85, 46, 53], // the Kazakh steppe
  ['desert', 52, 68, 37, 45], // the Turan deserts
  ['steppe', 60, 70, 29, 37], // Afghanistan
  ['desert', 58, 67, 24, 30], // Baluchistan
  ['dryplain', 72, 88, 8, 30], // the plains of India
  ['dryplain', 67, 76, 24, 33], // the Indus
  ['desert', 68, 74, 24, 29.5], // the Thar
  ['jungle', 73, 77.5, 8, 20], // the Malabar coast
  ['jungle', 79, 82, 5.5, 10], // Ceylon
  ['monsoon', 85, 95, 20, 28], // Bengal and Assam
  ['alpine', 76, 102, 28.5, 37], // Tibet
  ['desert', 76, 92, 36.5, 42], // the Taklamakan
  ['steppe', 80, 92, 43, 48], // Dzungaria
  ['steppe', 88, 120, 44, 50.5], // Mongolia
  ['desert', 92, 112, 39, 45], // the Gobi
  ['dryplain', 108, 122, 32, 41], // the North China plain
  ['prairie', 120, 131, 41, 49], // Manchuria
  ['temperate', 124.5, 131, 38, 42], // northern Korea and the hills east of Mukden (added 14 Nov...
  ['temperate', 126.5, 131, 42, 44.5], // the Changbai hills (added 14 November; after Manchuria an...
  ['taiga', 128, 142, 44, 56], // the Amur and the coast range
  ['monsoon', 100, 123, 21, 32], // central and southern China
  ['jungle', 92, 110, 8, 24], // Burma, Siam and Indochina
  ['monsoon', 98, 106, 12, 18], // the plain of Siam
  ['monsoon', 94.5, 97, 16, 23], // the Irrawaddy
  ['monsoon', 104.5, 108, 19.5, 22], // Tonkin
  ['monsoon', 104, 107, 9, 12], // the Mekong delta
  ['jungle', 95, 160, -11, 20], // Malaya, the Indies, the Philippines and New Guinea
  ['monsoon', 105, 115, -9, -6], // Java
  ['taiga', 140, 146, 42, 46], // Hokkaido
  ['monsoon', 129.5, 142.5, 30.5, 41.5], // Japan south of Hokkaido (added 14 November; keep the wood...
  ['monsoon', 123, 131.5, 24, 30.5], // the Ryukyu islands
  ['monsoon', 124.5, 129.5, 34, 39], // southern Korea
  ['tundra', 158, 192, 58, 72], // Chukotka and northern Kamchatka
  ['steppe', 114, 150, -36, -17], // the dry margin of Australia
  ['desert', 117, 141, -31, -19.5], // the Australian desert
  ['savanna', 120, 146, -18.5, -11], // the tropical north of Australia
  ['jungle', 144.5, 147, -19, -10.5], // the Queensland coast
  ['temperate', 148.5, 154, -38, -24], // the east coast of Australia
  ['prairie', 140, 148.5, -37, -32], // the Murray
  ['temperate', 143, 149, -44, -37], // Victoria and Tasmania
  ['drysouth', 114.5, 119, -35.5, -30.5], // the south-west corner
  ['temperate', 166, 179, -47.5, -34], // New Zealand
  ['jungle', 150, 230, -25, 25], // the islands of the Pacific
  ['tundra', -168, -141, 67.5, 72], // the north slope of Alaska
  ['tundra', -168, -158, 58, 67], // the Bering coast
  ['tundra', -112, -60, 62, 72], // the barren grounds
  ['tundra', -96, -60, 57, 62], // Hudson Bay and Ungava
  ['ice', -56, -18, 60, 72], // the Greenland ice cap
  ['tundra', -25, -13, 63, 67], // Iceland
  ['taiga', -136, -122, 48, 60], // the rain coast
  ['prairie', -114, -96, 49, 54], // the prairie provinces
  ['prairie', -104, -95, 30, 49], // the Great Plains
  ['steppe', -120, -104, 38, 49], // the sagebrush country
  ['desert', -118, -106, 28, 38], // the south-western deserts
  ['desert', -116, -108, 23, 32], // Sonora and Lower California
  ['steppe', -106, -99, 20, 29], // the Mexican plateau
  ['drysouth', -124, -118, 32, 40], // California
  ['temperate', -97, -75, 25, 31], // the Gulf coast and Florida
  ['drysouth', -106, -97, 16, 22], // the Pacific slope of Mexico
  ['jungle', -98, -77, 7, 19], // Yucatan and Central America
  ['monsoon', -85, -59, 10, 24], // the Caribbean islands
  ['jungle', -79, -47, -13, 7], // the Amazon
  ['jungle', -62, -50, 2, 9], // the Guianas
  ['savanna', -73, -61, 4, 10], // the Llanos
  ['savanna', -45, -35, -16, -3], // the dry north-east of Brazil
  ['monsoon', -48, -39, -26, -14], // the Atlantic coast of Brazil
  ['alpine', -72, -65, -24, -14], // the Altiplano
  ['desert', -81.5, -79.5, -7, -4], // the Sechura coast of Peru
  ['desert', -80.5, -78, -10, -7], // the coast of Peru at Trujillo
  ['desert', -79, -76.3, -13, -10], // the coast of Peru at Lima
  ['desert', -77, -74.5, -15.5, -13], // the coast of Peru at Ica
  ['desert', -75.5, -71.5, -17, -15.5], // the coast of Peru at Arequipa
  ['desert', -72.5, -69.9, -18.5, -17], // the coast at Tacna and Arica
  ['desert', -71, -68, -27, -18.5], // the Atacama
  ['prairie', -66, -56, -40, -29], // the Pampas
  ['prairie', -58, -49, -35, -27], // Uruguay and the far south of Brazil
  ['steppe', -73, -62, -53, -39], // Patagonia
  ['taiga', -76, -71.5, -55, -37], // the wet coast of southern Chile
  ['drysouth', -73, -70, -37, -30], // central Chile
];

/** The climate's word at a place (WorldClimate::At). */
export function climateAt(lat: number, lon: number): string {
  while (lon > 180) lon -= 360;
  while (lon < -180) lon += 360;
  let out = 'temperate';
  for (const [look, west, east, south, north] of CLIMATES) {
    // (the Pacific's box runs on past the date line: its east is 230)
    const within = (lon >= west && lon <= east) || (east > 180 && lon + 360 >= west && lon + 360 <= east);
    if (within && lat >= south && lat <= north) out = look;
  }
  return out;
}

const clamp01 = (x: number): number => (x < 0 ? 0 : x > 1 ? 1 : x);
const smooth = (e0: number, e1: number, x: number): number => { const t = clamp01((x - e0) / (e1 - e0)); return t * t * (3 - 2 * t); };

const U64 = (x: bigint): bigint => BigInt.asUintN(64, x);
const mix = (h: bigint): bigint => {
  h ^= h >> 33n;
  h = U64(h * 0xff51afd7ed558ccdn);
  h ^= h >> 33n;
  h = U64(h * 0xc4ceb9fe1a85ec53n);
  return h ^ (h >> 33n);
};
const hash = (a: bigint, b: bigint): bigint => mix(U64(a * 0x9e3779b97f4a7c15n) ^ mix(U64(b + 0x632be59bd9b4e019n)));
/** A number from 0 to 1 fixed by the battle's seed and the month (LandScape::Unit(Hash(...))). */
const unit = (h: bigint): number => Number(h >> 11n) / 9007199254740992;

/** The month a recording's date names, 1 to 12; 7 where it names none (LandSight::MonthOf). */
export function monthNamed(date: string): number {
  const low = date.toLowerCase();
  const k = ['jan', 'feb', 'mar', 'apr', 'may', 'jun', 'jul', 'aug', 'sep', 'oct', 'nov', 'dec'].findIndex((m) => low.includes(m));
  return k < 0 ? 7 : k + 1;
}

/** A field as LandScape reads it. */
interface Read { lat: number; lon: number; month: number; seed: number; terrain: string; weather: string; look: string; snow: number; steppe: boolean; ground: ArrayLike<number>; grounds: readonly string[]; tried(word: string): boolean }

/** Bosnia, Serbia, Skopje, Bulgaria: the Balkans behind the Dinaric Alps (LandScape::InlandBalkans). */
const inlandBalkans = (lat: number, lon: number): boolean => lat >= 41.6 && lat <= 45.2 && lon <= 29 && lon >= 17.3 + 1.7 * Math.max(0, 44 - lat);

/** ClimateOf: the table, the plain under the Himalaya's foot taken out of the Tibet box with the "climate" look on. */
function climateOf(f: Read): string {
  const c = climateAt(f.lat, f.lon);
  if (f.tried('climate') && c === 'alpine' && f.lat < 30.2 && f.lon >= 72 && f.lon < 81) return 'dryplain';
  // (the inland Balkans and the Caucasus' north foot, out of the Mediterranean's box: LandScape::ClimateOf)
  if (f.tried('climate') && c === 'drysouth' && (inlandBalkans(f.lat, f.lon) || (f.lat >= 42.6 && f.lon >= 41.5 && f.lon < 45.5))) return 'temperate';
  // (Casablanca and the Maghreb between the coast's box and the Sahara's)
  if (f.tried('climate') && c === 'temperate' && f.lat >= 32.5 && f.lat < 34.5 && f.lon >= -10 && f.lon < 12) return 'drysouth';
  return c;
}

/** CountryOf: the country's look at a place from its climate. */
function countryOf(f: Read): Look {
  const c = climateOf(f), { lat, lon, terrain } = f;
  if (terrain === 'desert' || c === 'desert') return 'desert';
  if (f.tried('climate') && lat > 0 && lon >= 25 && lon <= 50) {
    if (c === 'temperate' && lat < 41.5) return 'med';
    if (c === 'steppe' && lat < 34.5 && lon < 48.5 && terrain !== 'mountain' && terrain !== 'hills') return 'desert';
  }
  const shore = terrain === 'island' || terrain === 'beach';
  if (f.tried('rice') && !shore && ((c === 'monsoon' && lat >= 22 && lon >= 98) || (c === 'temperate' && lon > 124 && lon < 131.5 && lat > 33 && lat < 42))) return 'rice';
  if (f.tried('plain') && !shore && (c === 'dryplain' || (c === 'prairie' && lon > 118 && lon < 132 && lat > 40 && lat < 50))) return 'plain';
  if (f.tried('america') && lon > -125 && lon < -52 && lat > 28 && lat < 56 && (c === 'temperate' || c === 'prairie') && !shore) return 'america';
  if (c === 'drysouth') return 'med';
  if (c === 'jungle' || c === 'monsoon' || c === 'savanna') {
    if (terrain === 'coast' || shore) return 'island';
    let water = 0;
    for (let k = 0; k < f.ground.length; k++) if (f.grounds[f.ground[k]] === 'water') water++;
    return f.ground.length > 0 && water * 12 > f.ground.length ? 'island' : 'jungle';
  }
  if (c === 'steppe' && (!(lon > 38 && lon < 47 && lat > 43) || (lon > 43.2 && lat > 44.4 && lat < 47.4))) return 'drysteppe';
  if (c === 'temperate' && lon < 0.6 && lon > -5.5 && lat > 46.5 && lat < 49.9) return 'bocage';
  if (c === 'temperate' && lon < 1.8 && lon > -6 && lat >= 49.9 && lat < 55.5) return 'bocage';
  return 'farmland';
}

/** Pick, for the snow: a city's winter is the country's round it, so the city's own look is never asked for. */
function lookOf(f: Read): Look {
  if (f.look) {
    const l = (LOOKS as readonly string[]).includes(f.look) ? (f.look as Look) : LOOK_WORDS[f.look];
    if (l && l !== 'city') return l;
    if (l === 'city' && f.tried('city')) return countryOf(f);
  }
  return f.steppe ? 'steppe' : countryOf(f);
}

const heightOf = (terrain: string): number => (terrain === 'mountain' ? 0.3 : terrain === 'hills' ? 0.1 : 0);

/** WinterOf: how hard the winter is at a place with the "climate" look on, 0 none to 1 Russia's. */
function winterOf(f: Read, l: Look): number {
  const lat = Math.abs(f.lat), lon = f.lon, north = f.lat > 0, up = heightOf(f.terrain);
  const plateau = north && ((lat >= 37.3 && lat <= 40.5 && lon >= 30.5 && lon <= 45) || (lat >= 30 && lat <= 39 && lon >= 45.5 && lon <= 61));
  let w: number;
  if (lat >= 58) w = 1;
  else if (north && lon >= 22 && lon < 60) w = (0.55 + 0.45 * smooth(44, 55, lat)) * smooth(38, 45, lat);
  else if (north && lon >= 6 && lon < 22) w = (0.3 + 0.4 * smooth(45, 54, lat)) * smooth(36, 44, lat);
  else if (north && lon >= 60 && lon < 140) w = smooth(38, 52, lat);
  else w = 0.12 * smooth(48, 53, lat);
  if (north && lat >= 49.4 && lat <= 51 && lon >= 4.6 && lon <= 7.6) w = Math.max(w, 0.78);
  if (plateau) w = Math.max(w, 0.45);
  w += up * smooth(30, 40, lat);
  if (l === 'med') w = 2 * up * smooth(30, 42, lat) + (plateau ? 0.45 : 0);
  if (l === 'drysteppe') w *= 0.75;
  return w;
}

/** SnowOf: the snow lying, 0 none to 1 deep. */
function snowOf(f: Read, l: Look): number {
  if (f.snow >= 0) return clamp01(f.snow);
  if (l === 'desert' || l === 'jungle' || l === 'island') return 0;
  const { lat, lon, terrain, weather } = f, up = heightOf(terrain), climate = f.tried('climate');
  let w: number;
  if (lat >= 58) w = 1;
  else if (lon >= 22) w = 0.55 + 0.45 * smooth(44, 55, lat);
  else if (lon >= 6) w = 0.3 + 0.4 * smooth(45, 54, lat);
  else w = 0.12 * smooth(48, 53, lat);
  if (lat >= 49.4 && lat <= 51 && lon >= 4.6 && lon <= 7.6) w = Math.max(w, 0.78);
  w += up;
  if (l === 'med') w = terrain === 'mountain' ? 0.6 : terrain === 'hills' ? 0.3 : 0;
  if (l === 'drysteppe') w *= 0.75;
  if (l === 'rice') w = smooth(30, 44, lat) + up;
  if (l === 'america') w = smooth(35, 45, lat) * (lon < -96.5 ? 0.85 : 1) + up;
  if (l === 'plain') w = (lon < 95 ? 0 : smooth(37, 47, lat)) + up;
  // (south of the equator the winter is its own, June to August; north of it, with "climate" on, by latitude and height)
  if (lat < 0) w = smooth(42, 54, -lat) + up;
  else if (climate && l !== 'rice' && l !== 'america' && l !== 'plain') w = winterOf(f, l);
  const m = lat < 0 ? ((f.month + 5) % 12) + 1 : f.month;
  const byMonth = m === 12 || m === 1 || m === 2 ? 1 : m === 11 || m === 3 ? (w > 0.85 ? 0.9 : 0.5) : m === 10 || m === 4 ? (w > 0.95 ? 0.4 : 0) : 0;
  let cold = w * byMonth;
  if (climate) {
    if (weather === 'mud') return 0;
    if (weather === 'snow' && (l !== 'med' || w >= 0.12)) cold = Math.max(cold, 0.4);
    if (weather === 'rain' && cold >= 0.35 && w <= 0.85) return 0;
  }
  if (cold < 0.35) return 0;
  // (each battle's own: a fresh fall, an old crust thinned by thaw)
  const vary = 0.85 + 0.3 * unit(hash(BigInt(f.seed) ^ 0x5a0fn, BigInt(m)));
  const lying = clamp01((0.3 + 0.7 * smooth(0.35, 0.9, cold)) * vary);
  return climate && weather === 'rain' ? Math.min(lying, 0.3) : lying;
}

/**
 * The snow lying on the field of this recording's header, 0 to 1, as the 3D game draws it. `looks`: the looks the 3D game
 * has on ("-TheaterLandTrial=climate,rice,..." as it reads them, or "all"), since the winter is reckoned by them.
 */
export function snowLying(h: SnowField, looks = ''): number {
  const on = new Set(looks.toLowerCase().replace(/\s/g, '').split(','));
  const at = h.sky?.latLon, g = h.field;
  const f: Read = {
    // (where a recording names no place: LandFeed's own, 49 N on the meridian)
    lat: at?.[0] ?? 49, lon: at?.[1] ?? 0, month: monthNamed(h.date), seed: Math.max(0, h.seed) || 1, terrain: g.place.terrain || 'plains',
    weather: h.weather ?? '', look: g.look ?? '', snow: g.snow ?? -1, steppe: (g.steppe?.fields?.xs?.length ?? 0) > 1 && (g.steppe?.fields?.ys?.length ?? 0) > 1, ground: g.ground, grounds: g.grounds,
    tried: (word) => on.has('all') || on.has(word),
  };
  return snowOf(f, lookOf(f));
}
