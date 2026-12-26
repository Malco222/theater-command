// The month that stands on a card says so: found by breaking the game on purpose, 26 December 2026. While SCRAMBLE or YOUR FLEET HAS MET THE
// ENEMY waits for his answer, every other button of the screen lies under the card's clear veil and Enter is neither button, so END THE MONTH,
// BUILD and the rest looked alive and did nothing without a word.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/Source/TheaterCommand/Campaign/${name}`, import.meta.url), 'utf8');
const hand = read('CampaignPlayerController.cpp'), hud = read('CampaignHUD.cpp');
const body = (head: string): string => { const at = hand.indexOf(head); expect(at, head).toBeGreaterThan(0); return hand.slice(at, hand.indexOf('\n}', at)); };

describe('a month that waits on a card', () => {
  it('names the card\'s own two buttons, and not in its first half second', () => {
    const say = body('bool ACampaignPlayerController::SayMonthWaits()');
    for (const name of ['SCRAMBLE', 'COMMAND THE FLEET', 'LEAVE IT TO THE STAFF']) {
      expect(say, name).toContain(name);
      expect(hud, name).toContain(`FText::FromString(TEXT("${name}"))`);
    }
    expect(say).toContain('>= 0.5)');
    expect(say.trimEnd().endsWith('return true;')).toBe(true);
  });

  it('is said by a press beside either card and by Enter, never by a press on the card itself; Esc stands on the button that it presses', () => {
    for (const card of ['GetScramble', 'GetSeaCard']) {
      const at = hud.indexOf(`return Controller.IsValid() && Controller->${card}().bVisible ? EVisibility::Visible : EVisibility::Collapsed; })`);
      expect(at, card).toBeGreaterThan(0);
      const veil = hud.slice(at, hud.indexOf('SNew(SVerticalBox)', at));
      expect(veil.match(/OnMouseButtonDown_Lambda/g), card).toHaveLength(2);
      expect(veil.match(/SayMonthWaits\(\)/g), card).toHaveLength(1);
      expect(veil.indexOf('SayMonthWaits()'), card).toBeLessThan(veil.indexOf('PanelBrush'));
    }
    // (Esc answers both cards, so the button that it presses names it)
    const escape = body('void ACampaignPlayerController::EscapeKey()');
    expect(escape).toContain('AnswerScramble(false)');
    expect(escape).toContain('AnswerSea(false)');
    expect(hud.match(/TEXT\("LEAVE IT TO THE STAFF"\)[^\n]*ColorAndOpacity\(Cream\)\s*\]\s*[^\n]*KeyCap\(TEXT\("ESC"\), Cream\)/g)).toHaveLength(2);
    const enter = body('void ACampaignPlayerController::EnterKey()');
    expect(enter.indexOf('SayMonthWaits()')).toBeGreaterThan(0);
    expect(enter.indexOf('SayMonthWaits()')).toBeLessThan(enter.indexOf('IsAnswering()'));
  });
});
