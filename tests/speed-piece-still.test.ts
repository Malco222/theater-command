// tc.Speed.PieceStill (the 3D game's campaign map, the armies' and fleets' pieces).
//
// A body without a wake is a still model (UTheaterStillMesh), whose sections must never be shown, hidden or changed
// after it is made (tests/speed-still-shade.test.ts). Only a fleet at sea has a wake, and its body stays a plain
// procedural mesh. Held here: the still body is made only where no wake is to come, and every call that shows, hides or
// bends a section is asked of WakeBody, which is only ever that plain mesh.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const at = (file: string): string => readFileSync(`${root}/${file}`, 'utf8');
const piece = (): string => at('Campaign/ArmyPiece.cpp');
/** One function's text: from its heading to the next line that closes a function. */
const body = (text: string, heading: string): string => {
  const from = text.indexOf(heading);
  expect(from).toBeGreaterThan(0);
  return text.slice(from, text.indexOf('\n}\n', from));
};

describe('a body without a wake is a still model, and a wake is never asked of one', () => {
  it('the still body is made only where no wake is to come', () => {
    const rebuild = body(piece(), 'void AArmyPiece::Rebuild(');
    expect(rebuild).toContain('const bool bWakeToCome = Model.Wake[0].Vertices.Num() > 0 && Map->GetWakeMaterial();');
    const made = rebuild.match(
      // (or, with tc.Speed.KeepShips, where the wake lies in a mesh of its own beside it)
      /if \(\(bWakeToCome && !bWakeApart\) \|\| !TheaterSpeed::PieceStill\(\)\)\s*\{\s*UProceduralMeshComponent\* Plain = NewObject<UProceduralMeshComponent>\([^;]+;\s*if \(bWakeToCome && !bWakeApart\)\s*\{\s*WakeBody = Plain;\s*\}\s*Body = Plain;\s*\}\s*else\s*\{\s*Body = UTheaterStillMesh::Make\(this, TEXT\("Body"\)\);\s*\}/,
    );
    expect(made).not.toBeNull();
    // (the one still body, and the wake's sections laid only where the plain mesh was made for them)
    expect(piece().match(/Body = UTheaterStillMesh::Make\(/g)).toHaveLength(1);
    expect(rebuild).toMatch(/if \(bWakeToCome && WakeBody\)\s*\{\s*for \(int32 Passage = 0; Passage < 2; \+\+Passage\)/);
  });

  it('WakeBody is only ever the plain mesh or nothing', () => {
    const text = piece();
    const set = [...text.matchAll(/(?<![\w.>])WakeBody\s*=\s*([^;=][^;]*);/g)].map((m) => m[1].trim()).sort();
    expect(set).toEqual(['Foam', 'Plain', 'nullptr']);
    const rebuild = body(text, 'void AArmyPiece::Rebuild(');
    for (const plain of ['Foam', 'Plain']) {
      expect(rebuild).toContain(`UProceduralMeshComponent* ${plain} = NewObject<UProceduralMeshComponent>(`);
    }
    // (forgotten with the body, or thrown away itself where it lies beside it, so it never points at a mesh that is gone)
    expect(rebuild).toMatch(/if \(WakeBody && WakeBody != Body && !bWakeStands\)\s*\{\s*WakeBody->DestroyComponent\(\);/);
    expect(rebuild).toMatch(/if \(!bWakeStands\)\s*\{\s*WakeBody = nullptr;/);
    expect(rebuild).toContain('const bool bWakeStands = bShipsStand && WakeBody && bAtSea;');
    expect(at('Campaign/ArmyPiece.h')).toMatch(/UPROPERTY\(Transient\)\s*TObjectPtr<UProceduralMeshComponent> WakeBody;/);
  });

  it('every call that shows, hides or bends a section in the piece is asked of WakeBody', () => {
    const text = piece();
    const asked = [...text.matchAll(/([\w.]+)->(UpdateMeshSection(?:_LinearColor)?|SetMeshSectionVisible)\(/g)];
    expect(asked.length).toBeGreaterThanOrEqual(8); // (the wake shown and hidden in three places, bent and laid straight)
    expect(asked.filter((m) => m[1] !== 'WakeBody').map((m) => `${m[1]}->${m[2]}`)).toEqual([]);
    // (each under a test that WakeBody is there: a piece without a wake has none)
    for (const call of asked) {
      const before = text.slice(0, call.index);
      const guard = Math.max(before.lastIndexOf('&& WakeBody'), before.lastIndexOf('!WakeBody'));
      expect(guard).toBeGreaterThan(0);
      expect(before.slice(guard)).not.toMatch(/\n\}\n/); // (in the same function as its guard)
    }
  });

  it('the switch is on as it comes and written up', () => {
    const speed = at('Campaign/TheaterSpeed.cpp');
    expect(speed).toMatch(/TEXT\("tc\.Speed\.PieceStill"\), 1,/);
    expect(speed).toMatch(/bool PieceStill\(\)\s*\{\s*return CVarPieceStill\.GetValueOnGameThread\(\) != 0;\s*\}/);
    expect(at('Campaign/TheaterSpeed.h')).toMatch(/tc\.Speed\.PieceStill\s+1 \(default/);
  });
});
