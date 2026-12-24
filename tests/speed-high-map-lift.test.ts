// tc.Speed.HighMap (the 3D game's campaign map looked at from high up): the lift of what it lays.
//
// Over 14,000 the switch stops asking the graphics chip which models hide others, and over 16,000 the lamp throws no
// shadows; 1,500 under each height the setting is to come back as it stood. The lift only put a setting back while it
// still read as what had been laid, and compared that reading with the word laid ("0"). Unreal 5.8 reads a yes or no
// setting back as "false", so r.AllowOcclusionQueries never came back once the eye had been high: the Mac's logs of
// 23 December 2026 say "the eye 3944 over the table: r.AllowOcclusionQueries false". Held here: the lift compares with
// how the setting itself read once laid.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const speed = (): string => readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/TheaterSpeed.cpp', 'utf8');
/** One function's text: from its heading to the next line that closes a function. */
const body = (text: string, heading: string): string => {
  const from = text.indexOf(heading);
  expect(from).toBeGreaterThan(0);
  return text.slice(from, text.indexOf('\n\t}\n', from));
};

describe('what the high map lays comes back when the eye comes down', () => {
  it('the reading is taken from the setting itself, straight after it is laid', () => {
    const trim = body(speed(), 'void TrimHighMap(');
    expect(trim).toMatch(/Variable->Set\(Trim\.Trimmed, Trim\.By\);\s*Trim\.Reads = Variable->GetString\(\);/);
    expect(trim.match(/Trim\.Reads = /g)).toHaveLength(1);
  });

  it('the lift compares with that reading, never with the word laid', () => {
    const trim = body(speed(), 'void TrimHighMap(');
    expect(trim).toMatch(/Variable->GetString\(\) == Trim\.Reads\)\s*\{\s*Variable->Set\(\*Trim\.Was,/);
    expect(trim).not.toMatch(/GetString\(\) == Trim\.Trimmed/);
    // (and it still leaves alone a setting somebody set by hand or by -TheaterSet meanwhile)
    expect(trim).toMatch(/Rank <= static_cast<uint32>\(ECVF_SetByCode\) && Variable->GetString\(\) == Trim\.Reads/);
  });

  it('a yes or no setting is among those laid, which is why the word laid cannot be the measure', () => {
    const text = speed();
    expect(text).toMatch(/\{ TEXT\("r\.AllowOcclusionQueries"\), TEXT\("0"\), 1, 14000\.0 \}/);
    expect(text).toMatch(/FString Reads = FString\(\);/);
  });
});
