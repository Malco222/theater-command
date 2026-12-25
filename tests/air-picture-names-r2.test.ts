import { describe, expect, it } from 'vitest';

// The 3D air battle's pictures are kept in the engine's transient package. A free name must be asked for there: asked of
// the battle itself, the engine finds none of the pictures already made and gives the same name again, and the next
// picture is made over one that a sheet still wears. It also drops a number at the end of the name it is given, so
// "AirHomePicture_0", "_1" and "_2" are one name. On the Mac, 25 December 2026, that left the ground beside the take-off's
// airfield black.
const files = import.meta.glob('../unreal/TheaterCommand/Source/TheaterCommand/Battle/Air*.cpp', { query: '?raw', import: 'default', eager: true }) as Record<string, string>;

const asks = Object.entries(files).flatMap(([path, text]) =>
  [...text.matchAll(/MakeUniqueObjectName\(\s*([^,]+),\s*UTexture2D::StaticClass\(\),\s*(.+)/g)].map((m) => ({ path: path.split('/').pop(), of: m[1].trim(), name: m[2] })),
);

describe('names of the air battle\'s pictures', () => {
  it('are asked for where the pictures are kept', () => {
    expect(asks.length).toBeGreaterThanOrEqual(10);
    expect(asks.filter((a) => a.of !== 'GetTransientPackage()')).toEqual([]);
  });
  it('do not count on a number of their own', () => {
    expect(asks.filter((a) => /^(\*FString::Printf\()?TEXT\("[^"]*_(%d|\d+)"/.test(a.name))).toEqual([]);
  });
});
