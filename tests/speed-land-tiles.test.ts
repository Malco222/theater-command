// The campaign map's ground is laid in tiles, and every frame every tile in the view is asked whether it has any land in
// it at all. A tile of open sea was read to its last point, 4,225 of them, each time: 1.0 ms of every frame of the
// campaign map and of the battles over it in the Mac's logs of 24 December 2026. The answer is kept now. Held here: it is
// let go of with what it hangs on, it holds nothing that can change while the sheet stands, and nobody else writes it.
// Tools/land_tiles/run.sh runs the game's own code over the map's real ground and holds every answer and every tile laid.
// @ts-ignore (node's own modules: the test reads the game's source from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const map: string = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignMapActor.cpp', 'utf8');
const header: string = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignMapActor.h', 'utf8');
const body = (start: string): string => { const a = map.indexOf(start); expect(a).toBeGreaterThan(0); return map.slice(a, map.indexOf('\n}\n', a)); };
const level = body('void ACampaignMapActor::LevelLand('), asks = body('bool ACampaignMapActor::LandTileHasLand(');

describe('whether a tile of the ground has land in it', () => {
  it('is let go of with the land it was read from, and made room for again', () => {
    expect(header).toContain('mutable TArray<TArray<uint8>> Lands;');
    expect(level.indexOf('Sheet.Lands.Reset();')).toBeGreaterThan(level.indexOf('Sheet.Cover.Reset();'));
    // (room for as many tiles as the walk can ask of: one more quad than a tile's makes another tile)
    expect(level).toContain('Sheet.Lands.AddDefaulted_GetRef().SetNumZeroed(FMath::DivideAndRoundUp(Size.X - 1, TileQuads) * FMath::DivideAndRoundUp(Size.Y - 1, TileQuads));');
    expect(asks).toContain('Sheet.Lands[Level][TileY * FMath::DivideAndRoundUp(Size.X - 1, TileQuads) + TileX]');
  });

  it('is kept past the holes and the box, which change while the sheet stands', () => {
    const kept = asks.indexOf('uint8& Found'), holes = asks.indexOf('for (const FBox2D& Hole : Sheet.Holes)'), box = asks.indexOf('Sheet.bKeep && (Box.Max.X');
    expect(holes).toBeGreaterThan(0);
    expect(box).toBeGreaterThan(holes);
    expect(kept).toBeGreaterThan(box);
    expect(asks.slice(kept)).not.toMatch(/Hole|Keep/);
  });

  it('is written by nobody else, and the land it hangs on only where it is let go of', () => {
    expect(map.split('Sheet.Lands').length - 1).toBe(level.split('Sheet.Lands').length - 1 + asks.split('Sheet.Lands').length - 1);
    for (const change of map.matchAll(/Sheet\.Cover\.(Add|Reset|Empty|SetNum\w*)\(|\.Cover\[[^\]]+\]\[[^\]]+\]\s*=[^=]/g)) {
      expect(level).toContain(change[0]);
      expect(change.index).toBeGreaterThan(map.indexOf(level));
      expect(change.index).toBeLessThan(map.indexOf(level) + level.length);
    }
  });
});
