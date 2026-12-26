// tc.Speed.TornShade (the 3D game's land battles): the marks of tracks and wheels cast no shadow of their own, for each
// new piece had Unreal draw the shadows round it again (some 50,000 m2 of the field a second at Vinnitsa). That is right
// only while the marks lie flat: what holds them flat, and the snow whose rims are heaped, is held here.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const battle = 'unreal/TheaterCommand/Source/TheaterCommand/Battle';
const at = (file: string): string => readFileSync(`${battle}/${file}`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b).toBeGreaterThan(a);
  return text.slice(a, b);
};

describe('the tracks\' marks cast no shadow only where they lie flat', () => {
  const crater = at('LandCrater.cpp');
  const drive = between(crater, 'bool Ruts::Drive(', 'int Ruts::Keep(');
  const old = between(crater, 'int Ruts::LayOld(', 'bool Ruts::Flat(');

  it('every mark but the snow\'s lies within 4 cm of the ground', () => {
    // (each vehicle her own millimetre over that: at most 15; a real print, "trackprints", by its turn, the newest on top: at
    // most 14; and where a tank turns on the spot up to 3 more, so that her prints there don't flicker)
    expect(drive).toContain('const double Own = bPrints ? 0.0012 * static_cast<double>((Serial / 32) % 12) + 0.00025 * (V % 4) : 0.001 * (V % 16);');
    const lifts = [...drive.matchAll(/([\d.]+) \+ Own/g)].map((m) => Number(m[1]));
    // (one of them the yard's dirt that her tracks carry onto a city's street)
    expect(lifts.length).toBe(7);
    expect([...drive.matchAll(/\+ Own \+ 0\.001 \* static_cast<double>\(Serial % 4\)/g)]).toHaveLength(2);
    for (const l of lifts) expect(l + 0.015 + (l === 0.008 ? 0.003 : 0)).toBeLessThanOrEqual(0.04);
    // (a piece drawn out over several steps keeps her lift, and spans a hollow of 3 cm at the most)
    const drawnOut = between(crater, 'bool Ruts::DrawOut(', 'bool Ruts::GiveUp(');
    expect(drawnOut).toContain('Over > 0.006 || Over < -0.03)');
    expect(drawnOut).toContain('const StripInk& Ink = L.Strips[K];');
  });

  it('the only heaped rims are laid on snow, from the depth at which the marks keep their shadow', () => {
    const snowy = between(drive, 'if (Snow >= 0.5 ', 'continue;');
    expect(snowy).toContain('0.05, 0.8, Rgb(');
    expect(drive.replace(snowy, '')).not.toContain('0.05, 0.8');
    expect([...drive.replace(snowy, '').matchAll(/\+ Own, 0\.0, -1\.0,/g)]).toHaveLength(3);
    const land = at('LandBattle.cpp');
    expect(land).toContain('bRutsShade = !bTornShade || S.Ruts.Snow >= 0.5;');
    // (read after the field has said how deep its snow lies)
    expect(land.indexOf('S.Ruts.Snow = FieldPtr->SnowLying();')).toBeLessThan(land.indexOf('bRutsShade = !bTornShade'));
    expect(old).not.toMatch(/Rim/);
  });

  it('a mark casts the same shadow while it is new and once it has settled', () => {
    const land = at('LandBattle.cpp');
    expect(land.match(/TEXT\("LandRuts%d"\), RutMeshes\.Num\(\)\)\), bRutsShade\)/g)).toHaveLength(1);
    expect(land.match(/RutMeshes\.Add\(/g)).toHaveLength(1);
    const settle = between(land, 'void ALandBattle::SettleTorn()', 'void ALandBattle::PlayArmourEvents()');
    // (kind 4, a burnt field's skin, has none of its own at all)
    expect(settle).toContain('Baked->SetCastShadow(Piece->Kind != 4 && (Piece->Kind != 1 || bRutsShade));');
    // (said before it enters the field: Unreal reads it as it is registered)
    expect(settle.indexOf('EShadowCacheInvalidationBehavior::Static')).toBeLessThan(settle.indexOf('Baked->RegisterComponent();'));
  });
});
