# Oil on the water (row `seaoil`, `-TheaterSeaOil=1`)

Release 2, 25 December 2026. ON by the owner's words of that day on ships that go down: "Or oil slicks". It stays only if it passes the Mac's check below, else it goes OFF and the owner is told.

## What was wrong

- A ship holed by a torpedo or a heavy shell left clean water behind her. The show has kept each hole her oil runs out of since November (`SeaShow::OilLeak`), and nothing drew it.
- Where a ship went down lay a flat brown oval with a scalloped edge.
- The first oil of this row was a smooth face of a few long waves. On the detailed water it looked like a blurred stroke of paint, and the owner said so of its picture ("the oil doesnt look nearly as good as the water detail"). It never ran in the game.

## What the game does with the row on

- Every hole of a torpedo, a heavy shell (300 mm and up) or a bomb close aboard lets oil out of the side it is in. Behind a ship that sails on, that is a dark band which spreads, wanders and thins, and drifts off down the wind. Where she lies still it is a pool round her. A trail goes after four minutes, as her wake's path does. When she goes down, her holes stop within some seconds and her slick takes over.
- A slick is torn down the wind into patches, rags and threads: black where it is thick, brown where it thins and in the streaks the sea has beaten into it. Round it lies a thin silver skin that quiets the smallest ripples, with a faint breath of colour at its rim, near the eye only.
- The sea's own waves run on through all of it, and shine more there than on the water, for oil gives back twice as much sky.
- Oil lies under foam, spray and smoke. In thick oil little of a wake's foam is left.
- A slick that burns is the kit's oil fire over it, as before (row `seafire`).

The code: `Battle/SeaOil.h` says where oil lies, how wide and how thick (`TrailOf`, `OvalOf`), and lays one net of points; `Battle/SeaOilInk.inl` is what the graphics chip does with it (`M_SeaOil`); `ASeaBattle::OpenOil` and `LayOil` put it on the stage's sea. The waves in the oil are the water's own readings of its ripples, which `AAirStage::SameWaves` copies from the sea's material into the oil's, so none stops at the oil's edge. Looks only: no rule and no recording reads any of it. Where the real water (row `realsea`) is drawn instead, `ASeaBattle::LayRealSea` asks `SeaOil::Lay` for the same net and hands it to the wakes (`FleetWake::Scene::Oil`), which draw it into the water's own pictures: thick oil in the marks, sheen in the shapes. So the oil lies in the same places on both seas, and `FleetSeaInk.inl` paints it there.

`M_SeaOil` is made when it is missing. After a change to `SeaOilInk.inl` or to `build_sea_oil` in `Tools/build_content.py` it needs `TC_REBUILD=M_SeaOil`. Without the material the row says so in the log and the brown ovals stay.

## What it costs

Counted over the eleven recorded battles: at the most 6,085 points a picture, when nineteen holes run at once. To lay it took the cloud machine half a millisecond on the mean of the big battles. At each point of oil on the screen the chip reads the lace three times, four times close to the eye, and the sea's ripples six times, as the sea under it does. That is more than the first oil cost, so Samar's two flights below decide.

## The tests

`Tools/fleet_sea/run.sh`: `scene_test` plays each recorded battle through the game's own `LayOil` and `LayFoam`. Oil lies at the stern of every holed ship under way and over every slick, nowhere without either, never goes from black to bare in one picture, also where she crosses her own trail, and never adds foam. `look` draws it: `oil=SIDE:ALONG:RATE:AGO` for holes, `slick=...` for slicks. `Tools/sea_waves/switches_scan.py` holds the word.

## On the Mac

Samar with the row on and with it off (`-TheaterR2Without=seaoil`). When the foam's own two flights are compared, both have the oil or neither has.

Right:
- a ship hit by a torpedo has a dark band behind her from the side that was hit, black near her and thinner astern, with ragged edges;
- a slick is dark and torn, streaked down the wind, with a grey silver skin round it, and its flames stand on it;
- the sea's ripples and glints go on through the oil without a step at its edge, and move at the same pace;
- close by, a faint band of colour at the skin's rim;
- foam, splashes and smoke go over it.

Wrong, and the row stays off:
- pink, lilac or a rainbow that is seen from afar; a smooth black face without ripples; waves that jump at the oil's edge; a hard edge, or the outline of an oval; a pattern of squares or stripes that repeats, above all from high up;
- oil over a ship's deck or over foam; oil that jumps, flickers or goes out at once;
- Samar under 45 frames a second, or more than 2 frames slower than with the row off.
