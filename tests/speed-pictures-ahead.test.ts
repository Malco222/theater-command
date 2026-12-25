// The project's pictures made ready ahead (-TheaterPicturesAhead; speed thread, 25 December 2026): a plane's or a tank's
// paint is turned into the graphics chip's form the first time it is drawn on a Mac, and the picture on the screen stood
// 4.3 s for the first Wellington. One launch at the end of an update makes them all. Held here: that no player's launch has
// the word, that the launch ends by itself and leaves the disk room, and the night's piece. The Mac says whether it works.
// @ts-ignore (node's own module)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const source = (path: string): string => readFileSync(`${game}/Source/TheaterCommand/${path}`, 'utf8');
const ahead = source('Campaign/PicturesAhead.cpp');
const module = source('TheaterCommand.cpp');
const night: string = readFileSync(`${game}/Tools/speed_night/night-speed.sh`, 'utf8');

describe('the pictures made ready ahead', () => {
  it('does nothing without its word, and no list of the game hands the word out', () => {
    expect(ahead).toMatch(/if \(Clock\.IsValid\(\) \|\| !FParse::Param\(FCommandLine::Get\(\), TEXT\("TheaterPicturesAhead"\)\)\)\s*\{\s*return;/);
    expect(module).toContain('PicturesAhead::Start();');
    expect(module).toContain('PicturesAhead::Stop();');
    expect(source('Release2Ship.cpp')).not.toContain('PicturesAhead');
  });

  it('waits for each picture, lets the disk keep room, and ends the run by itself either way', () => {
    expect(ahead).toContain('FTextureCompilingManager::Get().FinishCompilation(One);');
    expect(ahead).toMatch(/constexpr int32 KeepFree = 1536;/);
    expect(ahead).toMatch(/if \(Free >= 0 && Free < KeepFree\)\s*\{\s*Finish\(/);
    expect(ahead.match(/Finish\(TEXT\(/g)).toHaveLength(2);
    expect(ahead).toContain('FPlatformMisc::RequestExit(false);');
  });

  it('is flown by its name only, twice, and the night reads the words the game writes', () => {
    const byDefault = night.split('\n').find((l) => l.startsWith('[ $# -gt 0 ] || set -- ')) ?? '';
    expect(byDefault).not.toBe('');
    expect(byDefault).not.toContain('speed-pictures');
    expect(night).toContain('speed-pictures) if has "TheaterPicturesAhead" Campaign/PicturesAhead.cpp; then once "$NOW$n" pictures "$n"');
    const piece = night.slice(night.indexOf('\npictures() {'), night.indexOf("\n# a land battle in Brian's own window"));
    // (the Play icon's own words: a picture run would take its own pictures and quit before this is done)
    expect(piece).toContain('plain -TheaterPicturesAhead');
    expect(piece).toContain('"Pictures ahead: .* ready in "');
    expect(ahead).toContain('TEXT("Pictures ahead: %s: %d of %d ready in %.1f s;');
    expect(piece).toContain('"Pictures ahead: .* took [0-9]+ ms"');
    expect(ahead).toContain('TEXT("Pictures ahead: %s took %.0f ms (%.0f by %.0f)")');
  });
});
