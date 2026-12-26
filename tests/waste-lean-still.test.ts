// tc.Speed.LeanStill (the 3D game's campaign map; waste, 25 December 2026). Unreal's procedural mesh keeps an editing
// copy of every point for life, 152 bytes a point, shown or not, and the map lays the woods and towns of the whole
// country while it shows only those round the eye. With the switch on, the map's four largest kinds of still model
// (UTheaterStillMesh) give that copy back at the end of the frame they are laid in and keep their points in the chip's
// own form instead (56 bytes), on the chip only while they are shown.
//
// That is right only while nothing reads those kinds' editing copy back. Whether the picture, the bounds and the chip's
// memory are the same with the switch off and on is tried elsewhere, on stand-ins of the engine
// (unreal/TheaterCommand/Tools/lean_still/run.sh). Here stands what that trial rests on: which kinds are lean, how they
// are made and laid, and who in the campaign's sources reads an editing copy at all. A new reader fails this test on
// purpose: look at whether it can be handed a lean kind (then ask UTheaterStillMesh::PointsOf, CornersOf or OwedOf, which
// answer the same with the switch off and on), and only then add it to the list below.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const root = `${game}/Source/TheaterCommand`;
const at = (file: string): string => readFileSync(`${root}/${file}`, 'utf8');
const campaign = (): string[] =>
  readdirSync(`${root}/Campaign`)
    .filter((f: string) => /\.(cpp|h|inl)$/.test(f))
    .map((f: string) => `Campaign/${f}`);

const lean = ['LandTile', 'TownSquare', 'TownSquareFar', 'TreeSquare'];
// (with the switch at 2, since 26 December: what the armies, air groups and fleets are made of, and the aircraft on the
// airfields. Hull, the troops and the walkers come with the ships that ride the swell and the armies in the field.)
const pieces = ['Body', 'Hull', 'Troops', 'TroopsFine', 'TroopGround', 'TroopRing', 'Walker', 'Camp', 'Flock', 'FarEarth', 'Mast', 'Cloth', 'ParkedPlanes'];

describe('the map\'s largest still models can give Unreal\'s editing copy back', () => {
  it('the switch is off as it comes and is read as a model is made', () => {
    const still = at('Campaign/TheaterStillMesh.cpp');
    expect(still).toMatch(/TAutoConsoleVariable<int32> CVarLeanStill\(\s*TEXT\("tc\.Speed\.LeanStill"\), 0,/);
    expect(still.match(/CVarLeanStill\./g)).toHaveLength(2); // (Make's, and whether the pieces' kinds are asked for too)
    expect(still).toMatch(/if \(CVarLeanStill\.GetValueOnGameThread\(\) != 0 && GivesBack\(Kind\)\)\s*\{\s*Made->Keeps = new FTheaterStillKeeps\(\);/);
    // (with the switch off no model has anything kept, and every path asks that first)
    // (the other making is KeepBeside's, for the borders in squares, which gives no copy back: tests/waste-border-squares.test.ts)
    expect(still.match(/Keeps = new FTheaterStillKeeps\(\)/g)).toHaveLength(2);
    expect(still.match(/Still->Keeps = new FTheaterStillKeeps\(\);\s*Still->Keeps->bBeside = true;/g)).toHaveLength(1);
    expect(at('Campaign/TheaterStillMesh.h')).toMatch(/FTheaterStillKeeps\* Keeps = nullptr;/);
  });

  it('the lean kinds are the ground\'s tiles and the squares of towns and woods, and no other', () => {
    const still = at('Campaign/TheaterStillMesh.cpp');
    const list = still.match(/const TCHAR\* const LeanKinds\[\] = \{([^}]*)\};/);
    expect(list).not.toBeNull();
    const kinds = [...(list as RegExpMatchArray)[1].matchAll(/TEXT\("([^"]+)"\)/g)].map((kind) => kind[1]);
    expect(kinds.sort()).toEqual([...lean].sort());
  });

  it('with the switch at 2 the pieces\' models and the parked aircraft are lean too, and no other', () => {
    const still = at('Campaign/TheaterStillMesh.cpp');
    const list = still.match(/const TCHAR\* const LeanPieceKinds\[\] = \{([^}]*)\};/);
    expect(list).not.toBeNull();
    const kinds = [...(list as RegExpMatchArray)[1].matchAll(/TEXT\("([^"]+)"\)/g)].map((kind) => kind[1]);
    expect(kinds.sort()).toEqual([...pieces].sort());
    expect(still).toMatch(/if \(CVarLeanStill\.GetValueOnGameThread\(\) >= 2\)\s*\{\s*for \(const TCHAR\* Lean : LeanPieceKinds\)/);
  });

  it('every still model a piece is made of is on that list, laid once without collision, and never bent or half hidden', () => {
    const files = campaign().filter((file) => /\/(ArmyPiece|CampaignTrueArmies|BargainLayer)\.cpp$/.test(file));
    expect(files).toContain('Campaign/ArmyPiece.cpp');
    const made: string[] = [];
    for (const file of files) {
      const text = at(file);
      for (const site of text.matchAll(/(?:UTheaterStillMesh::Make\(this, |StandInWorld\()TEXT\("([^"]+)"\)/g)) {
        made.push(site[1]);
        expect(pieces, `${file}: ${site[1]}`).toContain(site[1]);
      }
      // (every section of theirs is laid with nothing to stand on, which is the call's last word but one for a colour in lines)
      for (const call of text.matchAll(/(\w+)->CreateMeshSection(_LinearColor)?\(([^;]*)\);/g)) {
        expect(call[3], `${file}: ${call[1]}`).toMatch(call[2] ? /, false(, false)?$/ : /, false$/);
      }
      // (the engine's two calls that reach into its own proxy are for a fleet's wake alone, which is a plain procedural mesh)
      for (const call of text.matchAll(/([\w.()]+)->(UpdateMeshSection|SetMeshSectionVisible)\w*\(/g)) {
        expect(call[1], `${file}: ${call[0]}`).toBe('WakeBody');
      }
    }
    for (const kind of ['Body', 'Camp', 'Flock', 'FarEarth', 'Mast', 'Cloth']) {
      expect(made, kind).toContain(kind);
    }
    const army = at('Campaign/ArmyPiece.cpp');
    expect(army).toMatch(/WakeBody = (bWakeToCome \? Plain : nullptr|Plain);/);
    // (all of a piece's still models are out of the way of anything that is stood on or hit)
    expect((army.match(/->SetCollisionEnabled\(ECollisionEnabled::NoCollision\);/g) ?? []).length).toBeGreaterThanOrEqual((army.match(/UTheaterStillMesh::Make\(/g) ?? []).length);
    expect(army).not.toMatch(/SetCollisionEnabled\(ECollisionEnabled::(?!NoCollision)/);
    // (the film critic asks whether a fleet's ships are laid of the model, not of its editing copy; the rest it asks is a box)
    expect(army).toMatch(/if \(HullSection && UTheaterStillMesh::PointsOf\(Body, 0\) > 0\)/);
    expect(army).not.toMatch(/HullSection->Proc/);
    const map = at('Campaign/CampaignMapActor.cpp');
    const parked = map.slice(map.indexOf('UTheaterStillMesh::Make(this, TEXT("ParkedPlanes"))'));
    expect(parked.slice(0, 900)).toMatch(/Made->SetCollisionEnabled\(ECollisionEnabled::NoCollision\);[\s\S]*Made->CreateMeshSection\([^;]*, false\);/);
    // (and none of these names is given to a still model of a battle)
    for (const dir of ['Battle', 'Effects']) {
      for (const file of readdirSync(`${root}/${dir}`).filter((f: string) => /\.(cpp|h|inl)$/.test(f))) {
        for (const site of at(`${dir}/${file}`).matchAll(/UTheaterStillMesh::Make\([^;]*TEXT\("([^"]+)"\)\)/g)) {
          expect([...lean, ...pieces], `${dir}/${file}`).not.toContain(site[1]);
        }
      }
    }
  });

  it('what is kept of a model goes with the model, and the model\'s render state is where it is set aside', () => {
    const header = at('Campaign/TheaterStillMesh.h');
    const still = at('Campaign/TheaterStillMesh.cpp');
    for (const hook of ['CreateRenderState_Concurrent(FRegisterComponentContext* Context)', 'OnComponentDestroyed(bool bDestroyingHierarchy)', 'BeginDestroy()']) {
      expect(header).toContain(`virtual void ${hook} override;`);
    }
    expect(still.match(/delete Keeps;\s*Keeps = nullptr;/g)).toHaveLength(2);
    // (the engine's own work first, so that a shown model's proxy takes the points straight from the editing copy)
    const laid = still.slice(still.indexOf('void UTheaterStillMesh::CreateRenderState_Concurrent('));
    expect(laid.indexOf('Super::CreateRenderState_Concurrent(Context);')).toBeGreaterThan(0);
    expect(laid.indexOf('Keeps->PutAside(*this);')).toBeGreaterThan(laid.indexOf('Super::CreateRenderState_Concurrent(Context);'));
    // (a section that something may stand on or hit keeps its copy: its points are read whenever collision is worked out)
    expect(still).toMatch(/Kept\.Is\(\) \|\| Source->bEnableCollision \|\|/);
    expect(still).toMatch(/if \(bAside \|\| \(Kept && !Source->bEnableCollision\)\)/);
    // (a hidden lean square counts its every point in the map's pacing as it comes, so the squares come as before)
    expect(still).toMatch(/TAutoConsoleVariable<int32> CVarLeanStillResend\(\s*TEXT\("tc\.Speed\.LeanStillResend"\), 100,/);
    expect(still).toMatch(/const bool bOffChip = Still && Still->Keeps && Still->SceneProxy == nullptr;/);
    // (a lean model is drawn as a still mesh also with tc.Speed.StillMeshes 0: the old way would find nothing to draw)
    // (and so is one whose sections turn: tests/waste-map-runs.test.ts)
    // (one that keeps its buffers beside its editing copy has given nothing back: the old way finds all of it)
    expect(still).toMatch(/if \(!TheaterSpeed::StillMeshes\(\) && \(!Keeps \|\| Keeps->bBeside\) && !bTurns\)\s*\{\s*return Super::CreateSceneProxy\(\);/);
  });

  it('each lean kind is made where it is known to be, without collision, and laid without collision', () => {
    const sites: Record<string, number> = {};
    for (const file of campaign()) {
      if (file.startsWith('Campaign/TheaterStillMesh.')) {
        continue;
      }
      const lines = at(file).split('\n');
      lines.forEach((line: string, index: number) => {
        if (!/UTheaterStillMesh::Make\(/.test(line) || !lean.some((kind) => line.includes(`TEXT("${kind}")`))) {
          return;
        }
        sites[file] = (sites[file] ?? 0) + 1;
        const after = lines.slice(index, index + 8).join('\n');
        expect(after, `${file}:${index + 1}`).toMatch(/->SetCollisionEnabled\(ECollisionEnabled::NoCollision\);/);
        // (its sections: laid in the lines that follow, by the model's own call or by the map's laying helper)
        const laying = lines.slice(index, index + 26).join('\n');
        const calls = laying.match(/->CreateMeshSection\([^;]*;/g) ?? [];
        expect(calls.length + (laying.includes('Buffers.Commit(Mesh, 0,') ? 1 : 0), `${file}:${index + 1}`).toBeGreaterThan(0);
        for (const call of calls) {
          expect(call, `${file}:${index + 1}`).toMatch(/, false\);$/);
        }
      });
    }
    // (the ground's tiles, the towns' squares near and far on one line, the woods' squares old and true)
    expect(sites).toEqual({ 'Campaign/CampaignMapActor.cpp': 3, 'Campaign/CampaignTrueWoods.cpp': 1 });
    expect(at('Campaign/CampaignMapActor.cpp')).toContain('Mesh->CreateMeshSection(Section, Vertices, Triangles, Normals, UVs, Colors, Tangents, false);');
    // (no lean kind is made in a battle)
    for (const dir of ['Battle', 'Effects', 'Look']) {
      let files: string[] = [];
      try {
        files = readdirSync(`${root}/${dir}`).filter((f: string) => /\.(cpp|h)$/.test(f));
      } catch {
        files = [];
      }
      for (const file of files) {
        const text = at(`${dir}/${file}`);
        for (const kind of lean) {
          expect(text.includes(`UTheaterStillMesh::Make`) && text.includes(`TEXT("${kind}")`), `${dir}/${file}: ${kind}`).toBe(false);
        }
      }
    }
  });

  it('the seam\'s keeper, which reads every point of what it copies, is given no lean kind', () => {
    const map = at('Campaign/CampaignMapActor.cpp');
    const kept = map.match(/UProceduralMeshComponent\* const Kept\[\] = \{([^}]*)\};/);
    expect(kept).not.toBeNull();
    const members = (kept as RegExpMatchArray)[1].split(',').map((member: string) => member.trim()).filter((member: string) => member.length > 0);
    expect(members.length).toBeGreaterThanOrEqual(20);
    for (const member of members) {
      // (single models of the table, each by its own name: the tiles and squares live in lists)
      expect(member).toMatch(/^[A-Za-z]+Mesh\.Get\(\)$/);
      expect(member).not.toMatch(/^(Land|Tree|TownSquare|TownFarSquare)/);
    }
    // (the towns' two whole-map models are plain models, laid only with tc.Speed.TownSquares off)
    expect(map).toMatch(/TownMesh = NewObject<UProceduralMeshComponent>\(this\);/);
    expect(map).toMatch(/TownFarMesh = NewObject<UProceduralMeshComponent>\(this\);/);
    const given = [...map.matchAll(/(?<!::)\bLayOverSeam\(([^)]*)\);/g)].map((call) => call[1]).sort();
    expect(given).toEqual(['BuildingsMesh', 'Of', 'RiverMesh']);
  });

  it('nobody new reads a model\'s editing copy in the campaign\'s sources', () => {
    // Who asks a model for its sections today, and at most how often. None of these reads the points of a lean kind
    // after the frame it was laid in. (ShowSpread's pacing and the census did; since 25 December they ask the still
    // mesh: tests/speed-lean-still-count.test.ts.)
    const known: Record<string, Record<string, number>> = {
      'Campaign/ArmyPiece.cpp': { Body: 1, WakeBody: 2 }, // (an army's own body, of the kind "Body", and a fleet's wake: a plain procedural mesh)
      'Campaign/CampaignCardGround.cpp': { Ground: 1 }, // (a card's painted ground: a plain procedural mesh of its own, never a lean kind)
      'Campaign/CampaignMapActor.cpp': {
        Of: 2, // (the seam's keeper and its copier: the list above)
        LightsMesh: 1,
        LightsTwin: 1,
        RiverMesh: 2,
        OrdersMesh: 1,
        SidesMesh: 1,
        'TreeMeshes[Next]': 1, // (a square of woods in the frame it is planted in: its copy is still there)
      },
      'Campaign/TheaterSpeed.cpp': { Mesh: 1 }, // (the speed log's census, for a section's bSectionVisible alone: its counts ask the still mesh)
    };
    const found: Record<string, Record<string, number>> = {};
    for (const file of campaign()) {
      if (file.startsWith('Campaign/TheaterStillMesh.')) {
        continue;
      }
      for (const asked of at(file).matchAll(/([A-Za-z_][\w.[\]]*)(?:\.Get\(\))?->GetProcMeshSection\(/g)) {
        found[file] = found[file] ?? {};
        found[file][asked[1]] = (found[file][asked[1]] ?? 0) + 1;
      }
    }
    const news: string[] = [];
    for (const [file, owners] of Object.entries(found)) {
      for (const [owner, count] of Object.entries(owners)) {
        if (count > (known[file]?.[owner] ?? 0)) {
          news.push(`${file}: ${owner}->GetProcMeshSection (${count}, known ${known[file]?.[owner] ?? 0})`);
        }
      }
    }
    expect(news, 'a new reader of an editing copy: can it be handed a LandTile, TownSquare, TownSquareFar or TreeSquare?').toEqual([]);
    // (and nobody reaches the sections by another way)
    for (const file of campaign()) {
      if (!file.startsWith('Campaign/TheaterStillMesh.')) {
        expect(at(file), file).not.toMatch(/\bProcMeshSections\b/);
      }
    }
  });

  it('the trial on stand-ins of the engine is in the tree, and holds none of the engine\'s own text', () => {
    const tool = `${game}/Tools/lean_still`;
    for (const file of ['run.sh', 'lean_test.cpp', 'shim/engine.h', 'shim/Campaign/TheaterSpeed.h']) {
      expect(existsSync(`${tool}/${file}`), file).toBe(true);
    }
    const run = readFileSync(`${tool}/run.sh`, 'utf8');
    expect(run).toContain('Campaign/TheaterStillMesh.cpp'); // (the game's own file is what is compiled and tried)
    expect(run).toContain('-Wshadow');
    expect(readFileSync(`${tool}/shim/engine.h`, 'utf8')).not.toMatch(/Copyright Epic Games/);
  });
});
