// tc.Speed.SkyOnce (the 3D game's land battles): each puff of the clouds painted once in place of twice.
// The clouds' one mesh holds both faces of every triangle, one straight after the other, and M_CloudTurned is seen from
// both sides, so the graphics chip painted every dot of every puff twice running: the same colour at the same strength
// s. One coat at 1 - (1 - s)^2 leaves the same picture for half the triangles and half the dots. The switch ships OFF
// until the Mac has timed it; held here: off by default, the material as it was unless told otherwise, an older
// material painted twice as ever, and the strength's sum. The triangles, and the two coats against the one, are held by
// Tools/air_show/air_sky_chip_test.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const speed = readFileSync(`${root}/Source/TheaterCommand/Campaign/TheaterSpeed.cpp`, 'utf8');
const battle = readFileSync(`${root}/Source/TheaterCommand/Battle/LandBattle.cpp`, 'utf8');
const air = readFileSync(`${root}/Source/TheaterCommand/Battle/AirBattle.cpp`, 'utf8');
const content = readFileSync(`${root}/Tools/build_content.py`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b).toBeGreaterThan(a);
  return text.slice(a, b);
};
const material = between(content, 'def build_cloud_turned():', 'def build_cloud_turned_or_tell');
const lay = between(battle, 'void ALandBattle::LaySky()', 'void ALandBattle::DrawSky()');
const draw = between(battle, 'void ALandBattle::DrawSky()', 'void ALandBattle::LayTurnedClouds(');
const pieces = between(battle, 'void ALandBattle::LayTurnedClouds(', 'void ALandBattle::TurnCloudsOnce()');
const turn = between(battle, 'void ALandBattle::TurnCloudsOnce()', 'void ALandBattle::TrimSky()');

describe('a land battle\'s clouds painted once', () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarSkyOnce\(\s*TEXT\("tc\.Speed\.SkyOnce"\), 0,/);
    expect(readFileSync(`${root}/Source/TheaterCommand/Release2Ship.cpp`, 'utf8')).not.toContain('tc.Speed.SkyOnce');
  });

  it('leaves the material as it was unless told otherwise: "Twice" is 1, and the strength is then s itself', () => {
    expect(material).toContain('scalar(m, "Twice", 1.0,');
    expect(material).toContain('set_editor_property("two_sided", True)');
    // s (1 + (1 - s) (1 - Twice))
    expect(material).toMatch(/second = times\(m, one_in\(m, unreal\.MaterialExpressionOneMinus, coat,[^\n]*\n\s*one_in\(m, unreal\.MaterialExpressionOneMinus, scalar\(m, "Twice"/);
    expect(material).toMatch(/to_property\(times\(m, coat, plus\(m, second, 1\.0,[^\n]*MP_OPACITY\)/);
    expect(material.match(/MP_OPACITY/g)).toHaveLength(1);
  });

  it('paints an older material twice, as ever, and says so', () => {
    expect(lay).toContain('Day.bOnceKnown = TurnedInk->K2_GetScalarParameterValue(TEXT("Twice")) > 0.5f;');
    expect(lay).toContain('LayTurnedClouds(Day.bOnceKnown && TheaterSpeed::SkyOnce());');
    expect(turn).toContain('SkyDay->bOnceKnown && TheaterSpeed::SkyOnce() != SkyDay->bOneFace');
    expect(lay).toContain('TC_REBUILD=M_CloudTurned');
  });

  it('turns the triangles and the strength together, and shows every piece until the next trim', () => {
    expect(pieces).toContain('Chip.PieceTriangles(Piece, bOneFace)');
    expect(pieces).toContain('Ink->SetScalarParameterValue(TEXT("Twice"), bOneFace ? 0.0f : 1.0f);');
    expect(pieces).toContain('Day.PiecesShown = Pieces;');
    expect(battle.match(/TEXT\("Twice"\)/g)).toHaveLength(2);
    // (each frame in DrawSky; and while the world is paused, when no actor ticks, from the engine's ticker)
    expect(draw.match(/TurnCloudsOnce\(\);/g)).toHaveLength(1);
    expect(lay).toMatch(/CreateWeakLambda\(this,[\s\S]*Around->IsPaused\(\)\)\s*\{\s*TurnCloudsOnce\(\);/);
  });

  it('leaves the air battle\'s sky as it was', () => {
    expect(air).toContain('Laid.Triangles()');
    expect(air).not.toContain('Twice');
  });
});
