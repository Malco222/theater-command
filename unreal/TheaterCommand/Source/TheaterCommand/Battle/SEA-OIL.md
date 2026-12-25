# Oil on the water (row `seaoil`, `-TheaterSeaOil=1`)

Release 2, 25 December 2026. ON by the owner's words of that day on ships that go down: "Or oil slicks". It stays only if it passes the Mac's check below, else it goes OFF and the owner is told.

## What was wrong

- A ship holed by a torpedo or a heavy shell left clean water behind her. The show has kept each hole her oil runs out of since November (`SeaShow::OilLeak`), and nothing drew it.
- Where a ship went down lay a flat brown oval with a scalloped edge.

## What the game does with the row on

- Every hole of a torpedo, a heavy shell (300 mm and up) or a bomb close aboard lets oil out of the side it is in. Behind a ship that sails on, that is a dark band which spreads, wanders and thins, and drifts off down the wind. Where she lies still it is a pool round her. A trail goes after four minutes, as her wake's path does. When she goes down, her holes stop within some seconds and her slick takes over.
- A slick is drawn out in streaks by the wind: black where it is thick, brown where it thins, and round it a sheen that has no colour but takes the small waves away.
- Oil lies under foam, spray and smoke. In thick oil little of a wake's foam is left.
- A slick that burns is the kit's oil fire over it, as before (row `seafire`).

The code: `Battle/SeaOil.h` says where oil lies, how wide and how thick (`TrailOf`, `OvalOf`), and lays one net of points; `Battle/SeaOilInk.inl` is what the graphics chip does with it (`M_SeaOil`); `ASeaBattle::OpenOil` and `LayOil` put it on the stage's sea. Looks only: no rule and no recording reads any of it. Where the real water (row `realsea`) is drawn instead, nothing of this is, and that sea has its own slicks but no trails yet.

`M_SeaOil` is made when it is missing. After a change to `SeaOilInk.inl` or to `build_sea_oil` in `Tools/build_content.py` it needs `TC_REBUILD=M_SeaOil`. Without the material the row says so in the log and the brown ovals stay.

## What it costs

Counted over the eleven recorded battles: at the most 6,085 points a picture, when nineteen holes run at once. To lay it took the cloud machine half a millisecond on the mean of the big battles. The chip reads one picture three times at each point of oil on the screen, four times close to the eye.

## The tests

`Tools/fleet_sea/run.sh`: `scene_test` plays each recorded battle through the game's own `LayOil` and `LayFoam`. Oil lies at the stern of every holed ship under way and over every slick, nowhere without either, never goes from black to bare in one picture, also where she crosses her own trail, and never adds foam. `look` draws it: `oil=SIDE:ALONG:RATE:AGO` for holes, `slick=...` for slicks. `Tools/sea_waves/switches_scan.py` holds the word.

## On the Mac

Samar with the row on and with it off (`-TheaterR2Without=seaoil`). When the foam's own two flights are compared, both have the oil or neither has.

Right:
- a ship hit by a torpedo has a dark band behind her from the side that was hit, black near her and thinner astern, with ragged edges;
- a slick is dark, streaked down the wind, with smooth dull water at its rim, and its flames stand on it;
- foam, splashes and smoke go over it.

Wrong, and the row stays off:
- pale grey, pink or a rainbow; a hard edge, or the outline of an oval; a pattern of squares or stripes that repeats, above all from high up;
- oil over a ship's deck or over foam; oil that jumps, flickers or goes out at once;
- Samar under 45 frames a second, or more than 2 frames slower than with the row off.
