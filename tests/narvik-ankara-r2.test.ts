// Brian, 15 December 2026 14:04Z: "go", to two questions of 9 December (release 2): may Britain buy Swedish ore through
// Narvik while Norway is neutral, and should Turkey's capital be Ankara. Both yes.
// - The ore (bargains.ts oreByRail): by rail from the mine to Narvik and by sea from there, for every buyer but
//   Germany (whose ore keeps its own way, navy.json 'ore'), while the port's holder is at war with neither side.
// - Ankara (data/campaign/regions.mjs, and the generated map as the map build writes it): Turkey's capital.
import { describe, expect, it } from 'vitest';
import { bargainLanes, bargainsView, biddersOf, chooseBuyer, heldOf, oreByRail, rowById, shippedFromNarvik, startBargains } from '../src/campaign/bargains';
import { atWar, createGame } from '../src/campaign/game';
import { NAVY } from '../src/campaign/navy';
import { startOpen } from '../src/campaign/staff';
import { tradeRoute } from '../src/campaign/trade';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import { bargainsLookOf } from '../unreal/TheaterCommand/Rules/bargains-look';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';

function playing(nat: string | null, seed = 1): Game {
  const g = startOpen(createGame(seed, nat));
  if (nat) {
    let guard = 0;
    while (!humanUp(g) && guard++ < 200) stepAI(g);
    beginHuman(g);
  }
  return g;
}
const war = (g: Game, a: string, b: string): void => { if (!atWar(g, a, b)) { g.nations[a].atWar.push(b); g.nations[b].atWar.push(a); } };

describe('Swedish ore by Narvik', () => {
  it('Britain has no sea way of its own to Sweden, and takes the ore by rail to Narvik and by sea from there', () => {
    const g = playing('SWE');
    startBargains(g);
    const row = rowById(g, 'swe-ore')!;
    expect(tradeRoute(g, 'SWE', 'UK').way).toBe('none');
    const way = oreByRail(g, row, 'UK')!;
    expect(way.way).toBe('sea');
    const port = g.byName[NAVY.ore.winterPort];
    expect(port.ctrl).toBe('NOR');
    expect(port.seas).toContain(way.seas[0]);
    expect(shippedFromNarvik(g, row, way.seas)).toBe(true);
    expect(biddersOf(g, row)).toContain('UK');
  });

  it('is shut once the port is held by an enemy of the buyer', () => {
    const g = playing('SWE');
    startBargains(g);
    const row = rowById(g, 'swe-ore')!;
    const port = g.byName[NAVY.ore.winterPort];
    port.ctrl = 'GER';
    war(g, 'GER', 'UK');
    expect(oreByRail(g, row, 'UK')).toBeNull();
    expect(biddersOf(g, row)).not.toContain('UK');
  });

  it('is shut while the mine is not the seller\'s', () => {
    const g = playing('SWE');
    startBargains(g);
    const row = rowById(g, 'swe-ore')!;
    g.byName[NAVY.ore.source].ctrl = 'SOV';
    expect(oreByRail(g, row, 'UK')).toBeNull();
  });

  it('leaves Germany\'s ore to its own way, and is open to any other buyer alike', () => {
    const g = playing('SWE');
    startBargains(g);
    const row = rowById(g, 'swe-ore')!;
    expect(oreByRail(g, row, 'GER')).toBeNull();
    for (const buyer of ['UK', 'FRA', 'CAN', 'USA']) {
      const way = oreByRail(g, row, buyer);
      if (way) expect(shippedFromNarvik(g, row, way.seas)).toBe(true);
    }
    expect(oreByRail(g, row, 'CAN')?.way).toBe('sea');
    // (Other goods keep their own ways: the rail runs from the ore's mine only.)
    for (const other of bargainsView(g, null).filter((v) => v.id !== 'swe-ore')) expect(oreByRail(g, rowById(g, other.id)!, 'UK')).toBeNull();
  });

  it('a term sold to Britain ships from Narvik: the depots say so, and the map draws mine, port, seas, harbour', () => {
    const g = playing('SWE');
    startBargains(g);
    const h = heldOf(g, 'swe-ore')!;
    h.round = { opened: g.turn - 1, bids: { GER: 3, UK: 2 } };
    expect(chooseBuyer(g, 'SWE', 'swe-ore', 'UK')).toBeNull();
    expect(heldOf(g, 'swe-ore')!.buyer).toBe('UK');
    expect(heldOf(g, 'swe-ore')!.way).toBe('sea');
    const lane = bargainLanes(g, 'UK').find((l) => l.name === rowById(g, 'swe-ore')!.name)!;
    expect(lane.state).toBe('open');
    expect(lane.why).toBe('Carried by rail to Narvik and shipped from there.');
    const look = bargainsLookOf(g, 'SWE');
    const r = look.on ? look.rows.find((x) => x.id === 'swe-ore')! : null;
    const mine = g.byName[NAVY.ore.source], port = g.byName[NAVY.ore.winterPort];
    const near = (a: number, b: number) => Math.abs(a - b) <= 0.1;
    expect(r && r.path.length >= 8).toBe(true);
    expect(near(r!.path[0], mine.x) && near(r!.path[1], mine.y) && near(r!.path[2], port.x) && near(r!.path[3], port.y)).toBe(true);
  });
});

describe('Turkey\'s capital is Ankara', () => {
  it('in the rules and in the map the 3D game reads', () => {
    const g = createGame(1, null);
    const ankara = g.byName['Ankara'], istanbul = g.byName['Istanbul'];
    expect(g.nations.TUR.capital).toBe(ankara.id);
    expect(ankara.cap).toBeTruthy();
    expect(istanbul.cap).toBeFalsy();
    const map = JSON.parse(readFileSync(new URL('../src/generated/campaign-map.json', import.meta.url), 'utf8')) as { regions: { name: string; flags: Record<string, unknown> }[] };
    expect(map.regions.find((r) => r.name === 'Ankara')!.flags.cap).toBe(1);
    expect(map.regions.find((r) => r.name === 'Istanbul')!.flags.cap).toBeUndefined();
    // (Istanbul keeps the straits, its army and its worth; only the seat of government moved.)
    expect(istanbul.vp).toBe(3);
  });
});

// Mac pictures, 16 December 2026: a Swedish war read in from a save showed no ore card at Stockholm and no lane from
// Narvik. A war begun or read in is laid out by the game mode's own steps (LayOutWar), not by the month's picture
// (ShowWarRest), and those steps had never been told of the bargains.
describe('the 3D game: a war read in from a save shows what a month\'s picture shows', () => {
  const src = (p: string): string => (readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/Campaign/${p}`, import.meta.url), 'utf8') as string);
  /** The body of a function, from its first line to the brace that closes it at the margin (or at this indent). */
  const body = (text: string, head: string, indent = ''): string => {
    const at = text.indexOf(head);
    expect(at, head).toBeGreaterThan(-1);
    return text.slice(at, text.indexOf(`\n${indent}}`, at));
  };
  const table = src('CampaignPlayerController.cpp');
  it('the trade book is read as the war is entered, the war before forgotten first', () => {
    expect(body(table, 'void ACampaignPlayerController::EnterCampaign()')).toContain('BargainLayer::EnterWar(this);');
    const enter = body(src('BargainLayer.cpp'), 'void EnterWar(ACampaignPlayerController* Player)', '\t');
    expect(enter.indexOf('Impl::Clear(S);')).toBeGreaterThan(-1);
    expect(enter.indexOf('ShowOnMap(Player);')).toBeGreaterThan(enter.indexOf('S.Open = Bargains::FOpenCard();'));
  });
  it('and every other piece of the month\'s picture has its place in the laying out', () => {
    // (since tc.Speed.RestSpread ShowWarRest lays its parts one after another, and the parts are ShowRestPart's)
    expect(body(table, 'void ACampaignPlayerController::ShowWarRest(const FCampaignView& View)')).toContain('ShowRestPart(View, Part);');
    const month = body(table, 'void ACampaignPlayerController::ShowRestPart(const FCampaignView& View, int32 Part)');
    const laid = body(src('CampaignGameMode.cpp'), 'void ACampaignGameMode::LayOutWar()');
    const pieces = [...new Set([...month.matchAll(/Map->((?:Show|Set)\w+)\(/g)].map((m) => m[1]))];
    expect(pieces.length).toBeGreaterThan(15);
    // (ShowSides: the sides view, drawn only while it is up; LayOutWar warms it as WarmSides)
    expect(pieces.filter((p) => p !== 'ShowSides' && !laid.includes(`Table->${p}(`))).toEqual([]);
  });
});
