// MENU while the other nations still move (breaking the game on purpose, 26 December 2026, find 61): BUILD, FORCES, MONEY,
// RESEARCH and DIPLOMACY lay the rest of the moves at once and open; MENU clicked and showed nothing, because the menu
// is folded while the table moves. It goes their way now. Read from the 3D game's own source.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const hud = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignHUD.cpp', import.meta.url), 'utf8') as string;

describe('the top bar while the others move', () => {
  it('lays what is left of their moves before a door opens, MENU too', () => {
    const from = hud.indexOf('const TSharedRef<SWidget> Menu = SlimDoor(35, TEXT("MENU")');
    expect(from).toBeGreaterThan(0);
    const door = hud.slice(from, hud.indexOf('SlimSpies() + SlimLessons()', from));
    const laid = door.indexOf('ToARoom();'), opens = door.indexOf('Controller->ToggleSlimMenu();');
    expect(laid).toBeGreaterThan(0);
    expect(opens).toBeGreaterThan(laid);
    for (const name of ['FORCES', 'MONEY', 'RESEARCH', 'DIPLOMACY']) {
      const at = hud.indexOf(`TEXT("${name}"), TEXT(`, from);
      expect(at, name).toBeGreaterThan(0);
      expect(hud.slice(at, at + 420), name).toContain('ToARoom();');
    }
  });
});
