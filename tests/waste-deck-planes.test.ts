// tc.Speed.DeckPlanes (26 December 2026): the aircraft on the decks of the campaign map's ships in the form of the map's own
// formations, 0 as it comes. The game's own models are built and drawn both ways by Tools/deck_planes/run.sh, where the tree has the
// stand-ins of Tools/true_armies; here it is held to where the switch reaches and where it must not.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { execFileSync } from 'node:child_process';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync, readdirSync } from 'node:fs';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = join('unreal', 'TheaterCommand');
const source = join(root, 'Source', 'TheaterCommand');
const read = (name: string): string => readFileSync(join(source, name), 'utf8');

describe('tc.Speed.DeckPlanes', () => {
  it('is off as it comes', () => {
    expect(read('Campaign/CampaignMiniatures.cpp')).toMatch(/TEXT\("tc\.Speed\.DeckPlanes"\), 0,/);
    expect(read('Campaign/CampaignMiniatures.cpp')).toContain('bool FMiniatureMesh::bDecksPlain = false;');
  });

  it('is asked only where the map builds a fleet or a ship that is lost: never for a card, a parade or a battle', () => {
    const asks: string[] = [];
    for (const folder of ['Campaign', 'Battle', 'Effects', '.']) {
      for (const file of readdirSync(join(source, folder))) {
        if (!file.endsWith('.cpp')) continue;
        const text: string = readFileSync(join(source, folder, file), 'utf8');
        for (const line of text.split('\n')) {
          if (/TGuardValue<bool>.*bDecksPlain|bDecksPlain = true/.test(line)) asks.push(file);
        }
      }
    }
    expect(asks.sort()).toEqual(['CampaignMapActor.cpp', 'CampaignMiniatures.cpp']);
    const miniatures = read('Campaign/CampaignMiniatures.cpp');
    const fleet = miniatures.slice(miniatures.indexOf('void FMiniatureMesh::Fleet('));
    expect(fleet.slice(0, fleet.indexOf('\n}\n'))).toContain('TGuardValue<bool> Decks(bDecksPlain, DecksWanted());');
    const map = read('Campaign/CampaignMapActor.cpp');
    const lost = map.slice(map.indexOf('void ACampaignMapActor::AddSinking('));
    expect(lost.slice(0, lost.indexOf('\n}\n'))).toContain('Decks(FMiniatureMesh::bDecksPlain, FMiniatureMesh::DecksWanted());');
  });

  it('keeps the two forms of a ship apart, and turns every aircraft on a deck', () => {
    const vehicles = read('Campaign/CampaignVehicles.cpp');
    const vehicle = vehicles.slice(vehicles.indexOf('bool FMiniatureMesh::Vehicle('));
    const key = vehicle.indexOf('BuiltKey += TEXT("|decks");');
    expect(key).toBeGreaterThan(0);
    expect(key).toBeLessThan(vehicle.indexOf('Built.Find(BuiltKey)'));
    const ships = read('Campaign/CampaignShips.cpp').split('\n').filter((line) => line.includes('M.Vehicle('));
    expect(ships.length).toBe(2);
    for (const line of ships) expect(line).toContain('!FMiniatureMesh::bDecksPlain);');
  });

  it('is the same ship, and nobody can tell, by the game\'s own models', () => {
    if (!existsSync(join(root, 'Tools', 'true_armies', 'build.sh'))) return; // (the stand-ins came with the armies in the field)
    const said = execFileSync('bash', [join(root, 'Tools', 'deck_planes', 'run.sh')], { encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'], maxBuffer: 1 << 26 });
    expect(said).toMatch(/\d+ checks, 0 faults/);
  }, 600000);
});
