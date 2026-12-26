// Beyond Europe the bright campaign map left part of a blue country's ground unpainted ("blue beside gold"): a half added
// to its wash marks it for the land's material. Under the film look that drew a chessboard round Buenos Aires and camouflage
// in the Chaco (the Mac's pictures of 25 December 2026), so there the mark is not given, unless "-TheaterFilm=Beside:1" asks.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const at = (...path: string[]): string => readFileSync(['unreal/TheaterCommand', ...path].join('/'), 'utf8');
const ground = at('Source', 'TheaterCommand', 'Campaign', 'CampaignGround.cpp');
const film = at('Source', 'TheaterCommand', 'Campaign', 'CampaignFilmLook.h');
const number = (name: string): number => Number(film.match(new RegExp(`\\b${name} = (-?[\\d.]+)f`))?.[1]);

describe('blue countries beyond Europe under the film look', () => {
  it('the mark is given in one place, and only where the slate is not worn', () => {
    expect(ground.match(/\+ 0\.5f;\s+\}\s+else if \(FilmLook::On\(\)/g)).toHaveLength(1);
    expect(ground).toMatch(/if \(IsBeyond\(Region\.Id\) && IsCoolPaint\(Colour\) && !IsSlated\(\)\)/);
    expect(ground).toMatch(/return FilmLook::On\(\) && FilmLook::Numbers\(\)\.Beside < 0\.5f;/);
  });

  it('their thicker glaze stays under what the material takes for the mark', () => {
    const mark = Number(at('Tools', 'build_content.py').match(/cool_paint = .*?\(relief, "A"\), -([\d.]+),/)?.[1]);
    expect(mark).toBe(0.45);
    expect(ground).toMatch(/1\.0f \+ FMath::Min\(FilmLook::Numbers\(\)\.Cool, 0\.42f\)/);
    expect(number('Cool')).toBeLessThan(mark);
  });

  it('a holder, a lawful owner and a besieger are glazed by where the province lies', () => {
    expect(ground).toMatch(/RegionStain\[Region\.Id\] = GlazeAt\(Colour, IsBeyond\(Region\.Id\)\)/);
    expect(ground).toMatch(/StainOf\(Region\.Lawful, IsBeyond\(Region\.Id\)\)/);
    expect(ground).toMatch(/StainOf\(Sieges\[K\]\.By, IsBeyond\(Sieges\[K\]\.Region\)\)/);
  });

  it('every number of the slate can be tried without a build', () => {
    const names = at('Source', 'TheaterCommand', 'Campaign', 'CampaignFilmLook.cpp');
    for (const name of ['SlateRed', 'SlateGreen', 'SlateBlue', 'Beside']) {
      expect(names).toContain(`{ TEXT("${name}"), &N.${name} }`);
      expect(number(name)).not.toBeNaN();
    }
    expect(number('Beside')).toBe(0);
  });
});
