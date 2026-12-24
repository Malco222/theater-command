// tc.Speed.SkyAside (the 3D game's campaign map): when a sky changes, the weather's picture of the whole table (2315 by
// 1274 points round the world) was worked out in the frame that asked, 70 to 163 ms of a month's end on the Mac's
// campaign logs of 23 December 2026, under no name in the speed log. It is now worked out on another thread and laid a
// few frames after, the same sky. Held here, by reading the 3D game's sources: the work reads nothing the game thread
// changes, the same code does it either way, nothing is let go of under the other thread, a sky asked for meanwhile is
// still laid, a picture or a step waits for it, and a war is not first seen without it.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const table = readFileSync(`${source}/Campaign/CampaignMapActor.cpp`, 'utf8');
const head = readFileSync(`${source}/Campaign/CampaignMapActor.h`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b).toBeGreaterThan(a);
  return text.slice(a, b);
};
const body = (name: string): string => between(table, `ACampaignMapActor::${name}(`, '\n}\n');
const ask = body('ShowSky');
const inFrame = body('ShowSkyInFrame');
const begin = body('BeginSky');
const launch = body('LaunchSkyAside');
const update = body('UpdateSkyAside');
const lay = body('LaySky');
const work = body('WorkSkyOut');

describe('the weather\'s sky worked out aside', () => {
  it('is on as it comes, and off does the whole of it in the frame that asks', () => {
    const speed = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
    expect(speed).toMatch(/CVarSkyAside\(\s*TEXT\("tc\.Speed\.SkyAside"\), 1,/);
    expect(speed).toContain('bool SkyAside()\n\t{\n\t\treturn CVarSkyAside.GetValueOnGameThread() != 0;\n\t}');
    expect(ask).toContain('if (TheaterSpeed::SkyAside())');
    expect(ask.trimEnd().endsWith('ShowSkyInFrame();')).toBe(true);
    // (no weather at all is known at once either way, and outdates a sky being worked out)
    expect(ask.indexOf('++SkyAsked;')).toBeLessThan(ask.indexOf('if (Zones.Num() == 0 || !Data.IsLoaded())'));
    expect(ask.indexOf('bSkyKnown = Zones.Num() > 0;')).toBeLessThan(ask.indexOf('if (TheaterSpeed::SkyAside())'));
  });

  it('is worked out by the same code either way, from what the game thread gave as it began', () => {
    expect(inFrame).toContain('BeginSky(Job);\n\tWorkSkyOut(Job);\n\tLaySky(Job);');
    expect(launch).toContain('BeginSky(*SkyAside);');
    expect(launch).toContain('Self->WorkSkyOut(*Job);');
    expect(table.match(/WorkSkyOut\(/g)).toHaveLength(3); // (its own head, the frame's call and the other thread's)
    // (the fine sheets that stand, in their own order; the soft fog's switch; each zone's plate by the ground as it is)
    expect(begin).toContain('for (const auto& Pair : FineSheets)\n\t{\n\t\tif (Pair.Value->bStanding)\n\t\t{\n\t\t\tJob.Standing.Add(Pair.Value);');
    expect(begin).toContain('Job.bSoft = SoftFog::On();');
    expect(begin).toContain('Plate.Grounds.Add(SurfacePoint(Middle.X, Middle.Y, 0.2));');
  });

  it('reads nothing on the other thread that the game thread changes', () => {
    expect(table).toContain('void ACampaignMapActor::WorkSkyOut(FSkyAside& Job) const\n{');
    // (the ground by the sheets that stood, never by the table's own list of them; no switch, log or speed scope)
    for (const never of ['GroundAt(', 'FineSheetAt(', 'FineSheets', 'SurfacePoint', 'SoftFog::', 'TheaterSpeed::', 'THEATER_SPEED_SCOPE', 'UE_LOG',
      'SkyZones', 'SkyOfRegion', 'SkyPlates', 'SkyRuns', 'SkyPicture', 'SkyDressed', 'SkyFrame', 'SkyWanted', 'SkyAsked', 'bSkyKnown', 'WeatherPicture', 'GetWorld']) {
      expect(work, never).not.toContain(never);
    }
    expect(work.match(/GroundAtBy\([^;]*, Job\.Standing\)/g)).toHaveLength(2);
    // (and the ground is one rule, asked two ways)
    const ground = between(table, 'float ACampaignMapActor::GroundAt(double InX, double Y) const', 'float ACampaignMapActor::CoverAt(');
    expect(ground).toContain('return GroundBeyond(X, Y, FineSheetAt(X, Y));');
    expect(ground).toContain('return GroundBeyond(X, Y, Fine);');
    expect(ground.match(/WorldTerrain\.FineLandHeightAt\(/g)).toHaveLength(1);
  });

  it('keeps the job until the other thread is done with it, and waits for it where the map goes or is made again', () => {
    expect(head).toContain('TUniquePtr<FSkyAside> SkyAside;');
    expect(launch).toMatch(/Async\(EAsyncExecution::ThreadPool, \[Job, Self\]\(\)/);
    expect(update.indexOf('!SkyAsideBuilding.IsReady()')).toBeGreaterThan(-1);
    expect(update.indexOf('!SkyAsideBuilding.IsReady()')).toBeLessThan(update.indexOf('SkyAside.Reset();'));
    // (let go of in three places only: there, and after a wait in EndPlay and in BuildMap)
    expect(table.match(/SkyAside\.Reset\(\);/g)).toHaveLength(3);
    expect(table.match(/SkyAsideBuilding\.Wait\(\);[^\n]*\n\t\}\n\tSkyAsideBuilding = TFuture<void>\(\);\n\tSkyAside\.Reset\(\);/g)).toHaveLength(2);
    expect(ask).not.toContain('SkyAside.Reset');
    expect(ask).toContain('if (!SkyAsideBuilding.IsValid())\n\t\t{\n\t\t\tLaunchSkyAside();');
  });

  it('lays the sky that is wanted now, even one asked for while another was worked out', () => {
    expect(update).toContain('if (SkyAside->For == SkyAsked)\n\t{\n\t\tLaySky(*SkyAside);\n\t}');
    const from = update.indexOf('if (SkyLaidFor != SkyAsked && SkyWanted.Num() > 0 && Data.IsLoaded())');
    expect(from).toBeGreaterThan(update.indexOf('SkyAside.Reset();'));
    const again = update.slice(from);
    expect(again).toContain('LaunchSkyAside();');
    expect(again).toContain('ShowSkyInFrame();'); // (the switch turned off meanwhile)
    expect(lay).toContain('SkyLaidFor = Job.For;');
    expect(begin).toContain('Job.For = SkyAsked;\n\tJob.Zones = SkyWanted;');
  });

  it('lays the whole of a sky together: its zones, its edge, its plates and its picture with every smaller copy', () => {
    for (const laid of ['bSkyKnown = true;', 'bSkyEverKnown = true;', 'SkyOfRegion = MoveTemp(Job.OfRegion);', 'SkyPlates = MoveTemp(Job.Plates);', 'SkyRuns = MoveTemp(Job.Runs);',
      'SkyEdgeDrawnAt = -1.0f;', 'SkyFrame = Job.Frame;', 'SkyZones = MoveTemp(Job.Zones);']) {
      expect(lay, laid).toContain(laid);
    }
    expect(work).toContain('CampaignTextures::MakeLevels(NX, NY, Pixels, false, Job.Levels);');
    expect(lay).toContain('!CampaignTextures::UpdateFromLevels(SkyPicture, Job.Levels)');
    expect(lay).toContain('SkyPicture = CampaignTextures::CreateFromLevels(Job.Levels, Job.bWhole, TEXT("TableSky"));');
    // (levels of another size or kind are refused, and the picture made anew)
    const textures = readFileSync(`${source}/Campaign/CampaignTextures.cpp`, 'utf8');
    const fromLevels = between(textures, 'bool CampaignTextures::UpdateFromLevels(', '\n}\n');
    expect(fromLevels).toContain('Platform->Mips.Num() != Levels.Each.Num()');
    expect(fromLevels).toContain('Levels.Width != Texture->GetSizeX() || Levels.Height != Texture->GetSizeY() || Levels.bColour != (Texture->SRGB != 0)');
    // (the first time, the rain's and the snow's pictures come with it, and UpdateSky then finds them made)
    expect(launch).toContain('SkyAside->bWeather = !WeatherPicture;');
    expect(inFrame).not.toContain('bWeather');
    expect(lay).toContain('if (!WeatherPicture && Job.Rain.Num() > 0 && Job.Snow.Num() > 0)');
  });

  it('is laid before the frame dresses the table in it, and a picture or a step waits for it', () => {
    expect(table).toContain('\tUpdateSkyAside(); // (speed: a changed sky, worked out on another thread; before UpdateSky, which dresses the table in it)\n\tUpdateSky(CameraDistance, CameraFocus);');
    expect(head).toContain('bool AreFineSheetsComing() const { return bFineSheetsComing || bLandTilesComing || bSquaresComing || FogAsideBuilding.IsValid() || SkyAsideBuilding.IsValid(); }');
    expect(head).toContain('bool IsSkyComing() const { return SkyAsideBuilding.IsValid(); }');
    const steps = readFileSync(`${source}/Campaign/CampaignStepPlayer.cpp`, 'utf8');
    expect(steps).toContain('(!bAirStep && (Player.IsBusyForSteps() || bSkyDue) && Clock < 45.0f)');
    expect(steps).toContain('(bSkyComing && Clock < (bMonth ? 125.0f : 20.0f))');
  });

  it('lies before a war is first seen: the last of a war\'s laying waits for it and lays it', () => {
    const settle = body('SettleSky');
    expect(settle).toContain('SkyAsideBuilding.Wait();');
    expect(settle.indexOf('UpdateSkyAside();')).toBeGreaterThan(settle.indexOf('SkyAsideBuilding.Wait();'));
    expect(settle).toContain('Waits < 4 && SkyAsideBuilding.IsValid()'); // (and one launched in its place, the sky asked for again meanwhile)
    const mode = readFileSync(`${source}/Campaign/CampaignGameMode.cpp`, 'utf8');
    const laying = between(mode, 'void ACampaignGameMode::LayOutWar(', '\nbool ACampaignGameMode::LayNextStep()');
    // After the step that asks for the sky and after every other step: in the last one.
    const last = laying.slice(laying.lastIndexOf('LaySteps.Emplace('));
    expect(last).toContain('Table->SettleSky();');
    expect(laying.indexOf('Table->SettleSky();')).toBeGreaterThan(laying.indexOf('Table->ShowSkies(Now.Skies);'));
    expect(last.indexOf('if (!bSteps)')).toBeGreaterThan(last.indexOf('Table->SettleSky();')); // (laid at once: in the same frame, as it always was)
  });
});
