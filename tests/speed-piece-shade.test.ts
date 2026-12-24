// tc.Speed.PieceShade (the 3D game's campaign map, the armies' and fleets' pieces).
//
// The table gives a piece a shadow only near what the eye looks at (AArmyPiece::SetShadows), and the piece remembers
// which. A piece's model is made again whenever its strength changes by a thousand men, and the new body used to throw
// a shadow whatever the piece remembered: SetShadows, asked for what the piece already had, changed nothing, so the
// body went on throwing one from any height until the eye had been close and gone again. Held here: everything
// SetShadows switches is given the remembered shadow where it is made.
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

describe('a piece made again keeps the shadow the table gave it', () => {
  it('the new body is given the remembered shadow before it is registered, under the switch', () => {
    const rebuild = body(piece(), 'void AArmyPiece::Rebuild(');
    const given = rebuild.indexOf('Body->SetCastShadow(bCastsShadows);');
    const registered = rebuild.indexOf('Body->RegisterComponent();');
    expect(given).toBeGreaterThan(0);
    expect(registered).toBeGreaterThan(given); // (before: afterwards it would make the proxy a second time)
    expect(rebuild).toMatch(/if \(TheaterSpeed::PieceShade\(\)\)\s*\{(?:\s*\/\/[^\n]*)*\s*Body->SetCastShadow\(bCastsShadows\);\s*\}/);
    expect(rebuild.match(/Body->RegisterComponent\(\);/g)).toHaveLength(1);
  });

  it('everything SetShadows switches is given the remembered shadow where it is made', () => {
    const text = piece();
    const switched = [...body(text, 'void AArmyPiece::SetShadows(').matchAll(/(\w+)->SetCastShadow\(bCast\);/g)].map((m) => m[1]).sort();
    expect(switched).toEqual(['Body', 'Camp', 'HullMesh']);
    for (const name of switched) {
      expect(text).toContain(`${name}->SetCastShadow(bCastsShadows);`);
    }
    // (and SetShadows still does nothing when asked for what the piece remembers: that is why the making must agree)
    expect(body(text, 'void AArmyPiece::SetShadows(')).toMatch(/if \(bCast != bCastsShadows\)/);
  });

  it('the switch is on as it comes and written up', () => {
    const speed = at('Campaign/TheaterSpeed.cpp');
    expect(speed).toMatch(/TEXT\("tc\.Speed\.PieceShade"\), 1,/);
    expect(speed).toMatch(/bool PieceShade\(\)\s*\{\s*return CVarPieceShade\.GetValueOnGameThread\(\) != 0;\s*\}/);
    expect(at('Campaign/TheaterSpeed.h')).toMatch(/tc\.Speed\.PieceShade\s+1 \(default/);
  });
});
