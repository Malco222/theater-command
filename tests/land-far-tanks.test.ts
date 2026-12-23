// The far side's tanks in a land battle (CODE-3D-PACIFIC 2-4, looks only): China, Siam, Manchukuo, Mongolia and the
// Netherlands never field Shermans (a light tank in every year); Australia, New Zealand and India are drawn as Britain
// is. Every other army is drawn as before.
import { describe, expect, it } from 'vitest';
import { standInModel } from '../src/battle/land/live';

describe('the far side\'s stand-in tanks', () => {
  it('a light tank only, in every year, for China, Siam, Manchukuo, Mongolia and the Netherlands', () => {
    for (const nat of ['CHN', 'THA', 'MAN', 'MGL', 'NED', 'HOL']) {
      for (const year of [1938, 1942, 1945]) for (let n = 0; n < 6; n++) expect(standInModel('arm', nat, year, n), `${nat} ${year} ${n}`).toBe('LightTank');
      expect(standInModel('art', nat, 1943, 0)).toBe('Howitzer105');
    }
  });

  it('Australia, New Zealand and India get what Britain gets', () => {
    for (const nat of ['AUS', 'NZL', 'IND']) {
      for (const year of [1940, 1942, 1944]) for (let n = 0; n < 6; n++) for (const kind of ['arm', 'art']) {
        expect(standInModel(kind, nat, year, n), `${nat} ${kind} ${year} ${n}`).toBe(standInModel(kind, 'UK', year, n));
      }
    }
  });

  it('every other army is drawn as before', () => {
    expect(standInModel('arm', 'USA', 1943, 0)).toBe('Sherman');
    expect(standInModel('arm', 'UK', 1943, 2)).toBe('LightTank');
    expect(standInModel('arm', 'SOV', 1942, 0)).toBe('T34');
    expect(standInModel('arm', 'GER', 1944, 2)).toBe('Tiger');
    expect(standInModel('art', 'ITA', 1942, 0)).toBe('leFH18');
  });
});
