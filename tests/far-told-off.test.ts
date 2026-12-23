// The front door (release 2, Japan and the Pacific, 25 November 2026). The 3D game lays its table first and then tells
// the rules which map it laid, before their bundle loads: globalThis.TC_FAR = 1 where the table laid the whole world,
// and globalThis.TC_FAR = 0 where it did not but data/campaign/stage.json "far" says true (the player has switched
// "The map: the whole world" OFF under OPTIONS, or the build has no chart of the whole world). This pins the second:
// told 0, the rules play Europe and the Americas whatever the file says. Without it a table of the Americas would have
// the whole world's rules under it.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 0; });
// The file as it will stand once the whole world ships on: "far" true, and everything else as it is.
vi.mock('../data/campaign/stage.json', async (importOriginal) => {
  const real = await importOriginal<{ default: Record<string, unknown> }>();
  return { default: { ...real.default, far: true } };
});
import { describe, expect, it } from 'vitest';
import { FAR_STAGE } from '../src/campaign/stage';
import { CHART_NOW } from '../src/campaign/world';

describe('the rules told that the whole world is off, with stage.json "far" on', () => {
  it('play Europe and the Americas', () => {
    expect(FAR_STAGE).toBe(false);
    expect(CHART_NOW).toBe('americas');
  });

  it('and told nothing, the same file would have them play the whole world', async () => {
    delete (globalThis as any).TC_FAR;
    vi.resetModules();
    const untold = await import('../src/campaign/stage');
    expect(untold.FAR_STAGE).toBe(true);
    // And told 1, as the 3D game tells them where its table laid the whole world.
    (globalThis as any).TC_FAR = 1;
    vi.resetModules();
    const told = await import('../src/campaign/stage');
    expect(told.FAR_STAGE).toBe(true);
  });
});
