// The month's first great moment takes no press for a little: found by breaking the game on purpose, 26 December 2026. ENTER pressed
// twice on END THE MONTH put THE NETHERLANDS HAS FALLEN, the end of the player's own war, away unread, and POLAND HAS FALLEN stood there.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const src: string = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp', import.meta.url), 'utf8');
const body = (head: string): string => { const at = src.indexOf(head); expect(at, head).toBeGreaterThan(0); return src.slice(at, src.indexOf('\n}', at)); };

describe('a press meant for the month does not put its first great moment away', () => {
  it('the card takes no press for its first moments, but in the pictures\' scripts', () => {
    const put = body('void ACampaignPlayerController::DismissAnnouncement()');
    expect(put).toMatch(/if \(!bScripted && FPlatformTime::Seconds\(\) - AnnouncedAt < 0\.\d+\)\s*\{\s*return;/);
    expect(put.indexOf('AnnouncedAt')).toBeLessThan(put.indexOf('Announcements.RemoveAt(0)'));
  });

  it('is counted from the month\'s end, and anew where a newsreel ran before it', () => {
    const marks = [...src.matchAll(/AnnouncedAt = Announcements\.Num\(\) > 0 \? FPlatformTime::Seconds\(\) : 0\.0;/g)].map((m) => m.index!);
    expect(marks).toHaveLength(2);
    expect(src.lastIndexOf('Announcements = HeldAnnouncements;', marks[0])).toBeGreaterThan(marks[0] - 700);
    expect(src.lastIndexOf('for (const FAnnouncement& Told : Month.Announcements)', marks[1])).toBeGreaterThan(marks[1] - 700);
  });
});
