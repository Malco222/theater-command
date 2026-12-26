// A doubled click does what one click does: found by breaking the game on purpose, 26 December 2026. A page and a town's BUILD board are laid
// anew as a press is answered, and what lies under the hand then is another button: a doubled click on TOWN HALL paid for a field strip as
// well, on END IT it ended the next country's trade agreement too, and on LAY DOWN YOUR ARMS it said YES before the question was read.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/Campaign/${name}`, import.meta.url), 'utf8');
const hand = read('CampaignPlayerController.cpp'), hud = read('CampaignHUD.cpp');
const body = (head: string): string => { const at = hand.indexOf(head); expect(at, head).toBeGreaterThan(0); return hand.slice(at, hand.indexOf('\n}', at)); };

describe('a doubled click presses one button', () => {
  it('nothing takes the second half where another button has come to lie there, but in the pictures\' scripts; a red one waits longer', () => {
    expect(body('bool ACampaignPlayerController::IsDoubledPress(')).toMatch(/return !bScripted && Act != PressedLast && FPlatformTime::Seconds\(\) - PressedAt < \(bRed \? 0\.5 : 0\.3\);/);
  });

  it('is asked by the buttons of a page and by a town\'s BUILD cards', () => {
    const button = hud.slice(hud.indexOf('TSharedRef<SWidget> MakePageButton('));
    expect(button.slice(0, button.indexOf('\n\t\t}\n'))).toContain('bRed = Button.bDanger]() { if (Controller.IsValid() && !Controller->IsDoubledPress(Act, bRed)) { Controller->PressPage(Act); } }');
    const board = body('void ACampaignPlayerController::OrderOnBuildBoard(');
    expect(board.indexOf('IsDoubledPress(Act, true)')).toBeGreaterThan(0);
    expect(board.indexOf('IsDoubledPress(Act, true)')).toBeLessThan(board.indexOf('OrderHere(Act)'));
    expect(board.match(/PressedAt = FPlatformTime::Seconds\(\);/g)).toHaveLength(2);
  });

  it('is counted from the page as it lies: a press, its answer, and a page opened from the map or the list', () => {
    for (const head of ['void ACampaignPlayerController::PressPage(', 'void ACampaignPlayerController::AfterPress(', 'void ACampaignPlayerController::OpenPage(']) expect(body(head), head).toContain('PressedAt = FPlatformTime::Seconds();');
    expect(body('void ACampaignPlayerController::PressPage(')).toContain('PressedLast = Action;');
  });
});
