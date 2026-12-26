// The 3D game's land battles: the men dressed in cloth (row "clothmen") and the crowd's own ink, held from the field's
// opening on. In a live battle no man is there until the first piece comes; the materials were held by nothing until
// then, and a clear-out of Unreal's in that gap freed them. All of that battle's men were then drawn undressed, with no
// word in the log: 32 of the 65 live land battles in the Mac's logs of 23 and 24 December 2026.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const battle = 'unreal/TheaterCommand/Source/TheaterCommand/Battle';
const read = (file: string): string => readFileSync(`${battle}/${file}`, 'utf8');
/** A constructor's body, from its name to the first line that closes it. */
const built = (text: string, name: string): string => {
  const a = text.indexOf(`${name}::${name}(`);
  expect(a).toBeGreaterThan(-1);
  return text.slice(a, text.indexOf('\n}\n', a));
};

describe('the land battle\'s men keep their materials from the field\'s opening on', () => {
  it('holds both of the cloth\'s inks, and the crowd\'s, before a man is there', () => {
    const cloth = built(read('LandCloth.cpp'), 'FLandCloth');
    expect(cloth).toMatch(/\{ InNear, InFar \}[\s\S]*Keep->AddUnique\(Held\)/);
    expect(built(read('LandVat.cpp'), 'FLandVat')).toContain('Keep->AddUnique(InCrowd)');
    expect(read('LandCrowd.cpp')).toContain('Keep->AddUnique(SootParent.Get())');
    expect(built(read('LandArmourInk.cpp'), 'FLandArmourInk')).toContain('Keep->Add(Made)');
  });

  it('keeps them where the collector looks: arrays of the scene\'s own, never emptied while the battle stands', () => {
    const header = read('LandBattle.h');
    for (const kept of ['ClothKept', 'VatKept', 'CrowdKept', 'ArmourKept']) {
      expect(header).toMatch(new RegExp(`UPROPERTY\\(\\)\\s*TArray<TObjectPtr<UObject>> ${kept};`));
    }
    const scene = read('LandBattle.cpp') + read('LandBattleLive.cpp');
    expect(scene).not.toMatch(/(ClothKept|VatKept|CrowdKept)\.(Reset|Empty|Remove)/);
  });

  it('says so in the log when a live battle\'s men cannot be dressed', () => {
    const live = read('LandBattleLive.cpp');
    const grown = live.slice(live.indexOf('if (!Cloth->Grow(*S.Men, G.bReset))'));
    expect(grown.slice(0, 400)).toMatch(/UE_LOG\(LogTheater, Warning, TEXT\("Land battle \(live\): the dressed men could not be made/);
  });

  it('leaves no other weakly held material of a land battle\'s without somebody who holds it', () => {
    const known: Record<string, string[]> = {
      'LandCloth.h': ['NearInk', 'FarInk', 'Ink'], 'LandVat.h': ['CrowdInk', 'Ink'], 'LandCrowd.h': ['Steel', 'SootParent'], 'LandArmourInk.h': ['Parent', 'FarParent'],
    };
    for (const [file, names] of Object.entries(known)) {
      const found = [...read(file).matchAll(/^\tTWeakObjectPtr<UMaterialInterface> ([^;]+);/gm)].flatMap((m) => m[1].split(',').map((n) => n.trim()));
      expect(found, file).toEqual(names);
    }
  });
});
