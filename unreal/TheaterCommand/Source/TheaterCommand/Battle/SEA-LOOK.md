# What the MacBook Air showed of the sea battles, and what mends it (release 2, 25 December 2026)

Five faults seen in the pictures of the night of 24 to 25 December. None has a row on OPTIONS: each mends what is on already.
No material changed, so none has to be made again for them.

| Seen | Why | What mends it | To compare |
|---|---|---|---|
| Whitecaps like scraps of torn paper | Each was one oval in the foam picture, filled to a smooth outline, and all of one size: 64 % of its own oval was foam | `Battle/SeaCaps.{h,cpp}` paints another picture (1024 a side, 600 waves of many sizes over 160 m, some 0.1 s, once a battle): a bent, broken crest with a torn edge and streaks behind it, 32 % of its oval. `AAirStage::RoughCaps`, asked by `ASeaBattle::OpenFoam`. Air battles, Pearl Harbor and Midway keep theirs | `-TheaterSeaOldCaps` |
| A broken white line, ruled, on the water under a burning ship | The fire's lamp glinted on smooth water. The lamps' shine had been taken away only where a battle asked for few lamps | `FBattleEffects::SetLampShine(0)` over the sea (`AAirStage::BuildSea`, `StartTest`): the lamp lights the water, it does not mirror in it | none |
| British ships the color of sand | A sun of 5,800 K, the grade and the reddening air multiply: a grey turret in the sun stood at red over blue 1.47 | The sun over the sea battles is 6,500 K (`KeyWarmth`, `SeaDayCore.h`), which leaves about 1.3 on a turret in the sun and 1.17 on a hull | `-TheaterSeaWarmth=5800` as before, `=7000` greyer still |
| Gun smoke in round balls | SEA-BROADSIDE.md, "The old smoke" | the same | none |
| Anti-aircraft bursts in a row of round dots | SEA-BROADSIDE.md, "Anti-aircraft bursts" | the same | `-TheaterSeaOldFlakPuffs` |

The cloud's drawing (`Tools/fleet_sea/look`, with `stage=2`) shows the first and the last two as the Mac does: `caps=3` the
new whitecaps, `caps=2` the old; look from 14, 60, 250 and 900 m up and in 4, 8 and 14 m/s of wind (`wind=`). `Tools/fleet_sea/caps_test.cpp`
holds the whitecaps' shapes. The color of a ship it does not show: only the Mac says.

On the Mac: Samar's pictures 05, 07 and 10, Two lines' 07 and 11, and the big battle of his own (command-big) from low down and
from high up.
