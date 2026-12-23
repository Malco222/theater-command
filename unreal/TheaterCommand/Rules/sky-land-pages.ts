// (Release 2; Brian, 22 December 2026 02:54Z, "go" to two ideas) The two rooms and the orders of:
//   THE WEATHER, for weather stations (src/campaign/wxstations.ts) over the monthly weather (weather.ts, his own ask of
//   16 November 2026: "if the weather is bad then you cant do bombing raids and airplanes are grounded");
//   THE OCCUPIED LAND, for squeezing the land he occupies (src/campaign/squeeze.ts).
// campaign-bridge.ts lists the rooms, hands the orders on and names the switches; what they say is all here.

import { placeName } from '../../../src/campaign/game';
import { BUDGET } from '../../../src/campaign/economy';
import { seaWhat } from '../../../src/campaign/sea-words';
import type { Game, Region } from '../../../src/campaign/types';
import { groundedReport, setWeather, skyOf, weatherOn, zoneName, zoneOfRegion, zonesOf, type Sky } from '../../../src/campaign/weather';
import {
  WXS, closeStation, comesFrom, forecastOf, forecastTold, forecastWord, heardStations, orderStation, raidStation, reports, setStations, stationRaidOdds, stationSites, stationWhere, stationsFor, stationsOf,
  stationsOn, stationsSet, whyNoStation, whyNoStationRaid, wxBill, zoneOfStation, type StationKind,
} from '../../../src/campaign/wxstations';
import {
  SQUEEZE, angerOf, easeLand, occupiedLand, occupiedRow, occupies, setSqueeze, squeezeAll, squeezeLand, squeezeOn, squeezed, whyNotSqueeze, type OccupiedRow,
} from '../../../src/campaign/squeeze';

interface PageButton { label: string; act: string; ok: boolean; tip: string }
interface PageRow { nat: string; title: string; lines: string[]; buttons: PageButton[]; meter?: number; tones?: string[] }
export interface RoomPage { id: string; title: string; headline: string; note: string; top: PageButton[]; sections: { heading: string; text: string; rows: PageRow[] }[] }

const money = (pp: number): string => Math.round(pp * BUDGET.scale).toLocaleString('en-US');
const NOT_UP = 'It is not your month.';
const cap = (t: string): string => t.charAt(0).toUpperCase() + t.slice(1);
const listed = (names: string[]): string => (names.length > 1 ? `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}` : names[0] ?? '');
const see = (reg: number): PageButton => ({ label: 'SHOW ON THE MAP', act: `goto:region:${reg}`, ok: true, tip: 'Looks at the place on the map.' });

// ---- The sky on the map ----------------------------------------------------------------------------------------

/** This month's sky for the map's own sky layer (ACampaignMapActor::ShowSky): every zone, its sky (0 clear, 1 cloud, 2 closed) and its provinces. None with the weather off. */
export function skyZones(s: Game): { name: string; sky: number; regions: number[] }[] {
  if (!weatherOn(s)) return [];
  const by = new Map<number, number[]>();
  for (const r of s.regions) { const z = zoneOfRegion(s, r.id); if (z >= 0) (by.get(z) ?? by.set(z, []).get(z)!).push(r.id); }
  return [...by].sort((a, b) => a[0] - b[0]).map(([z, regions]) => ({ name: cap(zoneName(z)), sky: ['clear', 'cloud', 'closed'].indexOf(skyOf(s, z)), regions }));
}

/** The date plate's line where the sky is closed over ground he flies or fights over, or null (always with the weather off). */
export function closedLine(s: Game): string | null {
  if (!s.human || !weatherOn(s)) return null;
  const shut = [...zonesOf(s, s.human)].filter((z) => skyOf(s, z) === 'closed').sort((a, b) => a - b).map(zoneName);
  return shut.length ? `Closed sky: nothing flies over ${listed(shut)} this month.` : null;
}

// ---- THE WEATHER --------------------------------------------------------------------------------------------------

const SKY_WORD: Record<Sky, string> = { clear: 'CLEAR', cloud: 'CLOUD', closed: 'CLOSED SKY' };
const SKY_MEANS: Record<Sky, string> = {
  clear: 'Everything flies.',
  cloud: 'Bombers miss more, and aircraft count for less over a battle.',
  closed: 'Nothing flies there this month, for either side.',
};

export function weatherRoom(s: Game): boolean { return !!s.human && !!s.nations[s.human]?.alive && weatherOn(s); }

/** THE WEATHER: the sky where he flies and fights, what his stations tell him, where one would help, and the enemy's he has heard. */
export function weatherPage(s: Game, up: boolean): RoomPage | null {
  const nat = s.human;
  if (!nat || !weatherRoom(s)) return null;
  const on = stationsOn(s);
  const zones = [...zonesOf(s, nat)].sort((a, b) => (skyOf(s, b) === 'closed' ? 1 : 0) - (skyOf(s, a) === 'closed' ? 1 : 0) || a - b);
  const sections: RoomPage['sections'] = [];
  const kept = groundedReport(s, nat);
  sections.push({
    heading: 'THE SKY THIS MONTH', text: [kept ?? '', zones.length ? 'Where your aircraft fly and your armies fight.' : 'You have no aircraft and no front to watch the sky over.'].filter(Boolean).join(' '),
    rows: zones.map((z): PageRow => {
      const sky = skyOf(s, z), q = on ? forecastOf(s, nat, z) : 0;
      const lines = [SKY_MEANS[sky], forecastTold(s, nat, z)], tones = [sky === 'closed' ? 'red' : sky === 'cloud' ? 'amber' : 'green', ''];
      if (on) {
        const n = stationsFor(s, nat, z).length;
        lines.push(q >= 1 ? 'Forecast: GOOD. Your raids, landings and attacks here pick the best days.' : q > 0 ? `Forecast: FAIR, from ${n === 1 ? 'one station' : `${n} stations`}. One more makes it good.`
          : comesFrom(z).length ? `Forecast: A GUESS. Its weather comes from ${listed(comesFrom(z).map(zoneName))}, and nobody of yours watches there.` : 'Forecast: A GUESS.');
        tones.push(q >= 1 ? 'green' : q > 0 ? '' : 'muted');
      }
      return { nat: '', title: `${zoneName(z).toUpperCase()}  \u00B7  ${SKY_WORD[sky]}`, lines, tones, buttons: [], ...(on ? { meter: q } : {}) };
    }),
  });
  if (on) {
    const mine = stationsOf(s, nat);
    sections.push({
      heading: 'YOUR WEATHER STATIONS',
      text: mine.length ? `${mine.length} of ${WXS.most}, for ${money(wxBill(s, nat))} a month.` : 'None yet. Weather travels, mostly from west to east: a post on a far coast or a ship at sea sees today what comes to your front next.',
      rows: mine.map((x): PageRow => {
        const feeds = zones.filter((z) => comesFrom(z).includes(zoneOfStation(s, x)));
        return {
          nat, title: `${x.kind === 'ship' ? 'WEATHER SHIP' : 'WEATHER POST'}  \u00B7  ${(x.kind === 'ship' ? s.seas[x.at].name : placeName(s.regions[x.at].name)).toUpperCase()}`,
          lines: [
            reports(s, x) ? (feeds.length ? `Tells you what is coming to ${listed(feeds.map(zoneName))}.` : 'Reports every month, but you neither fly nor fight where its weather goes now.') : 'Setting up: it reports from next month or the one after.',
            x.since + WXS.heard <= s.turn && s.nations[nat].atWar.length ? 'The enemy has heard its radio and knows where it is.' : '',
          ].filter(Boolean),
          buttons: [{ label: 'PACK IT UP', act: `wx:close:${x.kind}:${x.at}`, ok: up, tip: up ? 'Its men come home, and it costs you nothing more.' : NOT_UP }, ...(x.kind === 'post' ? [see(x.at)] : [])],
        };
      }),
    });
    const sites = stationSites(s, nat, 1).slice(0, 5);
    if (sites.length && mine.length < WXS.most) {
      sections.push({
        heading: 'WHERE ONE WOULD HELP YOU MOST', text: `A post costs ${money(WXS.post.cost)} and reports after ${WXS.post.months} months. A ship costs ${money(WXS.ship.cost)}, reports next month, and can be sunk.`,
        rows: sites.map((x): PageRow => {
          const why = !up ? NOT_UP : whyNoStation(s, nat, x.kind, x.at);
          const place = x.kind === 'ship' ? s.seas[x.at].name : placeName(s.regions[x.at].name);
          return {
            nat, title: `${x.kind === 'ship' ? 'A SHIP' : 'A POST'}  \u00B7  ${place.toUpperCase()}`,
            lines: [`Would better your forecast for ${listed(x.helps.map(zoneName))}.`, ...(x.risk ? [x.kind === 'ship' ? 'Enemy warships are in that sea.' : 'Enemy ground lies next door.'] : [])],
            tones: ['', 'amber'],
            buttons: [{ label: x.kind === 'ship' ? 'SEND A WEATHER SHIP' : 'SET UP A WEATHER POST', act: `wx:build:${x.kind}:${x.at}`, ok: why === null, tip: why ?? `${money(WXS[x.kind].cost)} now and ${money(WXS[x.kind].keep)} a month.` }, ...(x.kind === 'post' ? [see(x.at)] : [])],
          };
        }),
      });
    }
    const heard = heardStations(s, nat);
    if (heard.length) {
      sections.push({
        heading: 'ENEMY STATIONS YOU HAVE HEARD', text: `Your listeners have found them by their radio. A raiding party goes in by sea, one a month, for ${money(WXS.raid.cost)}. With the station gone, the enemy is back to guessing.`,
        rows: heard.slice(0, 6).map((x): PageRow => {
          const why = !up ? NOT_UP : whyNoStationRaid(s, nat, x);
          const odds = Math.round(stationRaidOdds(s, nat, x) * 100);
          return {
            nat: x.nat, title: `${s.nations[x.nat].adj.toUpperCase()} WEATHER ${x.kind === 'ship' ? 'SHIP' : 'POST'}  \u00B7  ${(x.kind === 'ship' ? s.seas[x.at].name : placeName(s.regions[x.at].name)).toUpperCase()}`,
            lines: [`About ${odds} chances in a hundred${x.kind === 'post' ? ', fewer if troops guard it' : ''}.`],
            buttons: [{ label: 'SEND A RAIDING PARTY', act: `wx:raid:${x.kind}:${x.at}:${x.nat}`, ok: why === null, tip: why ?? `${money(WXS.raid.cost)}. You hear at once whether it got through.` }, ...(x.kind === 'post' ? [see(x.at)] : [])],
          };
        }),
      });
    }
  }
  const closed = zones.filter((z) => skyOf(s, z) === 'closed').map(zoneName), best = on ? zones.filter((z) => forecastOf(s, nat, z) >= 1).length : 0;
  return {
    id: 'weather', title: 'THE WEATHER',
    headline: closed.length ? `The sky is closed over ${listed(closed)}` : zones.some((z) => skyOf(s, z) === 'cloud') ? 'Cloud where you fly this month' : 'Clear skies where you fly this month',
    note: on ? `${best ? `Your forecast is good for ${best} of ${zones.length}. ` : ''}A good forecast lets raids, landings and attacks pick the best days. The same rules for every country.` : 'The same sky for every country.',
    top: [], sections,
  };
}

// ---- THE OCCUPIED LAND ------------------------------------------------------------------------------------------------

export function occupiedRoom(s: Game): boolean {
  return !!s.human && !!s.nations[s.human]?.alive && squeezeOn(s) && s.regions.some((r) => occupies(s, s.human!, r));
}

const TONE = (a: number): string => (a >= 70 ? 'red' : a >= SQUEEZE.from ? 'amber' : a >= 15 ? '' : 'muted');
const months = (n: number): string => (n === 1 ? 'a month' : `${n} months`);
const strikes = (p: number): string => (p >= 0.01 ? `Partisans may strike a railway or a factory: about ${Math.round(p * 100)} chances in a hundred this month.` : '');

/** What a province or a country gives, in words: '115 money, 2.1 supplies and 3 oil'. */
const tenth = (n: number): string => (Math.round(n * 10) / 10).toLocaleString('en-US');
function gives(pp: number, goods: number, oil: number): string {
  return listed([`${money(pp)} money`, ...(goods >= 0.05 ? [`${tenth(goods)} supplies`] : []), ...(oil >= 0.05 ? [`${tenth(oil)} oil`] : [])]);
}

function provinceRow(s: Game, x: OccupiedRow, up: boolean): PageRow {
  const name = placeName(s.regions[x.reg].name);
  const lines = [
    x.squeezed ? `Squeezed for ${months(x.months)}: gives ${gives(x.money, x.goods, x.oil)} a month. Eased: ${gives(x.other, x.otherGoods, x.otherOil)}.` : `Gives ${gives(x.money, x.goods, x.oil)} a month. Squeezed: ${gives(x.other, x.otherGoods, x.otherOil)}.`,
    `${x.divisions ? `${x.divisions} ${x.divisions === 1 ? 'division holds' : 'divisions hold'} it down.` : 'No troops hold it down.'}`,
    strikes(x.strike),
  ].filter(Boolean);
  return {
    nat: x.people, title: `${name.toUpperCase()}  \u00B7  ${x.word}`, lines, tones: ['', x.divisions ? 'muted' : '', TONE(x.anger)], meter: x.anger / 100,
    buttons: [
      x.squeezed ? { label: 'EASE OFF', act: `land:ease:${x.reg}`, ok: up, tip: up ? 'It gives what it did before, less for the anger. The anger dies down slowly.' : NOT_UP }
        : { label: 'TAKE MORE', act: `land:take:${x.reg}`, ok: up, tip: up ? 'More money, supplies and oil from this month, and the people grow angrier every month.' : NOT_UP },
      see(x.reg),
    ],
  };
}

/** How many provinces of one country the room lists at most. */
const LISTED = 6;

/** THE OCCUPIED LAND: what each occupied country gives and how angry its people are, with TAKE MORE and EASE OFF for all of it, a country or a province. */
export function occupiedPage(s: Game, up: boolean): RoomPage | null {
  const nat = s.human;
  if (!nat || !occupiedRoom(s)) return null;
  const all = occupiedLand(s, nat).map((r) => occupiedRow(s, r));
  const taking = all.filter((x) => x.squeezed).length, sum = all.reduce((t, x) => t + x.money, 0);
  const people = [...new Set(all.map((x) => x.people))];
  const sections = people.map((who) => {
    const rows = all.filter((x) => x.people === who), on = rows.filter((x) => x.squeezed), angry = rows.reduce((t, x) => t + x.anger, 0) / rows.length;
    // (The country as a whole first, then its provinces: up to six in full. Of a larger country the most telling: the
    // richest three, and any that is ANGRY or worse; the country's own row then says how many are left out.)
    const shown = rows.length <= LISTED ? rows : rows.filter((x, i) => i < 3 || x.anger >= SQUEEZE.from).slice(0, LISTED), out = rows.length - shown.length;
    const whole: PageRow = {
      nat: who, title: `ALL OF IT  \u00B7  ${rows.length} ${rows.length === 1 ? 'PROVINCE' : 'PROVINCES'}`,
      lines: [`Gives ${gives(rows.reduce((t, x) => t + x.money, 0), rows.reduce((t, x) => t + x.goods, 0), rows.reduce((t, x) => t + x.oil, 0))} a month in all.${on.length ? ` You are squeezing ${on.length === rows.length ? 'all of it' : `${on.length} of them`}.` : ''}`, ...(out ? [`${out} more ${out === 1 ? 'is' : 'are'} not listed here. A province's own card has the same order.`] : [])], meter: angry / 100,
      buttons: [
        { label: 'TAKE MORE FROM ALL', act: `land:take:all:${who}`, ok: up && on.length < rows.length, tip: !up ? NOT_UP : on.length < rows.length ? 'Every province of theirs you hold.' : 'You are squeezing all of it already.' },
        { label: 'EASE OFF ALL', act: `land:ease:all:${who}`, ok: up && on.length > 0, tip: !up ? NOT_UP : on.length ? 'Every province of theirs you hold.' : 'You are taking no more than usual.' },
      ],
    };
    return { heading: (s.nations[who]?.name ?? who).toUpperCase(), text: '', rows: [...(rows.length > 1 ? [whole] : []), ...shown.map((x) => provinceRow(s, x, up))] };
  });
  return {
    id: 'occupied', title: 'THE OCCUPIED LAND',
    headline: taking ? `You are squeezing ${taking} of ${all.length} occupied provinces` : `${all.length} occupied ${all.length === 1 ? 'province gives' : 'provinces give'} you ${money(sum)} a month`,
    note: 'Like a loan: more food, fuel and labour now, paid back later in anger. The bars show the anger. A few months pay. A year or two cost more than they bring.',
    top: [], sections,
  };
}

// ---- A province's own card -------------------------------------------------------------------------------------------

/** The orders on a province's own card: squeeze or ease an occupied one, a weather post on a coast that would help. */
export function landJobs(s: Game, r: Region, up: boolean): { key: string; label: string; detail: string; ok: boolean; why: string }[] {
  const nat = s.human, out: { key: string; label: string; detail: string; ok: boolean; why: string }[] = [];
  if (!nat || r.ctrl !== nat) return out;
  if (squeezeOn(s) && occupies(s, nat, r)) {
    const x = occupiedRow(s, r);
    out.push(x.squeezed
      ? { key: 'ease', label: 'Ease off this province', detail: `It gives ${money(x.money)} a month squeezed; eased, ${money(x.other)}. The people are ${x.word.toLowerCase()}, and it dies down slowly.`, ok: up, why: up ? '' : NOT_UP }
      : { key: 'squeeze', label: 'Take more from this province', detail: `It gives ${money(x.money)} a month; squeezed, ${money(x.other)}, with more supplies for the troops here. The people grow angrier every month, and partisans with them.`, ok: up, why: up ? '' : NOT_UP });
  }
  if (stationsOn(s) && r.seas.length) {
    const site = stationSites(s, nat, 99).find((x) => x.kind === 'post' && x.at === r.id);
    if (site) {
      const why = !up ? NOT_UP : whyNoStation(s, nat, 'post', r.id);
      out.push({ key: 'wxpost', label: `Set up a weather post \u00B7 ${money(WXS.post.cost)}`, detail: `From here it tells what weather is coming to ${listed(site.helps.map(zoneName))}.`, ok: why === null, why: why ?? '' });
    }
  }
  return out;
}

/** A line for the province's card where its people are angry at whoever holds it. */
export function angerLine(s: Game, r: Region): string | null {
  const a = angerOf(s, r);
  if (a < 15 || !s.human || !(r.ctrl === s.human || r.owner === s.human)) return null;
  return `The people are ${a >= 70 ? 'seething' : a >= SQUEEZE.from ? 'angry' : 'sullen'} at what ${r.ctrl === s.human ? 'you take' : 'the occupier takes'} from them.`;
}

// ---- The orders -------------------------------------------------------------------------------------------------------

/** 'land:take|ease:<reg>' or 'land:take|ease:all:<people>', and 'wx:build|close|raid:<kind>:<at>'. Null where the act is not one of these. */
export function skyLandAct(s: Game, part: string[], up: boolean): { ok: boolean; note: string } | null {
  const nat = s.human;
  if (part[0] === 'land' && (part[1] === 'take' || part[1] === 'ease')) {
    if (!nat || !up) return { ok: false, note: NOT_UP };
    const take = part[1] === 'take';
    if (part[2] === 'all') {
      const land = s.regions.filter((r) => occupies(s, nat, r) && r.owner === part[3]);
      let n = 0;
      for (const r of land) if ((take ? squeezeLand(s, nat, r.id) : easeLand(s, nat, r.id)) === null) n++;
      const where = s.nations[part[3]]?.name ?? 'that country';
      return { ok: n > 0, note: n ? (take ? `More is taken from ${n === 1 ? 'one province' : `${n} provinces`} of ${where}. The anger there will grow.` : `You ease off ${n === 1 ? 'one province' : `${n} provinces`} of ${where}.`) : 'Nothing there to change.' };
    }
    const reg = Number(part[2]), name = placeName(s.regions[reg]?.name ?? 'that province');
    const why = take ? squeezeLand(s, nat, reg) : easeLand(s, nat, reg);
    return { ok: why === null, note: why ?? (take ? `More food, fuel and labour are taken from ${name}. The anger there will grow.` : `You ease off ${name}. The anger dies down slowly.`) };
  }
  if (part[0] === 'wx' && (part[1] === 'build' || part[1] === 'close' || part[1] === 'raid')) {
    if (!nat || !up) return { ok: false, note: NOT_UP };
    const kind = part[2] as StationKind, at = Number(part[3]);
    if ((kind !== 'post' && kind !== 'ship') || !Number.isInteger(at)) return { ok: false, note: 'That cannot be done now.' };
    if (part[1] === 'raid') {
      const x = heardStations(s, nat).find((h) => h.kind === kind && h.at === at && (!part[4] || h.nat === part[4]));
      const why = whyNoStationRaid(s, nat, x);
      if (why || !x) return { ok: false, note: why ?? 'No station is heard there.' };
      const won = raidStation(s, nat, x);
      return { ok: true, note: won ? 'Your raiding party destroys the station. Its reports have stopped.' : 'Your raiding party does not get through. The station still reports.' };
    }
    const why = part[1] === 'build' ? orderStation(s, nat, kind, at) : closeStation(s, nat, kind, at);
    const place = kind === 'ship' ? seaWhat(s.seas[at]?.name ?? '') : placeName(s.regions[at]?.name ?? '');
    return { ok: why === null, note: why ?? (part[1] === 'close' ? 'The station is packed up.' : kind === 'ship' ? `A weather ship sails for ${place}. It reports from next month.` : `A weather post goes up at ${place}. It reports in ${WXS.post.months} months.`) };
  }
  return null;
}

// ---- The switches ------------------------------------------------------------------------------------------------------

/** The three Options rows: 'weatherrule', 'wxstationsrule', 'squeezerule'. Null for any other id. */
export function skyLandRule(s: Game, id: string, on: boolean): { ok: boolean; note: string } | null {
  if (id === 'weatherrule') {
    if (s.flags.open !== 1) return { ok: false, note: 'The weather belongs to the grand campaign.' };
    setWeather(s, on);
    return { ok: weatherOn(s) === on, note: weatherOn(s) ? 'The weather is on: every month each part of the world has a clear sky, cloud or a closed sky. Under cloud bombers miss more; under a closed sky nothing flies, for anybody.' : 'The weather is off: every sky is clear.' };
  }
  if (id === 'wxstationsrule') {
    const ok = setStations(s, on);
    return { ok, note: stationsSet(s) ? `Weather stations are on: posts and weather ships tell you what weather is coming.${weatherOn(s) ? '' : ' They work only with the weather on.'}` : 'Weather stations are off: every forecast is a guess.' };
  }
  if (id === 'squeezerule') {
    const ok = setSqueeze(s, on);
    return { ok, note: squeezeOn(s) ? 'Squeezing the occupied land is on: more from the land you occupy, against its people\'s anger.' : 'Squeezing the occupied land is off: occupied land gives what it always did, and no anger is kept.' };
  }
  return null;
}
export { squeezeOn, stationsSet, weatherOn, squeezeAll, squeezed, whyNotSqueeze };
