// The two counts of a still model's points that the speed thread owns, asked of the still mesh itself (25 Dec 2026).
// tc.Speed.LeanStill (the whole-game thread, off as it comes) lets the map's largest still models give Unreal's
// editing copy of their points back after the frame they are laid in. Two places of the speed thread's read that copy
// only to count: the pacing of squares newly shown (tc.Speed.ShowSpread, ACampaignMapActor) and the speed log's
// census. A lean square reads 0 there, so the pacing would let every square through in one frame and the census
// would lose the map's largest models. Both now ask UTheaterStillMesh, which answers with the very numbers as before
// for a model that keeps its copy. Held here: that both ask it, and that its answers are the old ones with the
// switch off. Nothing here judges a flight.
// @ts-ignore (node's own module: the test reads the game's sources)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const map: string = readFileSync(`${source}/Campaign/CampaignMapActor.cpp`, 'utf8');
const speed: string = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const still: string = readFileSync(`${source}/Campaign/TheaterStillMesh.cpp`, 'utf8');
const stillHead: string = readFileSync(`${source}/Campaign/TheaterStillMesh.h`, 'utf8');

describe('the pacing of squares newly shown counts what a showing still costs', () => {
  const from = map.indexOf('const int32 ShowSpread = TheaterSpeed::ShowSpread();');
  const pacing = map.slice(from, map.indexOf('bSquaresComing = false;', from));
  it('asks the still mesh, and no longer the editing copy', () => {
    expect(from).toBeGreaterThan(0);
    expect(pacing).toMatch(/auto PointsOf = \[\]\(UProceduralMeshComponent\* Mesh\)\s*\{\s*return UTheaterStillMesh::OwedOf\(Mesh\);\s*\};/);
    expect(pacing).not.toContain('ProcVertexBuffer');
    expect(pacing).not.toContain('GetProcMeshSection');
  });
  it('still paces the woods and the towns by it', () => {
    expect(map).toContain('const int32 Its = PointsOf(TreeMeshes[Next.Value]);');
    expect(map).toContain('const int32 Its = PointsOf(Wanted == 1 ? Far : Near);');
    expect(map).toContain('#include "Campaign/TheaterStillMesh.h"');
  });
});

describe('the speed log\'s census counts a lean model too', () => {
  it('asks the still mesh for a section\'s points and corners', () => {
    expect(speed).toContain('const int32 Corners = UTheaterStillMesh::CornersOf(Mesh, Index);');
    expect(speed).toContain('if (Section && Section->bSectionVisible && Corners > 0)');
    expect(speed).toContain('Entry.Points += UTheaterStillMesh::PointsOf(Mesh, Index);');
    expect(speed).toContain('Entry.Triangles += Corners / 3;');
    expect(speed).toContain('#include "Campaign/TheaterStillMesh.h"');
  });
  it('reads no editing copy itself any more', () => {
    expect(speed).not.toMatch(/\bProcVertexBuffer\b|\bProcIndexBuffer\b/);
  });
});

describe('with the switch off the still mesh answers with the numbers counted before', () => {
  it('is off as it comes', () => {
    expect(still).toMatch(/TEXT\("tc\.Speed\.LeanStill"\), 0,/);
  });
  it('a model that keeps its copy is counted from that copy: every point owed, every point and corner in the census', () => {
    expect(stillHead).toContain('static int32 OwedOf(UProceduralMeshComponent* Mesh);');
    expect(stillHead).toContain('static int32 PointsOf(UProceduralMeshComponent* Mesh, int32 Section);');
    expect(stillHead).toContain('static int32 CornersOf(UProceduralMeshComponent* Mesh, int32 Section);');
    expect(still).toContain('Points += Still && Still->Keeps ? Still->Keeps->Owed(*Mesh, Section) : Its ? Its->ProcVertexBuffer.Num() : 0;');
    expect(still).toContain('return Kept ? Kept->Points : Its->ProcVertexBuffer.Num();');
    expect(still).toContain('return Kept ? Kept->Corners : Its->ProcIndexBuffer.Num();');
    // (and nothing is kept unless the switch was on as the model was made)
    expect(still).toMatch(/if \(CVarLeanStill\.GetValueOnGameThread\(\) != 0 && GivesBack\(Kind\)\)/);
  });
});
