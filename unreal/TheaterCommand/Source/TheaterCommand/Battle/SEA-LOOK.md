# What the MacBook Air showed of the sea battles, and what mends it (release 2, 25 December 2026)

Five faults seen in the pictures of the night of 24 to 25 December. None has a row on OPTIONS: each mends what is on already.
No material changed, so none has to be made again for them.

| Seen | Why | What mends it | To compare |
|---|---|---|---|
| Whitecaps like scraps of torn paper | Each was one oval in the foam picture, filled to a smooth outline, and all of one size: 64 % of its own oval was foam | `Battle/SeaCaps.{h,cpp}` paints another picture (1024 a side, 600 waves of many sizes over 160 m, some 0.1 s, once a battle): a bent, broken crest with a torn edge and streaks behind it, 32 % of its oval. `AAirStage::RoughCaps`, asked by `ASeaBattle::OpenFoam`. Air battles, Pearl Harbor and Midway keep theirs. Close by its points, 16 cm and more, are far wider than the screen's: enlarged and half torn they were smooth gray smears, so there the waves are made anew out of the ships' foam ("CapCrisp", `Capped` in `Battle/SeaFoamInk.inl`; needs `TC_REBUILD=M_StageSea`; an air battle's sea keeps 0) | `-TheaterSeaOldCaps` |
| A broken white line, ruled, on the water under a burning ship | The fire's lamp glinted on smooth water. The lamps' shine had been taken away only where a battle asked for few lamps | `FBattleEffects::SetLampShine(0)` over the sea (`AAirStage::BuildSea`, `StartTest`): the lamp lights the water, it does not mirror in it | none |
| British ships the color of sand | A sun of 5,800 K, the grade and the reddening air multiply: a grey turret in the sun stood at red over blue 1.47 | The sun over the sea battles is 6,500 K (`KeyWarmth`, `SeaDayCore.h`), which leaves about 1.3 on a turret in the sun and 1.17 on a hull | `-TheaterSeaWarmth=5800` as before, `=7000` greyer still |
| Gun smoke in round balls | SEA-BROADSIDE.md, "The old smoke" | the same | none |
| Anti-aircraft bursts in a row of round dots | SEA-BROADSIDE.md, "Anti-aircraft bursts" | the same | `-TheaterSeaOldFlakPuffs` |

Five more, seen in the pictures of the night's test flights by the project's film critic (25 December). No row and no
material here either.

| Seen | Why | What mends it | Where to look |
|---|---|---|---|
| Foam of ships behind drawn over the fire and the smoke of the ship beside the eye | One sheet holds every ship's foam, and the engine sorts see-through things by their middles | The oil, the marks and the foam lie on the water, so they are drawn before all that stands over it: `SetTranslucentSortPriority` -2 and -1 in `ASeaBattle::OpenOn` and `OpenOil` (all else on the sea has 0 or its own) | Any burning ship with others behind her |
| White water under the big guns like stacked paper | Flat sheets and flat patches of mist: pressed flat, the filmed smoke reads as paper or ice | SEA-BROADSIDE.md, "The sea" | A broadside from low down and from above |
| A surfaced submarine's stern under water | Her trim laid the casing 0.5 m over the still sea, and the finer model's casing is lower at its edges and aft | 1.2 m (`DeckAwash`, `ConvoyLooksCore.cpp`), and her pitch lifts neither end by more than 0.7 m (`InTheWater`, `SeaShow.cpp`) | Any convoy night: her side shows from bow to stern |
| Streaks of funnel smoke that begin in empty air | Which ships have a plume is chosen anew at every cut, and the clock leaps at some: a plume began there as a stub, and the one let go hung by itself | Behind a cut or a leap every plume is laid whole, with the smoke she made before (`Battle::PlumePast`), and those not chosen any more go with the cut (`PlumeGone`). Of a ship that has turned it hangs round her turn, as her wake lies (`Way`, 26 December 2026: until then it stood straight out astern of her, up to 280 m beside where her smoke would be). Without a cut both take three seconds | The first second of each picture of the two lines: smoke from every funnel, and none without one |
| Far tracers as thick pale sticks | A far one was a long faint line, and the Mac's picture, drawn smaller and put together from several frames, fills such a line up to one solid bar | A far one is a short burning point, as in the air battles (`battle-fx-sea-tracers.json`, `ship_far_px` and `ship_spark`); as many pieces as before | Samar's picture 10 (the battle from high up) |
| The smoke of a destroyer that burns from end to end: a string of separate black balls, and a few that hang alone in the sky (seen in a cloud drawing, 25 December) | Her puffs are a share of her length, and a wind of 7 to 11 m/s, which most battles have, carries them off faster than they swell | Her smoke swells with the wind, up to twice as wide, and what goes aloft thins out sooner: `wind_widen`, `wind_whole` and `wind_most` in the row `oil_fires.wall` (`battle-fx.json`). 88 % of the streak's outline is smoke, 75 % before; it paints up to 1.7 times as much. `"wind_widen": 0` is the old smoke, and needs no build. Burning carriers in air battles have it too, a third wider at the most: they are longer | A burning destroyer from the side, from 400 m and from 1 km |

The cloud's drawing (`Tools/fleet_sea/look`, with `stage=2`) shows the first and the last two of the upper table as the Mac does: `caps=3` the
new whitecaps, `caps=2` the old; look from 14, 60, 250 and 900 m up and in 4, 8 and 14 m/s of wind (`wind=`). `Tools/fleet_sea/caps_test.cpp`
holds the whitecaps' shapes. The color of a ship it does not show: only the Mac says.

On the Mac: Samar's pictures 05, 07 and 10, Two lines' 07 and 11, and the big battle of his own (command-big) from low down and
from high up.
