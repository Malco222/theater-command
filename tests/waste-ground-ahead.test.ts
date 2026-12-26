// tc.Speed.GroundAhead (the 3D game's start; waste, 25 December 2026). From the start of the game's module to the first
// line of the campaign table's making the engine takes 1.6 to 1.9 seconds on the Mac, in which most of its cores stand
// idle; after it they are all wanted at once, for the map's ground and its paint. With the switch on that ground is begun
// on threads of its own as the module starts (Campaign/GroundAhead.cpp), and the table takes what is done.
//
// The bytes themselves are held against each other by Tools/ground_ahead/run.sh. What stands here is what that proof
// cannot see: that the same makers are called with the same numbers in the file that is compiled for the Mac, that nothing
// is begun with the switch off, and that whatever was begun with other numbers than the table's own is let go.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const tools = 'unreal/TheaterCommand/Tools/ground_ahead';
const ahead = (): string => readFileSync(`${root}/Campaign/GroundAhead.cpp`, 'utf8');
const actor = (): string => readFileSync(`${root}/Campaign/CampaignMapActor.cpp`, 'utf8');
const module = (): string => readFileSync(`${root}/TheaterCommand.cpp`, 'utf8');

/** From the line that opens a function to the first line that closes one at its own depth. */
const body = (source: string, firstLine: string, close = '\n}\n'): string => {
  const from = source.indexOf(firstLine);
  expect(from, firstLine).toBeGreaterThanOrEqual(0);
  const till = source.indexOf(close, from);
  expect(till, firstLine).toBeGreaterThan(from);
  return source.slice(from, till);
};

/** The places of these words in a text, each there once, in the order they are given. */
const inOrder = (text: string, words: string[]): void => {
  let last = -1;
  for (const word of words) {
    expect(text.split(word).length - 1, word).toBe(1);
    const at = text.indexOf(word);
    expect(at, word).toBeGreaterThan(last);
    last = at;
  }
};

describe('the campaign map\'s ground is begun as the game starts (tc.Speed.GroundAhead)', () => {
  it('the switch is off as it comes, and with it off nothing is begun', () => {
    expect(ahead()).toMatch(/TAutoConsoleVariable<int32> CVarGroundAhead\(\s*TEXT\("tc\.Speed\.GroundAhead"\), 0,/);
    const begin = body(ahead(), '\nvoid GroundAhead::Begin()\n');
    expect(begin).toContain('if (Ahead || !IsRunningGame() || IsRunningCommandlet())');
    inOrder(begin, [
      'int32 Wish = CVarGroundAhead.GetValueOnGameThread();',
      'if (Wish == 0)\n\t{\n\t\treturn;\n\t}',
      'Variable->Set(',
      'Ahead = MakeShared<FAhead, ESPMode::ThreadSafe>();',
      'FCampaignMapData::ChartChoice();',
      'FilmLook::On();',
      'Start(All, &MakeEurope);',
      'Start(All, &MakeWorld);',
      'Start(All, &MakePatterns);',
      'TrueLand::Begin();',
    ]);
    // (nothing else begins anything: what is asked of an empty Ahead says no, or makes it here and now)
    expect(ahead().match(/\bStart\(All, /g)).toHaveLength(3);
    expect(ahead().match(/\bAhead = /g)).toHaveLength(1);
    for (const one of ['TakeData(FCampaignMapData& Out)', 'TakeTerrain(FCampaignTerrain& Out)', 'TakePaint(FCampaignGround& Out)', 'TakeWorld(FCampaignTerrain& OutTerrain, FCampaignGround& OutPaint)']) {
      expect(ahead()).toContain(`\nbool GroundAhead::${one}\n{\n\tif (!Ahead)\n\t{\n\t\treturn false;\n\t}\n`);
    }
    expect(body(ahead(), '\nvoid GroundAhead::Pattern(').trimEnd().endsWith('\tMake(Out);')).toBe(true);
    expect(body(ahead(), '\nUTexture2D* GroundAhead::Picture(').trimEnd().endsWith('return CampaignTextures::Create(Width, Height, Pixels, bColour, bTile, Name, bSharp);')).toBe(true);
  });

  it('it begins after the ship list has set the looks, and its threads go home before the module does', () => {
    const start = body(module(), 'virtual void StartupModule() override', '\n\t}\n');
    expect(start.trimEnd().endsWith('GroundAhead::Begin();')).toBe(true);
    inOrder(start, ['Release2Ship::Apply();', 'GroundAhead::Begin();']);
    expect(body(module(), 'virtual void ShutdownModule() override', '\n\t}\n')).toMatch(/\{\n\t\tGroundAhead::GoHome\(\);/);
    const home = body(ahead(), '\nvoid GroundAhead::GoHome()\n');
    inOrder(home, ['LetGo();', 'Thread.Wait();', 'Threads.Empty();']);
  });

  it('the painter\'s numbers come from the launch\'s words, and only the module\'s start writes those', () => {
    const files = (readdirSync(root, { recursive: true }) as string[]).filter((name) => /\.(h|cpp)$/.test(name));
    const writers = files.filter((name) => /FCommandLine::(Append|Set)\(/.test(readFileSync(`${root}/${name}`, 'utf8'))).map((name) => name.replace(/\\/g, '/')).sort();
    expect(writers).toEqual(['Release2Ship.cpp', 'TheaterCommand.cpp']);
  });

  it('Europe\'s ground, the world\'s and the patterns are asked of the same makers with the same numbers as the table asks', () => {
    const map = actor();
    const europe = body(ahead(), '\tvoid MakeEurope(FAhead& All)\n', '\n\t}\n');
    const world = body(ahead(), '\tvoid MakeWorld(FAhead& All)\n', '\n\t}\n');
    // (the table's own calls, each where the early piece is not taken)
    expect(map).toContain('if (!GroundAhead::TakeData(Data) && !Data.Load(Error))');
    expect(map).toContain('if (!GroundAhead::TakeTerrain(Terrain))\n\t{\n\t\tTerrain.Build(Data, CVarHeightsOnce.GetValueOnGameThread());\n\t}');
    expect(map).toContain('if (!GroundAhead::TakePaint(Paint))\n\t{\n\t\tPaint.Build(Data, Terrain, VerticalScale, CVarRiversNear.GetValueOnGameThread(), CVarSunMarch.GetValueOnGameThread());\n\t}');
    expect(map).toContain('if (!GroundAhead::TakeWorld(WorldTerrain, WorldPaint))\n\t{\n'
      + '\t\tWorldTerrain.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true, CVarHeightsOnce.GetValueOnGameThread());\n'
      + '\t\tWorldPaint.Build(Data, WorldTerrain, VerticalScale);\n'
      + '\t\tWorldJoin::Finish(Data, Paint, WorldTerrain, WorldPaint);\n\t}');
    // (and the early ones)
    inOrder(europe, ['All.Data.Load(Error, true)', 'All.DataRead.Say();', 'All.Terrain.Build(All.Data, All.Asked.HeightsOnce);',
      'All.Paint.Build(All.Data, All.Terrain, All.Asked.VerticalScale, All.Asked.RiversNear, All.Asked.SunMarch);', 'All.SeaPainted.Say();', 'All.EuropeDone.Say();']);
    inOrder(world, ['All.DataRead.Wait();', 'All.WorldTerrain.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true, All.Asked.HeightsOnce);',
      'All.WorldPaint.Build(Data, All.WorldTerrain, All.Asked.VerticalScale);', 'All.SeaPainted.Wait();', 'WorldJoin::Finish(Data, All.Sea, All.WorldTerrain, All.WorldPaint);', 'All.WorldDone.Say();']);
    // (of Europe's paint the world's last touch reads the sea alone, which is all it is given)
    const finish = body(readFileSync(`${root}/Campaign/CampaignWorldJoin.h`, 'utf8'), '\tinline void Finish(', '\n\t}\n');
    expect(new Set(finish.match(/(?<!World)Paint\.\w+/g))).toEqual(new Set(['Paint.Water', 'Paint.WaterNX', 'Paint.WaterNY', 'Paint.WaterStep']));
    // (each pattern the table asks for is one of those made ahead, in the same order)
    const asked = [...map.matchAll(/GroundAhead::Pattern\(&CampaignTextures::(\w+), Pixels\);/g)].map((one) => one[1]);
    const made = [...body(ahead(), 'void (*const Makers[])', '};').matchAll(/&CampaignTextures::(\w+)/g)].map((one) => one[1]);
    expect(asked).toHaveLength(6);
    expect(made).toEqual(asked);
  });

  it('every number the table hands to the makers is held against the one it was begun with', () => {
    // (a switch added to one of the makers' calls has to be added to FAsked, or an early ground made without it would be taken)
    const fields = [...body(readFileSync(`${root}/Campaign/GroundAhead.h`, 'utf8'), '\tstruct FAsked\n', '\n\t};').matchAll(/^\t\t\w+ (\w+) = /gm)].map((one) => one[1]).sort();
    expect(fields).toEqual(['HeightsOnce', 'RiversNear', 'SunMarch', 'VerticalScale']);
    const open = body(ahead(), '\nvoid GroundAhead::Open(');
    for (const field of fields) {
      expect(open).toContain(`Was.${field} != Asked.${field}`);
      expect(actor()).toContain(`\t\tAsked.${field} = `);
    }
    const begin = body(ahead(), '\nvoid GroundAhead::Begin()\n');
    for (const field of ['HeightsOnce', 'RiversNear', 'SunMarch']) {
      expect(begin).toContain(`Ahead->Asked.${field} = Held(TEXT("tc.Speed.${field}"));`);
      expect(actor()).toContain(`TEXT("tc.Speed.${field}"), 0,`);
    }
    // (the height scale is the one the actor comes with: 1, as FAsked's own)
    expect(readFileSync(`${root}/Campaign/CampaignMapActor.h`, 'utf8')).toMatch(/float VerticalScale = 1\.0f;/);
    expect(body(actor(), '\nbool ACampaignMapActor::BuildMap()\n')).toMatch(/GroundAhead::Open\(Asked\);[\s\S]*GroundAhead::TakeData\(Data\)[\s\S]*GroundAhead::TakeTerrain\(Terrain\)[\s\S]*GroundAhead::Close\(\);/);
  });

  it('what two sheets read when they are painted at once is made whole by the first who asks', () => {
    // (a static that is filled after it has been marked as read hands the second thread half a table)
    for (const name of ['CampaignGround', 'CampaignTerrain', 'CampaignClimate', 'CampaignWorldRivers']) {
      const source = readFileSync(`${root}/Campaign/${name}.cpp`, 'utf8');
      expect(source, name).not.toMatch(/static bool b(Looked|Read)\b/);
// (every other thing it keeps is a constant; a line that ends in "(...)" or opens a body is a function)
      const kept = source.split('\n').filter((line: string) => /^\s*static /.test(line) && !/^\s*static const(expr)? /.test(line) && !/\)( \{.*\})?$/.test(line));
      expect(kept, name).toEqual([]);
    }
  });

  it('the proof stands beside it, with stand-ins of its own', () => {
    for (const name of ['run.sh', 'pieces.py', 'ahead_proof.cpp', 'shim/CoreMinimal.h']) {
      expect(existsSync(`${tools}/${name}`), name).toBe(true);
    }
    const run = readFileSync(`${tools}/run.sh`, 'utf8');
    for (const word of ['-fsanitize=$Kind', 'for Kind in address thread', 'QUIT=1', 'SCALE=1.1', 'could not be read ahead']) {
      expect(run).toContain(word);
    }
  });
});
