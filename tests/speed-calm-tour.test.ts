// The calm tour after a month's end, and the eye's travel through the frames that lay the war (tc.Speed.SteadyGlide,
// 0 as it comes; 25 December 2026). Brian, 16 December: "right now its very choppy, clunky": the calm tour
// (tc.UI.SmoothMonth) eases the eye from stop to stop and home. The whole-game thread read in the Mac's logs of
// 24 December that each stop lays the whole war as it stood at that step in the frame that sends the eye on (some 0.4 s
// on the whole world) and the month's last picture in the frame that sends it home (0.6 s). The eye eases by what is
// left of its way times the frame's seconds times its rate: after such a frame that is the whole way in one step.
// Held here: the arithmetic of that cut and of the cure, from the game's own numbers; that the switch touches a calm
// travel only and is off as it comes; that a month can be ended "watched" in a flight (a plain end-month skips the
// watch); that the game's log lines and the reader's patterns are the same words; what the reader says of made-up
// flights; and that the piece flies by name only, the switch off and then on, and ends unmarked without a reading.
// @ts-ignore (node's own modules: the test reads the game's sources and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const src = `${root}/Source/TheaterCommand/Campaign`;
const tools = `${root}/Tools/speed_night`;
const read = (path: string): string => readFileSync(path, 'utf8');
const night = read(`${tools}/night-speed.sh`);
const speedCpp = read(`${src}/TheaterSpeed.cpp`);
const speedH = read(`${src}/TheaterSpeed.h`);
const eye = read(`${src}/CampaignCameraPawn.cpp`);
const player = read(`${src}/CampaignPlayerController.cpp`);
const stepper = read(`${src}/CampaignStepPlayer.cpp`);
const steps = read(`${tools}/month_wait/calm-tour.steps.txt`);
const fn = night.slice(night.indexOf('calmtour() {'), night.indexOf('\n# a land battle opened and left, five times'));
const piece = night.slice(night.indexOf('  speed-calmtour) if'), night.indexOf('  speed-launchtrim) if'));

/** The seconds a frame counts for on a calm travel, as TheaterSpeed::GlideStep has it. */
const cap = (): number => {
  const m = speedH.match(/constexpr float SteadyGlideStep = ([\d.]+)f \/ ([\d.]+)f;/);
  expect(m).not.toBeNull();
  return Number(m![1]) / Number(m![2]);
};
const tourRate = (): number => Number(player.match(/constexpr float SmoothTourGlide = ([\d.]+)f;/)![1]);
/** The share of the way left that the eye goes in one frame (FMath::VInterpTo: Dist * clamp(seconds * rate, 0, 1)). */
const step = (seconds: number, rate: number, steady: boolean): number => Math.min((steady ? Math.min(seconds, cap()) : seconds) * rate, 1);

/** A made-up flight's log: the tour's stops with the long frames after each, as the game writes them. */
function flown(steady: boolean, how: '' | 'notour' | 'hurry' | 'quiet' = ''): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 28, 4, 10, 0);
  let frame = 100;
  const line = (text: string, after = 16) => {
    at += after;
    frame = (frame + 1) % 1000;
    const d = new Date(at).toISOString();
    lines.push(`[${d.slice(0, 10).replace(/-/g, '.')}-${d.slice(11, 19).replace(/:/g, '.')}:${d.slice(20, 23)}][${String(frame).padStart(3)}]LogTheater: Display: ${text}`);
  };
  const stall = (ms: number) => line(`Calm travel: a frame of ${ms} ms fell in the eye's travel, and the eye went ${Math.round(100 * step(ms / 1000, tourRate(), steady))} hundredths of the way it had left in one step (tc.Speed.SteadyGlide ${steady ? 1 : 0})`, ms);
  const pace = how === 'hurry' ? 'in a hurry' : 'calmly';
  line('Steps: 9 steps to play from calm-tour.steps.txt');
  for (const stops of [[412, 380, 150], [398], [420, 405]]) {
    line('Speed: the rules took 15800 ms over endMonth', 16000);
    if (how === 'notour') continue;
    stops.forEach((ms, k) => {
      line(`Tour near him: stop ${k + 1} of ${stops.length} (${['USSR', 'UK', 'USA'][k]}), the war as it stood then laid and the eye sent on, ${pace}`, 2200);
      if (how === '') stall(ms);
      if (how === '' && k === 0) stall(156);
    });
    line(`Tour near him: over after ${stops.length} of ${stops.length} stops, the month's last picture laid and the eye sent home, ${pace}`, 2400);
    if (how === '') stall(589);
  }
  return `${lines.join('\n')}\n`;
}
function reader(logs: [string, string][]): { out: string; code: number } {
  const dir: string = mkdtempSync(join(tmpdir(), 'calmtour-'));
  const args = logs.map(([name, text], i) => {
    writeFileSync(join(dir, `${i}.log`), text);
    return `${name}=${join(dir, `${i}.log`)}`;
  });
  const ran = spawnSync('python3', ['-I', `${tools}/calmtour.py`, ...args], { encoding: 'utf8' });
  return { out: `${ran.stdout}${ran.stderr}`, code: ran.status as number };
}

describe('tc.Speed.SteadyGlide: a calm travel of the campaign eye is not eaten by a frame that stood still', () => {
  it('as it comes, a frame of 0.4 s is the whole way of the calm tour in one step; with the switch an eighth', () => {
    expect(tourRate()).toBe(3.75);
    expect(step(0.4, tourRate(), false)).toBe(1);
    expect(step(0.589, tourRate(), false)).toBe(1);
    expect(step(0.15, tourRate(), false)).toBeGreaterThan(0.5);
    expect(step(0.4, tourRate(), true)).toBeCloseTo(0.125, 6);
    expect(step(0.589, tourRate(), true)).toBeCloseTo(0.125, 6);
    // a frame at the Mac's usual pace counts for itself either way: the glide is the same glide
    expect(step(1 / 60, tourRate(), true)).toBe(step(1 / 60, tourRate(), false));
    expect(step(1 / 30, tourRate(), true)).toBeCloseTo(step(1 / 30, tourRate(), false), 6);
  });

  it('is off as it comes, and reaches a calm travel only', () => {
    expect(speedCpp).toMatch(/TEXT\("tc\.Speed\.SteadyGlide"\), 0,\s*\n\s*TEXT\("0 \(as it comes\)/);
    expect(speedCpp).toContain('return CVarSteadyGlide.GetValueOnGameThread() != 0 ? FMath::Min(DeltaSeconds, SteadyGlideStep) : DeltaSeconds;');
    expect(speedH).toMatch(/ \*   tc\.Speed\.SteadyGlide  0 \(default\)/);
    // the eye: the capped seconds only under a glide that was set (the tour, the way home, a moment at the front)
    const tick = eye.slice(eye.indexOf('void ACampaignCameraPawn::Tick('), eye.indexOf('void ACampaignCameraPawn::ApplyView()'));
    expect(tick).toMatch(/float Ease = DeltaSeconds;\s*if \(Glide > 0\.0f\)\s*\{[^}]*Ease = TheaterSpeed::GlideStep\(DeltaSeconds\);\s*\}/);
    expect(tick).toContain('Focus = FMath::VInterpTo(Focus, TargetFocus, Ease, Glide > 0.0f ? Glide : (bHurry ? 26.0f : 9.0f));');
    expect(tick).toContain('Zoom = FMath::FInterpTo(Zoom, TargetZoom, Ease, Glide > 0.0f ? Glide : (bHurry ? 20.0f : 8.0f));');
    // the player's own turning is his own, whatever the frame
    expect(tick).toContain('Yaw = FMath::FInterpTo(Yaw, TargetYaw, DeltaSeconds, 9.0f);');
    expect(tick).toContain('Tilt = FMath::FInterpTo(Tilt, TargetTilt, DeltaSeconds, 9.0f);');
    expect(tick.match(/\bEase\b/g)!.length).toBe(4);
  });

  it('gives the way home its second and a half of travel', () => {
    const at = player.indexOf('SmoothGlideUntil += DeltaTime - TheaterSpeed::GlideStep(DeltaTime);');
    expect(at).toBeGreaterThan(0);
    // (before the test that ends the calm way home, in the same tick)
    const ends = player.indexOf('if (SmoothGlideUntil > 0.0 && (FPlatformTime::Seconds() >= SmoothGlideUntil');
    expect(ends).toBeGreaterThan(at);
    expect(ends - at).toBeLessThan(200);
  });

  it('a month can be ended watched in a flight, and a plain end-month hurries as it always did', () => {
    expect(stepper).toContain('bMonthWatched = Step.Target.Equals(TEXT("watched"), ESearchCase::IgnoreCase);');
    expect(stepper).toContain('Player.StepThroughMonth(bMonthWatched);');
    expect(stepper).toMatch(/bMissing = bMute = [^\n]*;\n\tbMonthWatched = false;/);
    expect(read(`${src}/CampaignPlayerController.h`)).toContain('void StepThroughMonth(bool bLetTourPlay = false);');
    const through = player.slice(player.indexOf('void ACampaignPlayerController::StepThroughMonth(bool bLetTourPlay)'), player.indexOf('bool ACampaignPlayerController::RestoreCampaign'));
    // the questions and screens are answered either way; only the watch is left alone
    expect(through).toContain('AnswerEndAsk(false);');
    expect(through).toContain('DismissAnnouncement();');
    expect(through).toMatch(/else if \(bWatching && !bLetTourPlay\)\s*\{\s*SkipWatching\(\);/);
  });

  it('the step file ends three months watched in a war the folder holds', () => {
    const acts = steps.split('\n').filter((l) => l.trim() && !l.startsWith('#')).map((l) => l.split('\t'));
    expect(acts[0]).toEqual(['load', 'ger-1943-09-late-war.json', 'does']);
    expect(existsSync(`${tools}/month_wait/ger-1943-09-late-war.json.gz`)).toBe(true);
    const months = acts.filter((a) => a[0] === 'end-month');
    expect(months).toHaveLength(6);
    for (const m of months) expect(m[1]).toBe('watched');
    expect(acts.filter((a) => a[0] === 'close')).toHaveLength(3);
    for (const a of acts) expect(stepper).toContain(`Verb == TEXT("${a[0]}")`);
  });

  it('the game writes the lines the reader looks for, word for word', () => {
    const py = read(`${tools}/calmtour.py`);
    const pattern = (name: string): RegExp => new RegExp(py.match(new RegExp(`^${name} = re\\.compile\\(r'(.*)'\\)$`, 'm'))![1].replace(/\\'/g, "'"));
    const said = (source: string, start: string, values: (string | number)[]): string => {
      const text = source.match(new RegExp(`TEXT\\("(${start}[^"]*)"\\)`))![1];
      let k = 0;
      return text.replace(/%\.0f|%d|%s/g, () => String(values[k++]));
    };
    expect(said(player, 'Tour near him: stop', [2, 3, 'USSR', 'calmly'])).toMatch(pattern('STOP'));
    expect(said(player, 'Tour near him: over', [3, 3, 'in a hurry'])).toMatch(pattern('OVER'));
    expect(said(speedCpp, 'Calm travel: a frame', [412, 100, 0])).toMatch(pattern('STALL'));
    // and the made-up flights of this test are those words too
    expect(flown(false)).toContain(said(speedCpp, 'Calm travel: a frame', [412, 100, 0]));
    expect(flown(true)).toContain(said(player, 'Tour near him: stop', [1, 3, 'USSR', 'calmly']));
  });

  it('the reader: a cut as it comes, a glide with the switch', () => {
    const r = reader([['as it comes', flown(false)], ['with tc.Speed.SteadyGlide', flown(true)]]);
    expect(r.code).toBe(0);
    expect(r.out).toContain('as it comes: 3 months ended, 6 stops of the tour near him and 3 ways home, 9 of them calm; tc.Speed.SteadyGlide 0');
    expect(r.out).toContain('month 1, stop 1 of 3 (USSR): 412 ms and 100, then 156 ms and 59; 100 of its way gone as the table moved again: A CUT');
    expect(r.out).toContain('month 1, stop 3 of 3 (USA): 150 ms and 56; 56 of its way gone as the table moved again: A CUT');
    expect(r.out).toContain('== as it comes: THE CALM TOUR IS CUT: after 9 of 9 stops and ways home the eye went more than half its way in one step (the largest step 100 hundredths)');
    // with the switch: an eighth a long frame, two of them a quarter less a sixty-fourth
    expect(r.out).toMatch(/month 1, stop 1 of 3 \(USSR\): 412 ms and 1[23], then 156 ms and 1[23]; 2[2-4] of its way gone as the table moved again\n/);
    expect(r.out).toMatch(/== with tc\.Speed\.SteadyGlide: THE EYE GLIDES: no step over 50 hundredths of the way left \(the largest 1[23]\), after frames of up to 589 ms/);
    expect(r.out).toContain("the long frames after a stop or the tour's end: 12, median 401 ms, longest 589 ms");
  });

  it('the reader: no reading without the tour or without a calm stop, nothing to cure without a long frame', () => {
    const none = reader([['as it comes', flown(false, 'notour')]]);
    expect(none.out).toContain('NO READING: the log has no "Tour near him:" line');
    expect(none.code).toBe(1);
    const hurry = reader([['as it comes', flown(false, 'hurry')]]);
    expect(hurry.out).toContain('NO READING: no stop was calm');
    expect(hurry.code).toBe(1);
    const quiet = reader([['as it comes', flown(false, 'quiet')]]);
    expect(quiet.out).toContain("== as it comes: NOTHING TO CURE HERE: no frame over a tenth of a second fell in the eye's calm travel (9 stops and ways home)");
    expect(quiet.code).toBe(0);
  });

  it('the piece flies by name only: the same month twice, the switch off and then on', () => {
    const list = night.split('\n').find((l) => l.startsWith('[ $# -gt 0 ] || set -- '))!;
    expect(list).not.toContain('speed-calmtour');
    expect(night).toMatch(/#   speed-calmtour    9 min  BY NAME ONLY/);
    expect(fn).toContain('for w in 0 1; do');
    expect(fn.match(/fly "\$D\/tool\/timed\.sh"/g)).toHaveLength(1);
    expect(fn).toContain('fly "$D/tool/timed.sh" "$n-$w" 480 take "-TheaterSteps=$O/months/calm-tour.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.SteadyGlide=$w"');
    // the whole world as the month's own flight has it
    expect(night).toContain('take "-TheaterSteps=$O/months/month-wait.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar');
    // the saved war is unpacked for each launch and taken away again
    expect(fn).toContain('gunzip -c "$MONTHS/ger-1943-09-late-war.json.gz" > "$O/months/ger-1943-09-late-war.json"');
    expect(fn).toContain('rm -f "$O/months/ger-1943-09-late-war.json"');
  });

  it('the piece leaves itself out of a game without the switch or the watched month, and ends unmarked without a reading', () => {
    expect(piece).toContain('! has "tc.Speed.SteadyGlide" Campaign/TheaterSpeed.cpp || ! has \'"watched"\' Campaign/CampaignStepPlayer.cpp');
    expect(piece).toContain('once "$NOW$n" calmtour "$n"');
    expect(fn).toContain('case "$r" in *"NO READING"*)');
    expect(fn).toMatch(/NO READING"\*\) echo "[^"]*not marked[^"]*"; c=1;; esac/);
    expect(fn).toContain('[ ${#told[@]} = 2 ] || c=1');
    // what the gates ask for is in this tree's game
    expect(speedCpp).toContain('tc.Speed.SteadyGlide');
    expect(stepper).toContain('"watched"');
  });
});
