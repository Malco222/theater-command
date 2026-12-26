// tc.Speed.PlainLand (the 3D game's campaign map): each sheet of the land in the leanest form of its paint that its own pictures let it
// wear. It ships OFF until the Mac has timed it. That the picture is the same, and that a form only goes where it fits, is
// Tools/plain_land's to say, which works the paints out side by side and asks the pictures the game paints; held here is what that
// test stands on, and the rule for whoever changes the land next.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readdirSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const project = 'unreal/TheaterCommand';
const campaign = `${project}/Source/TheaterCommand/Campaign`;
const read = (file: string): string => readFileSync(`${project}/Source/TheaterCommand/${file}`, 'utf8');
const speed = read('Campaign/TheaterSpeed.cpp');
const map = read('Campaign/CampaignMapActor.cpp');
const plain = read('Campaign/PlainLand.h');
const laid = read('Campaign/CampaignPlainLand.cpp');
const content = readFileSync(`${project}/Tools/build_content.py`, 'utf8');
/** From a text's first words to the first line after them that closes a function. */
const body = (text: string, from: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  return text.slice(a, text.indexOf('\n}\n', a));
};
/** What build_content.py takes for known, from the forms' own table. */
const table = content.slice(content.indexOf('\nPLAIN_LANDS = {'), content.indexOf('\n}\n', content.indexOf('\nPLAIN_LANDS = {')));
const known = [...table.matchAll(/"(\w+)": \(?0\.0/g)].map((m) => m[1]);

describe("the campaign map's land without the paint that never shows", () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarPlainLand\(\s*TEXT\("tc\.Speed\.PlainLand"\), 0,/);
    expect(read('Release2Ship.cpp')).not.toContain('PlainLand');
  });

  it('names the forms that build_content.py makes, made again whenever the land is', () => {
    const forms = [...plain.matchAll(/return "(M_PlainLand\w+)";/g)].map((m) => m[1]).sort();
    expect(forms).toEqual(['M_PlainLandHome', 'M_PlainLandPlots', 'M_PlainLandWide']);
    expect([...table.matchAll(/^ {4}"(\w+)": \(/gm)].map((m) => m[1]).sort()).toEqual(forms);
    const loop = content.split('\n').find((line: string) => line.startsWith('for name, build in (("M_MapSurface"')) ?? '';
    for (const form of forms) expect(loop, form).toContain(`("${form}", lambda: build_plain_land_or_tell("${form}"))`);
    expect(content).toContain('**{form: "M_Land" for form in PLAIN_LANDS}}');
    expect(content).toContain('MADE_FROM.get(name) in REBUILD.split(",")');
    // (the battles' plainer seas follow theirs by the same word)
    for (const [sea] of loop.matchAll(/M_PlainSea\w+(?=", lambda)/g)) expect(content.slice(content.indexOf('\nMADE_FROM = {')).split('\n\n')[0], sea).toContain(`"${sea}"`);
  });

  it("asks of a sheet's pictures just what the forms were made for", () => {
    expect(plain).toContain('constexpr int MostUnmarked = 114;');
    expect(content).toContain('PLAIN_LAND_UNMARKED = [(0.0, 1.0), (0.0, 1.0), (0.0, 1.0), (0.0, 114.0 / 255.0)]');
    expect(plain).toContain('Lie[Index].R > 254 && Lie[Index].G < 129');
    expect(content).toContain('PLAIN_LAND_TURNED = ([(0.0, 254.0 / 255.0), (0.0, 1.0), (0.0, 1.0)], [(0.0, 1.0), (129.0 / 255.0, 1.0), (0.0, 1.0)])');
    // (every number that Europe's form takes for nought is asked for before it is laid; its hedges are in the picture of farmland)
    expect(known.sort()).toEqual(['FieldBond', 'HedgeStrength', 'PlotEdge', 'ReliefJitter', 'WoodsFringe']);
    const fit = body(laid, 'PlainLand::EForm ACampaignMapActor::PlainLandFitHome(FString& Why) const');
    for (const number of known.filter((one) => one !== 'HedgeStrength')) expect(fit, number).toContain(`TEXT("${number}")`);
    expect(fit).toContain('if (!bTrueFields)');
  });

  it("is never told otherwise while Europe's sheet wears it", () => {
    for (const file of readdirSync(campaign).filter((name: string) => name.endsWith('.cpp') && name !== 'CampaignPlainLand.cpp')) {
      const text = readFileSync(`${campaign}/${file}`, 'utf8');
      for (const number of known) {
        // (LandScalar and LandVector reach every sheet, LandMaterial is Europe's own)
        for (const [line] of text.matchAll(new RegExp(`.*(?:\\bLandScalar|\\bLandVector|\\bLandMaterial->Set\\w+)\\(TEXT\\("${number}"\\).*`, 'g'))) {
          if (number !== 'HedgeStrength') expect(line.trim(), `${file}: ${number}`).toBe('LandMaterial->SetScalarParameterValue(TEXT("FieldBond"), 0.0f);');
        }
      }
    }
    // (the hedges are, and Europe's sheet is told nought in the same breath where it has the picture of farmland)
    expect([...map.matchAll(/LandScalar\(TEXT\("HedgeStrength"\)/g)].length).toBe(1);
    expect(map.replace(/\s+/g, ' ')).toContain('LandScalar(TEXT("HedgeStrength"), Hedges); if (bTrueFields) { LandMaterial->SetScalarParameterValue(TEXT("HedgeStrength"), 0.0f);');
    // (and no painted waters)
    expect([...map.matchAll(/\bLandMaterial->SetTextureParameterValue\(TEXT\("(?:Wet|WetInk)"\), (\w+)\)/g)].map((m) => m[1])).toEqual(['NoWatersPicture', 'NoWatersPicture']);
  });

  it('is laid nowhere without the film look, under which no blue country is marked', () => {
    const ground = read('Campaign/CampaignGround.cpp');
    expect(body(ground, 'bool FCampaignGround::MarksCool()')).toContain('return !IsSlated();');
    expect(ground).toContain('if (IsBeyond(Region.Id) && IsCoolPaint(Colour) && !IsSlated())');
    expect(ground).toContain('1.0f + FMath::Min(FilmLook::Numbers().Cool, 0.42f)'); // (107 of 255: under the 114 that are no mark)
    expect(body(laid, 'PlainLand::EForm ACampaignMapActor::PlainLandFit(')).toContain('FCampaignGround::MarksCool()');
  });

  it("makes every new sheet's paint of M_Land itself, and looks at the switch before the frame's tiles are laid", () => {
    expect(map).not.toMatch(/Create\(LandMaterial->Parent/);
    expect([...map.matchAll(/UMaterialInstanceDynamic::Create\(WholeLand\(\), this\)/g)].length).toBe(2);
    const frame = body(map, 'void ACampaignMapActor::UpdateForCamera(float CameraDistance');
    expect(frame.indexOf('LayPlainLand();')).toBeGreaterThan(-1);
    expect(frame.indexOf('LayPlainLand();')).toBeLessThan(frame.indexOf('UpdateLand(HomeLand'));
    const dress = body(map, 'void ACampaignMapActor::DressFineSheet(FFineSheet& Sheet)').replace(/\s+/g, ' ');
    expect(dress).toMatch(/LevelLand\(Sheet\.Land\); \} if \(PlainLandShown > 0\) \{ LayPlainLand\(Sheet\);[^}]*\} Sheet\.bDressed = true;/);
  });
});
