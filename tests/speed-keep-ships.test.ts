// tc.Speed.KeepShips (the 3D game's campaign map, the fleets' pieces).
//
// A fleet's piece shows three ships at the most, whatever its numbers, and they are nearly all of what it costs to make.
// With the switch on a fleet made again keeps the ships that stand there where they are the ones it asks for, and its
// wake lies in a mesh of its own. That every fleet is the same to the point either way is proved by
// unreal/TheaterCommand/Tools/pieces_spread/run.sh (the game's own code on stand-ins for the engine). Held here: off as it
// comes, and nothing that decides how a ship looks may be left out of what the ships are kept by.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand/Campaign';
const at = (file: string): string => readFileSync(`${root}/${file}`, 'utf8');
/** One function's text: from its heading to the next line that closes a function. */
const body = (text: string, heading: string): string => {
  const from = text.indexOf(heading);
  expect(from).toBeGreaterThan(0);
  return text.slice(from, text.indexOf('\n}\n', from));
};

describe('a fleet made again keeps the ships that stand there', () => {
  it('the switch is off as it comes and written up', () => {
    const speed = at('TheaterSpeed.cpp');
    expect(speed).toMatch(/TEXT\("tc\.Speed\.KeepShips"\), 0,/);
    expect(speed).toMatch(/bool KeepShips\(\)\s*\{\s*return CVarKeepShips\.GetValueOnGameThread\(\) != 0;\s*\}/);
    expect(at('TheaterSpeed.h')).toMatch(/tc\.Speed\.KeepShips\s+0 \(default, until the Mac has timed it/);
  });

  it('only a fleet whose ships are shown keeps any, and only with the switch on', () => {
    const asked = body(at('ArmyPiece.cpp'), 'FString AArmyPiece::ShipsAsked(');
    expect(asked).toMatch(/if \(!TheaterSpeed::KeepShips\(\) \|\| What != 1 \|\| Fleet\.bReport \|\| bGlimpsed\)\s*\{\s*return FString\(\);/);
    for (const decides of ['FMiniatureMesh::FleetLook(', 'Map->UnitScale', 'ShipRideWanted()', 'TheaterSpeed::PieceStill()']) {
      expect(asked).toContain(decides);
    }
    expect(body(at('ArmyPiece.cpp'), 'void AArmyPiece::Rebuild(')).toContain('const bool bShipsStand = bWakeApart && Body && ShipsWanted == ShipsOf;');
  });

  it('what the ships are kept by names the ships as they are chosen, and all that a ship is painted by', () => {
    const models = at('CampaignMiniatures.cpp');
    const look = body(models, 'FString FMiniatureMesh::FleetLook(');
    const fleet = body(models, 'void FMiniatureMesh::Fleet(');
    // (one choice of ships for both)
    const chosen = 'FleetShown(Battleships, Carriers, Cruisers, Destroyers, Submarines)';
    expect(look).toContain(chosen);
    expect(fleet).toContain(chosen);
    // (what a model that came as a file is kept by: a ship's part of the key in Sculpted)
    const sculpted = body(models, 'bool FMiniatureMesh::Sculpted(');
    const key = sculpted.slice(sculpted.indexOf('const FString Key ='), sculpted.indexOf('FMiniatureMesh* Model = Painted.Find(Key);'));
    for (const kept of ['UnitTable::CloseMarks()', 'UnitTable::OneLook()', 'ShipPaintCore::KeyOf(ShipPaint)']) {
      expect(key).toContain(kept);
      expect(look).toContain(kept);
    }
    for (const kept of ['UnitTable::MarkEra(Tag)', 'bOldPieces', 'bCodeBuilt', 'bTorpedoLoad']) {
      expect(look).toContain(kept);
    }
    // (a navy's greys over the sea battles' own ship, "coat", are worked out from her country alone, whom the look names, and are worn only
    // where those ships are shown, which it names too: tc.Map.TrueShips)
    expect(look).toContain('*Tag,');
    expect(look).toContain('+ TrueShipsSay(Battleships, Carriers, Cruisers, Destroyers, Submarines, Tag)');
    // (every part of that key is a ship's, looked at above, or no ship's: a new one must be looked at here)
    const parts = [...key.matchAll(/TEXT\("\|(\w+)/g)].map((m) => m[1]).sort();
    expect(parts).toEqual(['close', 'coat', 'fit', 'grit', 'one', 'own', 'scheme', 'shade', 'triangle', 'underonly', 'wash']);
  });

  it('a wake beside the ships throws no shadow and is bent, shown and thrown away as before', () => {
    const rebuild = body(at('ArmyPiece.cpp'), 'void AArmyPiece::Rebuild(');
    expect(rebuild).toMatch(/Foam->SetCastShadow\(false\);[^\n]*\s*Foam->RegisterComponent\(\);\s*WakeBody = Foam;/);
    expect(rebuild).toMatch(/if \(bWakeStands\)\s*\{\s*StraightenWake\(\);/);
    // (a model made after her tick, on her way, has her wake laid as that tick laid the old one)
    expect(body(at('ArmyPiece.cpp'), 'void AArmyPiece::MakeOwed(')).toMatch(/if \(Progress >= 0\.0\)\s*\{\s*BendWake\(Ran, Bows, Progress\);/);
  });
});
