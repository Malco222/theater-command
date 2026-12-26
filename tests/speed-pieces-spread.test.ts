// tc.Speed.PiecesSpread (the 3D game's campaign map): a month's end changes some 180 of the whole world's 310 armies and
// fleets in something their piece shows, and each piece was made again whole in the frame that laid the war, 270 to 360 ms
// of it on the Mac. With the switch on, a piece nobody can see only notes what it stands for and is made in the frames
// after, a few ms each, or in the frame it comes into sight. That every piece then is the same as before, and that nothing
// unmade is ever in the picture, is proved with the game's own code by unreal/TheaterCommand/Tools/pieces_spread/run.sh.
// Held here: what that proof rests on in the source, so that a later change cannot take it away unseen.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand/Campaign';
const at = (file: string): string => readFileSync(`${root}/${file}`, 'utf8');
/** One function's text: from its heading to the next line that closes a function. */
const body = (text: string, heading: string): string => {
  const from = text.indexOf(heading);
  expect(from).toBeGreaterThan(0);
  return text.slice(from, text.indexOf('\n}\n', from));
};
const piece = at('ArmyPiece.cpp');
const table = at('CampaignMapActor.cpp');
const spread = at('CampaignPiecesSpread.cpp');

describe('armies and fleets made again when they can be seen', () => {
  it('is off as it comes, and written up', () => {
    expect(at('TheaterSpeed.cpp')).toMatch(/TEXT\("tc\.Speed\.PiecesSpread"\), 0\.0f,/);
    expect(at('TheaterSpeed.h')).toMatch(/tc\.Speed\.PiecesSpread 0 \(default/);
    // (nothing waits, and nothing is asked of the engine, while it is off)
    expect(body(spread, 'void ACampaignMapActor::LetPieceWait(')).toMatch(/const bool bWait = TheaterSpeed::PiecesSpread\(\) > 0\.0\s*&&/);
    expect(body(spread, 'void ACampaignMapActor::LetPieceWait(')).toMatch(/if \(bWait && !BeforePicture\.IsValid\(\)\)/);
  });

  it('every way a piece is told what it stands for goes through the one place that may let it wait', () => {
    for (const heading of ['void AArmyPiece::SetArmy(', 'void AArmyPiece::SetFleet(', 'void AArmyPiece::SetAirFleet(']) {
      const told = body(piece, heading);
      expect(told).toContain('StandFor(Map, Nation, ');
      expect(told).not.toMatch(/\bRebuild\(/);
    }
    const stands = body(piece, 'void AArmyPiece::StandFor(');
    expect(stands).toMatch(/if \(!bMayWait\)\s*\{\s*Rebuild\(Map, Nation\);\s*return;\s*\}\s*bOwed = true;/);
    // (what was built is remembered by the building itself, so that a piece that changed back is not made for nothing)
    expect(body(piece, 'void AArmyPiece::Rebuild(')).toMatch(/BuiltOf = Signature;\s*bOwed = false;/);
  });

  it('the table says of each piece whether it may wait just before it tells it, and remembers that one is owed', () => {
    for (const [heading, told, times] of [['void ACampaignMapActor::ShowArmies(', 'SetArmy', 2], ['void ACampaignMapActor::ShowFleets(', 'SetFleet', 1], ['void ACampaignMapActor::ShowFleets(', 'SetAirFleet', 1]] as const) {
      const lays = body(table, heading);
      const asks = [...lays.matchAll(new RegExp(`LetPieceWait\\((\\w+), [^\\n]*\\n\\s*(\\w+)->${told}\\(`, 'g'))];
      expect(asks).toHaveLength(times);
      for (const [, asked, answered] of asks) expect(asked).toBe(answered);
      expect(lays.match(new RegExp(`->${told}\\(this`, 'g'))).toHaveLength(times);
    }
    expect(table.match(/bPiecesOwed \|= Piece->IsOwed\(\);/g)).toHaveLength(3);
  });

  it('what is owed is made before the table reads its pieces, and again last thing before the picture', () => {
    expect(body(table, 'void ACampaignMapActor::UpdateForCamera(')).toMatch(/THEATER_SPEED_SCOPE\(MapUpdate\);\s*KeepPieces\(\);/);
    // (the camera moves after the table's own tick: only when every actor has ticked does it stand where the picture is taken from)
    expect(spread).toContain('FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &ACampaignMapActor::MakePiecesSeen)');
    expect(body(table, 'void ACampaignMapActor::EndPlay(')).toContain('FWorldDelegates::OnWorldPostActorTick.Remove(BeforePicture);');
    const last = body(spread, 'void ACampaignMapActor::MakePiecesSeen(');
    expect(last).toMatch(/Piece->IsOwed\(\) && !Piece->IsHidden\(\) && IsPieceSeen\(Piece->GetActorLocation\(\)\)/);
    expect(last).not.toMatch(/PiecesCredit|PiecesSpread\(\)/); // (whatever is in sight is made, however much it is)
  });

  it('a piece made late is left as the table has set it since', () => {
    const late = body(piece, 'void AArmyPiece::MakeOwed(');
    expect(late).toContain('Standard->SetVisibility(!bAtAnchor, true);');
    expect(late).toContain('ShowRing();');
  });

  it('what counts as in sight takes in the corners of every window, and a piece\'s whole reach', () => {
    const number = (name: string): number => Number(new RegExp(`constexpr double ${name} = ([0-9.]+);`).exec(spread)?.[1]);
    // The lens's width is that of a picture 16 by 9; how a window of another shape is filled depends on which side is kept.
    for (const wide of [4 / 3, 1.6, 16 / 9, 2.1, 64 / 27]) {
      const keepsUpright = Math.hypot(wide * (9 / 16), 9 / 16), keepsWidth = Math.hypot(1, 1 / wide);
      expect(number('CornerOut')).toBeGreaterThan(Math.max(keepsUpright, keepsWidth));
    }
    expect(number('PieceRoom')).toBeGreaterThan(1200); // (a great fleet's wake lies 956 from its foot)
  });
});
