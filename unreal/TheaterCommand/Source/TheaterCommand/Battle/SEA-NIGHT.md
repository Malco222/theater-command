# Night battles at sea he commands (release 2, row `seanights`, ON by the owner's pick of 25 December for the update after 26 December's)

A night action is fought by one rule: nobody shoots at what he cannot see. The way to win it is to creep close with silent guns,
to stand where the moon does not show him, and to light the enemy up at the right moment.

## The rules (`src/battle/sea/sim.ts` lookOut, numbers and why in `data/battle/sea.json` night)

- About three in ten of the campaign's fleet actions without a carrier are fought by night (`share`; the zone and the month
  choose, `ticket.ts` byNight), with the switch on (campaign flag `seaNights`, set by `TC.seaNights(on)` or the Options line
  `seanightsrule`). `place.night` on the ticket is what makes a battle a night one; without it every battle is as before, to the byte.
- `place.night`: `moon` (the share lit, her height in degrees, her bearing in the field's radians) and `radar`, the sides whose guns
  find their range by it.
- A ship is made out by eye (2,600 to 3,600 m by her size), farther with the moon behind her, by her own gun flashes, by her fires, by
  radar at 4,800 m, or under a star shell. A crew that is found with no gun ready is shaken; the first salvos count for more.
- HOLD FIRE: `{do:'sea:holdFire',units,on}`. A silent ship keeps her radar silent too, so she finds the enemy about a minute later. Silent guns open
  by themselves at 1,400 m (`point`), when the enemy fires, and when a star shell of their own side bursts.
- STAR SHELL: `{do:'sea:star',units}`; reaches 5,400 m, flies 8 s, burns 45 s, every 90 s. The event is `sea:starshell`. It shows who fired it too.
- The computer bides its time in three battles of ten, and fires star shells of its own.
- `night.caught` [8, 3]: while a side that is found has not laid its guns yet, what hits it counts eightfold from near and threefold from far. Played by the tests with even fleets and no radar, a player who gives no order wins 36 in a hundred, and 67 who holds fire to 2,500 m; fired on first out of the dark, he still has 91 of 100 of his strength after a minute, and wins 27 with no order, 33 with everyone turned side-on.
- A beam stands on the ship's own searchlight, on the side she looks to (`Battle/ShipLamps.h`, places read off the models by `Tools/ship_openings/find_lamps.py`; `--check` holds the table to them), and leans and rides with her as she is drawn (`AAirStage::SearchlightAt`). Until 26 December it came from a place by her class, amidships and 12 to 28 m up: on most ships empty air between her funnels.
- A ship that breaks in two or blows up loses her current: her searchlight is out (`SeaNightCore`, bPower). A searchlight that looks into the camera has its glare up to 140 m before the lamp, or her own masts stand black in the middle of it.
- A lamp is shut while a ship of its own side stands in its light, and is not lit at all if one stands there already (`Night::StepBeams`, FirstIn).
  Until 26 December every fleet lit up its own ships for the enemy's guns: for 43 seconds of every 100 of a night battle one of them stood in a
  consort's beam, a white patch from near by. The beams burn for as long as before; about a quarter fewer at once.
- A ship in the light is as bright as in the sun and no brighter, however near the lamp and however many are on her (`LampLeft`): by the lamps' own
  candelas she had ten suns on her, and was a white shape without plates or men.
  On the ship the camera stands on (`Aboard`) it is held to half a day's sun: there a lamp square on a white lifeboat or a bulkhead was a
  blank white sheet over half the picture.
- A shaft thins out where it would be wide in the picture (`ShaftLeft`, by the lens): through a long one, a beam between the camera and the ship was a wall
  of haze.
- A shaft shines through patches of haze that drift by (`HazeAt`): alike all along its way it was a white band ruled over the horizon. A patch that
  the eye would see shorter than the shaft is wide is left out; along a beam that comes nearly at the camera they stood close together as upright bars.
- What that glare looks like: a small burning middle and two wide, faint glows (`Glares` in SeaNight.cpp; each falls off in five steps, `HaloOut` and `HaloLight` in the core: with one step half way out it read as a flat disc with a ring round it), none of them larger to the eye than a set angle, so a lamp close by is a dazzling lamp and never a white disc over a third of the picture, as it was. A ship between the lamp and the camera hides it, softly at her edge (`Night::InSight`: her hull and upper works as two boxes; not the ship that carries it, nor one the camera stands aboard).
- Filmed smoke by night keeps a quarter of its own colour (`Battle::SetSmokePaint`, `ASeaBattle::NightSmokePaint`): brown, gun smoke in the moonlight was a hedge.
- Smoke that has drifted off its fire gives back a tenth of the night's light (`Battle::SetSmokeNight`, `ASeaBattle::NightSmokeLight`): a burning
  ship's old smoke, pure black, was a hole with an edge cut in the moonlit clouds. Over the flames it stays black, and by day nothing changes.

## What the rules give (TC)

- `TC.customOffer({ sea: true, night: true })`: `sea.kinds`, by day and by night; a spec's `kind: 'day' | 'night'`. By night no carrier sails.
- The month's card at sea (`TC.endMonth()`'s `sea`) gains `light`: "A night action, with a half moon." and whose radar finds the range.
- `field.night` (for the desk; `battle-bridge.ts` seaBegin) and `look.night`, `look.light` (for the scene; `desk.ts`). They are written in two
  places: a new thing about the night has to go into both.
- A view's enemy unit carries `extra.unseen` while she is not made out, and his own `extra.holdsFire`. `sea.night`: the moon, `guns`, `held`, `star`,
  `inReach`, `sighted`, `hidden`, `near`, `met` (`SeaNightState`, src/battle/sea/types.ts).

## The desk and the screen (`SeaAdmiral*`)

Z holds the fire of the ships in hand (all of them, with none), again lets them fire; X fires a star shell. One line under the top bar
says how near the enemy is, and whether he has been seen. An enemy who is not made out has no tag, no card and no mark on the plot. N goes to the
first sight of the enemy, not the first gun. The opening card tells of the moon, and of the radar.

## The scene (`SeaBattle`, `SeaShow`, `SeaNight`, `SeaDayCore`)

- `ShipOut.bShown`: a ship that is not made out is not in the picture, nor her wake, smoke, flash, tracers or lamps.
- The light: `SeaDay::FilmNight` (`NightFilm`), a film's night and not the true, nearly black one, which stays under `-TheaterSeaDay=field`. The
  lens is 1.5 stops open and the moon dimmed by as much, so that flashes and fires glow. Without a moon the key light comes from the side: from
  straight above it makes white decks over black hulls. `-TheaterSeaNightFilm=key,sky,fill,stops,contrast` tries others.
- The key is the sun of the engine's sky, so the engine takes the air's share off it, wherever that is worked out: a moon 12 degrees up would
  land orange and at half its strength (AIR-SCENE.md's figures). `KeyLamp` is the tint with that share put back (`ShipSeaCore::AirLeaves`). And a
  lamp's colour is held in bytes, so `PaintOf` keeps it at 1 at the most and gives the rest to the lamp's intensity.
- Star shells and searchlights (`SeaNightCore` says who lights whom; `FSeaNight` draws) are dimmed for the open lens by `LensShare`.
  `-TheaterSeaNightBeam=lamp,shaft` tries others, `-TheaterSeaNightFight=0` takes the searchlights out of a night battle.
- The effects kit's fires and fireballs burn a few metres off the steel, so less of their lamps is left (`NightFires`, by
  `FBattleEffects::SetFireLampShare`): a burning bridge was a white patch at the star shells' share. A gun's flash keeps all of its light.
- A shaft of light is one strip through the lamp that faces the eye. It goes out before the point it runs away to, or it would stop there with a
  hard edge; an eye inside it sees the lamp, not the shaft; and one that sweeps past close by is let go, or it is a wall of haze cut by the
  first hull. `M_Glow` has no picture of its own, so a round light is a fan of points that falls off, never four corners.

## Tests

`tests/sea-night-r2.test.ts` (the rules), `Tools/sea_admiral/run.sh` (the desk by night), `Tools/sea_live/run.sh` (whole night battles through the scene's own code, and
the Mac's drive), `Tools/sea_waves/run_night_sky.sh` (light enough to play, every night), `Tools/sea_waves/run_night.sh` (who lights whom).
On the Mac: `-TheaterSeaLive=Tools/sea_live/mac/night.json -TheaterSeaLiveDrive=Tools/sea_live/mac/night.drive.txt` (eleven pictures). The
sky's materials have to be made again there first: `TC_REBUILD=M_SkyDome,M_NightSky`.
