// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

// tc.Speed.PiecesTogether (25 December 2026): a war's pieces are built in one frame as it is laid on the table, and each model
// file the first of them asked for was read there and then. ACampaignMapActor::ReadPieces has them read on other threads
// from the moment the laying begins. No Unreal here: what it rests on is held in the sources.
const root = 'unreal/TheaterCommand/Source/TheaterCommand/Campaign/';
const read = (f: string) => readFileSync(root + f, 'utf8');
const map = read('CampaignMapActor.cpp');
const mode = read('CampaignGameMode.cpp');
const minis = read('CampaignMiniatures.cpp');
const soldiers = read('CampaignSoldiers.cpp');
const ships = read('CampaignShips.cpp');

/** A function's body, from its head to the brace that closes it at the start of a line. */
const body = (text: string, head: string) => {
  const at = text.indexOf(head);
  expect(at, head).toBeGreaterThanOrEqual(0);
  return text.slice(at, text.indexOf('\n}\n', at));
};
const pieces = body(map, 'void ACampaignMapActor::ReadPieces(');

describe("tc.Speed.PiecesTogether: a war's model files read at once as it is laid", () => {
  it('is off as it comes, and at 0 reads nothing', () => {
    expect(map).toMatch(/CVarPiecesTogether\(\s*TEXT\("tc\.Speed\.PiecesTogether"\), 0,/);
    expect(pieces.slice(0, 260)).toMatch(/\{\s*if \(CVarPiecesTogether\.GetValueOnGameThread\(\) == 0 [^)]*\)\s*\{\s*return;/);
  });

  it('is asked once, before the first step of the laying', () => {
    const lay = body(mode, 'void ACampaignGameMode::LayOutWar()');
    expect(mode.split('ReadPieces(').length).toBe(2);
    const at = lay.indexOf('Table->ReadPieces(Session->GetView());');
    expect(at).toBeGreaterThan(lay.indexOf('!Session->IsRunning()'));
    expect(at).toBeLessThan(lay.indexOf('LaySteps.Emplace('));
  });

  it('names them by the year and the designs the pieces are then built by, and puts both back', () => {
    const show = body(map, 'void ACampaignMapActor::ShowArmies(');
    const year = '1939 + (FMath::Max(View.Turn, 1) + 7) / 12';
    expect(show).toContain(`FMiniatureMesh::Year = ${year};`);
    expect(show).toContain('FMiniatureMesh::DesignYears = View.DesignYears;');
    expect(pieces).toContain(`TGuardValue<int32> YearShown(FMiniatureMesh::Year, ${year});`);
    expect(pieces).toContain('DesignsShown(FMiniatureMesh::DesignYears, View.DesignYears);');
  });

  it("knows every name an army's base asks for", () => {
    const force = body(minis, 'void FMiniatureMesh::Force(');
    const asked = [...new Set([...force.matchAll(/\b(\w+Of)\(Tag\)/g)].map((m) => m[1]))].sort();
    expect(asked).toEqual(['HeavyTankOf', 'MainCarrierOf', 'MainGunOf']); // (and MainTank, which asks MainTankOf)
    for (const name of [...asked, 'MainTankOf']) expect(pieces).toContain(`FMiniatureMesh::${name}(Unit.Nation)`);
    // the three figures: a rider, a pioneer, a rifleman
    expect(force).toMatch(/\bRider\(Tag/);
    expect(force).toMatch(/\bPioneer\(Tag/);
    expect(force).toMatch(/\bSoldier\(Tag/);
    for (const pose of [0, 1, 2]) expect(pieces).toContain(`FigureFile(Unit.Nation, ${pose})`);
    // and every kind of corps the base tells apart is told apart here
    for (const kind of ['arm', 'heavy', 'art', 'mot', 'cav', 'eng']) {
      expect(force).toContain(`Kind == TEXT("${kind}")`);
      expect(pieces).toContain(`Kind == TEXT("${kind}")`);
    }
  });

  it('names a figure as the figure is built', () => {
    expect(soldiers).toContain('Sculpted(FigureNamed(Pose, K.Helmet), Tag,');
    expect(body(soldiers, 'FString FMiniatureMesh::FigureFile(')).toContain('FigureNamed(Pose, SoldierParts::KitFor(Tag).Helmet)');
    const named = body(soldiers, 'static FString FigureNamed(');
    const helmets = named.slice(named.indexOf('Helmets[]')).match(/TEXT\("(\w+)"\)/g)!.map((t) => t.slice(6, -2));
    const list = soldiers.slice(soldiers.indexOf('enum class EHelmet'));
    const kinds = [...list.slice(list.indexOf('{') + 1, list.indexOf('};')).replace(/\/\/.*|\/\*[\s\S]*?\*\//g, '').matchAll(/\b([A-Z]\w+)\b/g)].map((m) => m[1]);
    expect(helmets).toHaveLength(12);
    expect(kinds.map((k) => k.toLowerCase())).toEqual(helmets.map((h) => h.toLowerCase()));
  });

  it("asks for a fleet's aircraft where her ships carry the navy's own fighter, and an air fleet's as its piece does", () => {
    expect(ships.match(/MainFighterOf\(/g)!.length).toBe(2); // (a big ship's catapult, a carrier's deck)
    expect(pieces).toContain('!Fleet.bReport && Fleet.Battleships + Fleet.Carriers + Fleet.Cruisers > 0');
    expect(map).toMatch(/!Nation \|\| !Data\.Regions\.IsValidIndex\(Wing\.Base\) \|\| WithAirfield\.Contains\(Wing\.Base\)/);
    expect(pieces).toContain('if (WithAirfield.Contains(Wing.Base))');
  });

  it('is read by the same reader, and each is waited for where it is asked, never read twice', () => {
    const together = body(minis, 'int32 FMiniatureMesh::ReadTogether(');
    expect(together).toContain('ReadOnThreads(Jobs, bTorpedo, true);');
    expect(body(minis, 'void ReadOnThreads(')).toContain('ReadModelFile(Jobs[K]->Job.Name, bOld, bTorpedo, Flat, Jobs[K]->Job, bWantNear);');
    const sculpted = body(minis, 'bool FMiniatureMesh::Sculpted(');
    expect(sculpted.indexOf('AdoptTogether(Name, bTorpedoLoad)')).toBeLessThan(sculpted.indexOf('ReadModelFile('));
    expect(body(minis, 'void FMiniatureMesh::PumpWarm(')).toContain('!Together.Contains(TogetherKey(Name, false))');
  });
});
