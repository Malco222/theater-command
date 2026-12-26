// How long the placed eyes of the night's flights last. An eye is written <from>/<for>/<x>/<y>/..., and both of its times
// are seconds of the BATTLE: at the game's ordinary pace one of them lasts two real ones (LandBattleState.h, Life 2.0; the
// Mac's logs of 24 December: five battle seconds took 11.2 real ones, nine took 22.2). The limit of a launch, the turns of
// a timed run and the seconds between two stills are real ones. On 26 December nine launches turned out to be planned as
// if both were the same: each would have been stopped at its limit with its last eye open, an hour of the Mac's night for
// half a reading. The battle's clock also stands still 8 s after the fight is over, so an eye that is open then never ends.
// Held here: every eyes' word in night-speed.sh fits the limit of the launch it flies in with half a minute and more to
// spare, by the Mac's own pace; an eye word nobody has entered below fails; and the stills are counted in real seconds.
// @ts-ignore (node's own module: the test reads the night's script and the game's source from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const night: string = readFileSync('unreal/TheaterCommand/Tools/speed_night/night-speed.sh', 'utf8');
const state: string = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Battle/LandBattleState.h', 'utf8');

/** Each word that holds eyes, with the seconds its launch may last and how the script says so. */
const flights: Record<string, [limit: number, said: string]> = {
  SHELLSNOR: [480, 'fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandLive=$live" "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 "$word"'],
  SHELLSPRO: [480, 'fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandLive=$live" "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 "$word"'],
  FARNOR: [480, 'fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandLive=$live" "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 "$word"'],
  CROWNSNOR: [480, 'fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandLive=$live" "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 -TheaterR2With=farcrowns'],
  CROWNSPRO: [480, 'fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandLive=$live" "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 -TheaterR2With=farcrowns'],
  CROWNSVIN: [480, '480 take "-TheaterLandTicket=$TICKET" -TheaterLandSide=none "-TheaterLandEyes=$CROWNSVIN"'],
  FARTREESVIN: [480, 'fly "$D/tool/timed.sh" "$n" 480 take "$@" "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=24 -TheaterR2With=farcrowns -TheaterLandFarSolids'],
  WOODSVIN: [660, '660 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=24 -TheaterR2With=woodshade'],
  WOODSNOR: [660, '660 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=24 -TheaterR2With=woodshade'],
  CITYEYE: [480, '480 take "-TheaterLandTicket=$CITYTICKET" -TheaterLandSide=none "-TheaterLandEyes=$CITYEYE"'],
  CITYPARTSEYE: [480, '480 take "-TheaterLandTicket=$CITYTICKET" -TheaterLandSide=none "-TheaterLandEyes=$CITYPARTSEYE"'],
  MARKSEYE: [480, '480 take "-TheaterLandTicket=$TICKET" -TheaterLandSide=none "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 "-TheaterLookTime=base|hidden:tc.Speed.ProbeHide=$kinds"'],
  WALLSEYE: [480, '480 take "-TheaterLandTicket=$TICKET" -TheaterLandSide=none "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 "-TheaterLookTime=base|hidden:tc.Speed.ProbeHide=$kinds"'],
  LOOKSEYE: [480, '480 take "-TheaterLandTicket=$TICKET" -TheaterLandSide=none "-TheaterLandEyes=$LOOKSEYE"'],
  CORNEYES: [240, '240 take -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandSide=none "-TheaterLandScript={OUT}" "-TheaterLandEyes=$CORNEYES"'],
  PLAINVIN: [480, '480 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=60 -TheaterSet=tc.Speed.PlainMen=2'],
  PLAINNOR: [480, '480 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=60 -TheaterSet=tc.Speed.PlainMen=2'],
  PLAINRIDE: [420, '420 take -TheaterLandLive=normandy-1944 -TheaterLandSeed=11 -TheaterLandSide=none "-TheaterLandEyes=$PLAINRIDE"'],
  GRANDEYES: [480, '480 take -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandSide=none "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eyes"'],
  GRANDWORST: [480, '480 take -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandSide=none "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eyes"'],
  GRANDFIRES: [480, '480 take -TheaterLandLive=prokhorovka-1943 -TheaterLandSeed=17 -TheaterLandSide=none "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eyes"'],
  FASTEYES: [360, '360 take "-TheaterLandTicket=$O/fast/bryansk-1941-10.json" -TheaterLandSide=att -TheaterLandNoDeploy -TheaterLandAfterBreak=end "-TheaterLandEyes=$FASTEYES"'],
  BLADESEYES: [480, '480 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=24 -TheaterSet=tc.Speed.BladesNear=2'],
  CORNNEAREYES: [480, '480 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=24 -TheaterSet=tc.Speed.BladesNear=2'],
  BLADESLOOK: [300, '300 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=1 "-TheaterSet=tc.Speed.BladesNear=${way#*=}"'],
  CORNLOOK: [300, '300 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=1 "-TheaterSet=tc.Speed.BladesNear=${way#*=}"'],
  FALLRAINEYE: [420, '420 take "-TheaterLandTicket=$ticket" -TheaterLandSide=none "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=15'],
  FALLSNOWEYE: [420, '420 take "-TheaterLandTicket=$ticket" -TheaterLandSide=none "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=15'],
  SNOWEYES: [480, '480 take "-TheaterLandTicket=$ticket" -TheaterLandSide=none "-TheaterLandEyes=$SNOWEYES"'],
  BEETNOR: [420, '420 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=24 -TheaterR2With=beetrows'],
  BEETVIN: [420, '420 take "$@" -TheaterLandSide=none "-TheaterLandEyes=$eyes" -TheaterLandEyesEvery=24 -TheaterR2With=beetrows'],
  FARHOLESPRO: [560, 'farholes "$n" "$FARHOLESPRO" 560 -TheaterLandLive=prokhorovka-1943'],
  FARHOLESNOR: [500, 'farholes "$n" "$FARHOLESNOR" 500 -TheaterLandLive=normandy-1944'],
  FARHOLESRIDE: [420, 'farholeslook "$n" "$FARHOLESRIDE" 1 420 -TheaterLandLive=prokhorovka-1943'],
  FARHOLESSNOW: [480, 'farholeslook "$n" "$FARHOLESSNOW" 5 480 "-TheaterLandTicket='],
  FARHOLESCITY: [540, 'farholeslook "$n" "$FARHOLESCITY" 5 540 "-TheaterLandTicket='],
  FARHOLESDUSK: [420, 'farholeslook "$n" "$FARHOLESDUSK" 5 420 -TheaterLandLive=prokhorovka-1943'],
};
/** Words whose last eye is held on purpose until the engine's own table is written; tornstop ends those launches. */
const held = ['TORNPRO', 'TORNNOR', 'ONEDEPTHEYES'];

type Eye = { from: number; secs: number };
/** Every word of the script that holds placed eyes, each time it is set (the city's stands there three times). */
const words: Array<[string, Eye[]]> = [...night.matchAll(/(?:^|[;)] ?)([A-Z0-9]+)="((?:[\d.]+\/){8}[\d./,]+)"/gm)].map((m) => [
  m[1],
  m[2].split(',').map((e) => e.split('/').map(Number)).map(([from, secs]) => ({ from, secs })),
]);

/** Real seconds from the launch to the last eye's end, by the Mac's pace of 24 December. */
function lasts(eyes: Eye[]): number {
  let real = 30; // (from the start of the game to a running battle)
  let at = 0;
  for (const { from, secs } of eyes) {
    const gap = Math.max(from - at, 0);
    // (between two eyes the battle runs at four times its pace, some 1.9 battle seconds a real one, until 6 s before the
    // next; under an eye a battle second took 2.2 real ones, the frames' own waits among them)
    real += Math.max(gap - 6, 0) / 1.9 + Math.min(gap, 6) * 2 + secs * 2.2;
    at = from + secs;
  }
  return real + 4;
}

describe('the placed eyes of the night\'s flights last battle seconds, two real ones each', () => {
  it('is how the game counts them', () => {
    expect(state).toMatch(/double Life = 2\.0;/);
    expect(night).toContain("# AN EYE'S SECONDS ARE THE BATTLE'S");
    // (a 60 s eye from second 60 on: half a minute to start, some 40 s to get there, 132 s held)
    expect(lasts([{ from: 60, secs: 60 }])).toBeGreaterThan(200);
  });

  it('knows every word that holds eyes', () => {
    expect(words.length).toBeGreaterThanOrEqual(35);
    for (const [name] of words) expect(held.includes(name) || name in flights, `${name}: enter it above with its launch's limit`).toBe(true);
    for (const name of [...Object.keys(flights), ...held]) expect(words.some(([is]) => is === name), `${name} is no word of the script any more`).toBe(true);
  });

  it('gives each launch the time its eyes need, with half a minute and more to spare', () => {
    for (const [name, eyes] of words) {
      let free = 0;
      for (const { from, secs } of eyes) {
        // (one after another, none longer than the 180 s the game lets an eye last)
        expect(from, name).toBeGreaterThanOrEqual(free);
        expect(secs, name).toBeLessThanOrEqual(180);
        free = from + secs;
      }
      if (held.includes(name)) continue;
      const [limit, said] = flights[name];
      expect(night, `${name}: its launch`).toContain(said);
      expect(lasts(eyes), `${name}: its eyes need ${Math.round(lasts(eyes))} s of a launch stopped at ${limit}`).toBeLessThanOrEqual(limit - 35);
    }
  });

  it('counts the stills an eye takes in real seconds', () => {
    expect(night.match(/int\(\(2 \* \$2 - 0\.5\) \/ /g)!.length).toBeGreaterThanOrEqual(13);
    expect(night).not.toMatch(/int\(\(\$2 - 0\.5\) \//);
  });
});
