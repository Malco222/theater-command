// tc.Speed.ParkedSpread (the 3D game's campaign map): close to, each airfield in use shows its country's own fighters
// parked on it, made the first time they are wanted. As the eye came down by a country of many airfields, every field
// in reach was made in the one frame: 16 to 18 fields and 270 to 340 thousand points, a frame of 57 to 82 ms on the
// Mac's map logs of 23 December 2026. Now the fields owed their aircraft are made the nearest to the eye's point first
// while the frame's ms last, counted as the woods' turn counts (tests/speed-trees-even.test.ts), and a field still
// owed is left as it is: its aircraft begin to rise in the frame they are made. Held here: the rule on the Mac's
// figures, and that the 3D game's source is that rule, keeps the old way under the switch, and makes a picture wait.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const table = readFileSync(`${source}/Campaign/CampaignMapActor.cpp`, 'utf8');
const head = readFileSync(`${source}/Campaign/CampaignMapActor.h`, 'utf8');
const speed = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');

interface Field { away: number; makeMs: number; points: number; made: boolean; up: number }
const msAPointAfter = 0.00008; // (as ShowParkedPlanes has it)
const rise = 1 / 20; // (a frame's share of the third of a second the aircraft take to come up)

/** One frame of the rule: which fields are made, and every field with aircraft rises; a field still owed stays down. */
const frame = (fields: Field[], fieldsMs: number): { made: Field[]; coming: boolean } => {
  const owed = fields.filter((field) => !field.made).sort((a, b) => a.away - b.away);
  const made: Field[] = [];
  let clock = 0, after = 0, coming = false;
  for (const next of owed) {
    if (fieldsMs > 0 && made.length > 0 && clock + after >= fieldsMs) {
      coming = true;
      break;
    }
    next.made = true;
    made.push(next);
    clock += next.makeMs;
    after += next.points * msAPointAfter;
  }
  for (const field of fields) {
    if (field.made) field.up = Math.min(field.up + rise, 1);
  }
  return { made, coming };
};

// The Mac's figures: 18 fields in reach, each about 19 thousand points and 1.6 ms to make.
const fieldsOfTheLog = (): Field[] => Array.from({ length: 18 }, (_, k): Field => ({ away: (k * 7) % 18, makeMs: 1.6, points: 18850, made: false, up: 0 }));
const costOf = (made: Field[]): number => made.reduce((sum, field) => sum + field.makeMs + field.points * msAPointAfter, 0);

describe('the airfields\' parked aircraft, made a few fields a frame', () => {
  it('makes every field once, the nearest to the eye first, one always, and says while any is owed', () => {
    for (const fieldsMs of [0.1, 3, 6, 15]) {
      const fields = fieldsOfTheLog();
      const order: Field[] = [];
      for (let k = 0; k < 40; ++k) {
        const before = fields.filter((field) => !field.made).length;
        const { made, coming } = frame(fields, fieldsMs);
        expect(made.length).toBeGreaterThanOrEqual(before > 0 ? 1 : 0);
        expect(coming).toBe(fields.some((field) => !field.made));
        order.push(...made);
      }
      expect(order).toHaveLength(18);
      expect(order.map((field) => field.away)).toEqual([...order].map((field) => field.away).sort((a, b) => a - b));
    }
  });

  it('takes the Mac\'s frame from over 50 ms of work to under 8, and every field is up within half a second', () => {
    const atOnce = fieldsOfTheLog();
    expect(costOf(frame(atOnce, 0).made)).toBeGreaterThan(50); // (0: every field in the same frame, as before)
    const fields = fieldsOfTheLog();
    let frames = 0, worst = 0;
    while (fields.some((field) => field.up < 1) && frames < 100) {
      worst = Math.max(worst, costOf(frame(fields, 6).made));
      ++frames;
    }
    expect(worst).toBeLessThan(8);
    expect(frames).toBeLessThanOrEqual(30); // (a third of a second is 20 frames: the last field begins 9 frames after the first)
  });

  it('leaves a field that is owed as it is: its aircraft begin to rise in the frame they are made', () => {
    const fields = fieldsOfTheLog();
    frame(fields, 6);
    for (const field of fields) {
      expect(field.up).toBe(field.made ? rise : 0);
    }
  });

  it('is the rule in the 3D game\'s source, with the old way kept under the switch', () => {
    const a = table.indexOf('void ACampaignMapActor::ShowParkedPlanes(');
    expect(a).toBeGreaterThan(-1);
    const show = table.slice(a, table.indexOf('\n}\n', a));
    // The flag is put down before the function can leave early, or a picture would wait on fields that are gone.
    expect(show.indexOf('bParkedComing = false;')).toBeGreaterThan(-1);
    expect(show.indexOf('bParkedComing = false;')).toBeLessThan(show.indexOf('if (!AirSignMesh || ParkedFields.Num() == 0)'));
    expect(show).toContain('const double FieldsMs = TheaterSpeed::ParkedSpread();');
    expect(show).toContain('if (FieldsMs > 0.0 && bClose)');
    expect(show).toContain('if (Each.Mesh == INDEX_NONE && Away < 240.0 * 240.0)');
    expect(show).toContain('OwedFields.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });');
    expect(show).toContain('if (FieldsMade > 0 && (FPlatformTime::Seconds() - MakingBegan) * 1000.0 + After >= FieldsMs)');
    expect(show).toContain('After += MakePlanes(ParkedFields[Next.Value]) * MsAPointAfter;');
    expect(show).toContain('const double MsAPointAfter = 0.00008;');
    // A field still owed is passed over before anything of it is changed (its rise, whether it is shown).
    const owed = show.indexOf('if (bShow && Each.Mesh == INDEX_NONE && FieldsMs > 0.0)\n\t\t{\n\t\t\tcontinue;');
    expect(owed).toBeGreaterThan(-1);
    expect(owed).toBeLessThan(show.indexOf('const float UpWas = Each.Up;'));
    // With the switch at 0 the field is made in the loop, as before, by the same code.
    expect(show).toContain('if (bShow && Each.Mesh == INDEX_NONE)\n\t\t{\n\t\t\tMakePlanes(Each);\n\t\t}');
    expect(show.split('UTheaterStillMesh::Make(this, TEXT("ParkedPlanes"))')).toHaveLength(2); // (made in one place)
    expect(speed).toContain('TEXT("tc.Speed.ParkedSpread"), 6.0f,');
    expect(speed).toContain('double ParkedSpread()\n\t{\n\t\treturn FMath::Clamp(static_cast<double>(CVarParkedSpread.GetValueOnGameThread()), 0.0, 1000.0);\n\t}');
  });

  it('makes a picture and a look step wait for the fields still owed', () => {
    expect(head).toMatch(/bool AreFineSheetsComing\(\) const \{ return [^}]*\|\| bParkedComing; \}/);
    expect(head).toContain('bool bParkedComing = false;');
  });
});
