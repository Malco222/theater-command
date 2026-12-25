// The first bills of the graphics chip at sea and in the air (speed thread, 25 December 2026). Until then every billed
// flight on the MacBook Air, and every saving, was a land battle's. The Mac's sea and air flights of 24 December held 59 to
// 60 frames a second (Samar, Bremen, Midway, the B-17 raid) but for Pearl Harbor (55 in the middle, the slowest tenth 50),
// and a flight that holds 60 says 14.0 ms for the chip whatever its true load. Two pieces of night-speed.sh, flown BY
// NAME ONLY (the night's own list stays as it is): speed-gpu-samar and speed-gpu-oahu. Held here: their launch words are
// the night's own sea flight's and the air looks' flight's, they are billed through price() (the game's saved picture
// levels), the air one leaves itself out where the battle's file is missing, and a flight without men on a field says
// nothing of dressed men.
// @ts-ignore (node's own module: the test reads the script from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const night: string = readFileSync('unreal/TheaterCommand/Tools/speed_night/night-speed.sh', 'utf8');
const lines: string[] = night.split('\n');
const line = (start: string): string => lines.find((l: string) => l.startsWith(start)) ?? '';
const count = (text: string, piece: string): number => text.split(piece).length - 1;

describe('speed-gpu-samar and speed-gpu-oahu, the first bills at sea and in the air', () => {
  it('fly by name only: the night\'s own list is as it was', () => {
    const list: string[] = line('[ $# -gt 0 ] || set -- ').replace('[ $# -gt 0 ] || set -- ', '').trim().split(/\s+/);
    expect(list).toHaveLength(46);
    expect(list).not.toContain('speed-gpu-samar');
    expect(list).not.toContain('speed-gpu-oahu');
    expect(count(night, '\n  speed-gpu-samar) once "$NOW$n" seabill;;\n')).toBe(1);
    expect(count(night, '\n  speed-gpu-oahu) if [ -e "$P/Content/Data/AirBattles/oahu.json" ]; then once "$NOW$n" airbill; '
      + 'else out "$n" "this game has no Content/Data/AirBattles/oahu.json"; fi;;\n')).toBe(1);
    expect(night).toContain('#   speed-gpu-samar   4 min  BY NAME ONLY');
    expect(night).toContain('#   speed-gpu-oahu    9 min  BY NAME ONLY');
  });

  it('launch the sea battle and the raid as the night\'s own flights do, with the bill\'s words, through price()', () => {
    const sea = line('seabill() {');
    const air = line('airbill() {');
    expect(sea).toBe('seabill() { local G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=11000); '
      + 'price samar-gpu -TheaterSeaBattle=samar "-TheaterSeaBattleShots={OUT}" || return 1; billed samar-gpu; }');
    expect(air).toBe('airbill() { local G=(-csvGpuStats -csvCategories=VSM -csvCompression=0 -csvCaptureFrames=16000); '
      + 'price oahu-gpu -TheaterAirBattle=oahu "-TheaterAirBattleShots={OUT}" -TheaterAceTest=att:6:USA=6 -TheaterAirRideType=D3A || return 1; billed oahu-gpu; }');
    // (price() is what reads the game's saved picture levels and takes the CSV: both stand before these in the script)
    const price = lines.findIndex((l: string) => l.startsWith('price() {'));
    expect(price).toBeGreaterThan(-1);
    expect(lines.findIndex((l: string) => l.startsWith('seabill() {'))).toBeGreaterThan(price);
    expect(lines[price]).toContain('q="$(levels)"');
    expect(lines[price + 3]).toContain('fly "$D/tool/timed.sh" "$n" 660 take "${w[@]}"');
  });

  it('read the bill with gpubill.py, beside the script or in the night\'s tools, and only read', () => {
    const at = lines.findIndex((l: string) => l.startsWith('billed() {'));
    const billed = lines[at] + '\n' + lines[at + 1];
    expect(billed).toContain('b="$(dirname "$0")/gpubill.py"; [ -e "$b" ] || b="$D/tool/gpubill.py"; [ -e "$O/gpu/$1.csv" ] || return 1');
    expect(billed).toContain('python3 -I "$b" "$O/gpu/$1.csv" -t 10 | cut -c1-150 | head -23');
    expect(billed).not.toMatch(/\brm\b|\bmv\b|>\s*"/);
  });

  it('put a daytime flight\'s log aside under its prefix, as the land bills\'', () => {
    expect(night).toContain('for name in "$@"; do piece "$name"; aside "$name" vin-gpu tula-gpu samar-gpu oahu-gpu nor-trims; done');
  });

  it('say nothing of dressed men after a flight whose log has none', () => {
    const fly = lines.find((l: string) => l.includes('THE MEN WERE DRAWN UNDRESSED')) ?? '';
    expect(fly).toContain('elif grep -q "the men dressed in cloth" "$D/logs/$n.log" 2>/dev/null; then echo "    $n: the men dressed in cloth, as they should be"; fi');
    expect(fly).not.toContain('elif [ -e "$D/logs/$n.log" ]; then echo "    $n: the men dressed in cloth, as they should be"');
  });
});
