# A broadside true to life (release 2, row `seabroadside`, ON by the owner's choice of 24 December 2026, off again if the Mac shows it wrong or slow)

The owner, 24 December 2026: "For the battleships in the sea battles, should they rock back a little bit when after they
fire their main cannons or is that not realistic?" This page has the figures, what the game does with them, and where the
two differ. Launch word `-TheaterSeaBroadside=1`; it needs `-TheaterSeaFire=1`, whose moving smoke it is made of.

## The figures

| What | Figure | From |
|---|---|---|
| Does she slide sideways | No. On ice she would leave at under 6 inches a second; in water "a fraction of a millimeter" | [navweaps, tech 022](https://navweaps.com/index_tech/tech-022.php) |
| Does she lean | A little. Iowa's nine guns set her rolling at 0.82 degrees a second (56,314 tons, GM 2.34 m, inertia 6.33 million t m2) | [navalgazing](https://www.navalgazing.net/Did-Iowa-Move-Sideways-During-a-Broadside) |
| How far | About 1.8 degrees with no water to stop her, so 1 to 1.5 in the sea, some 3.5 s after the shot. Our sum from that rate: the page's own 5.7 degrees leaves gravity out of its last step, and navweaps says she does not heel at all | the two pages above |
| Aboard | "The deck slid to starboard, oscillated to port, leveled off handily, rode steady again" (nine 16-inch, 1941); the flame "seemed to lick the water for hundreds of yards" | [Time, 1941](https://time.com/archive/6786965/navy-biggest-roar-afloat) |
| Recoil, 16-inch | 47 inches (1.19 m): back in 0.43 s, out again in 0.90 | [navweaps](https://navweaps.com/Weapons/WNUS_16-50_mk7.php) |
| Recoil, others | 15-inch 46 inches, 8-inch 32 inches, 5-inch 15 inches | [15](https://navweaps.com/Weapons/WNBR_15-42_mk1.php), [8](https://navweaps.com/Weapons/WNUS_8-55_mk12-15.php), [5](https://navweaps.com/Weapons/WNUS_5-38_mk12.php) |
| One gun after another | 0.060 s between the guns of a turret, by delay coils, so that their shells do not disturb each other | [navweaps](https://navweaps.com/Weapons/WNUS_16-50_mk7.php) |
| Powder | 660 lb a 16-inch gun, 85 an 8-inch, 15 a 5-inch: a turret 900 kg, 116 and 14 | the gun pages above |
| The ball | A 16-inch blast is seen as a ball about 500 feet across, its middle 85 feet off her side; no two alike | [Iowa's broadside](https://www.eugeneleeslover.com/BATTLESHIPS/USS_Iowa_Broadside_Firing.php), [gun blast experiments](https://www.academia.edu/85290230/16_Inch_Gunblast_Experiments) |
| Why it burns | The gas catches fire again as it meets the air: a white and yellow ball, the largest and longest part of the flash | [muzzle flash](https://en.wikipedia.org/wiki/Muzzle_flash) |
| Brown smoke | The powders of the US and British big guns gave a large flash; those with less flash gave more smoke | [navalgazing](https://navalgazing.net/Powder-Part-4), [navweaps](https://www.navweaps.com/index_tech/tech-100.php) |
| The sea | The Navy's own caption of Iowa's broadside of 1 July 1984 points to the blast on the water. A dent "17 feet deep" is told too, but nobody measured it | [the photograph](https://ibiblio.org/hyperwar/OnlineLibrary/photos/images/dod/8505379c.htm) |
| At night | The flashes of her own 5-inch blinded a battleship's directors | [Naval History, 2011](https://www.usni.org/magazines/naval-history-magazine/2011/january/washington-wins-draw) |

Not found anywhere: how long the smoke hangs and how big it grows. Those, and how the white water looks second by second, are
judged from accounts of photographs and by eye.

## Where the truth differs from what the owner was told

- "Smaller ships a bit more": no. Reckoned the same way, a heavy cruiser and a destroyer lean about as much as a battleship
  (a degree or so) and only quicker.
- "Barrels slam back about 4 feet": true of the 16-inch. The game's finer models draw it as 1.0 to 1.9 m on battleships, 0.9 to
  1.0 on cruisers and 0.6 to 0.7 on destroyers, more than true on the smaller guns. Left as they are: from the camera's
  distance it cannot be told. Their time is mended (below).
- She leans; she never moves sideways.

## What the game does

| Piece | How | Where |
|---|---|---|
| The lean | A roll that each turret sets going by its share, away from its guns, and that dies away: a whole broadside 1.3 degrees on a battleship (3 s after), 1.1 on a cruiser, 0.9 on a destroyer (under 2 s), level within two rolls, never past 1.5 however her salvos fall. Real hulls roll on for longer: the damping is a choice | `SeaBroadside::Lean`, added to her heel in `LayAndSteer` |
| The guns | A battleship's back in 0.43 s and out in 0.90; turrets 0.05 to 0.07 s apart (0.09 to 0.22 without the switch), the guns of each a few hundredths | `SeaBroadside::Of`, `BackOf`; `gap_s` in the rows |
| The fire and its smoke | Each piece is fire first and cools, in 0.1 to 0.5 s, into the brown cloud it leaves, which rolls, goes with the wind and thins away in 28 to 45 s (a destroyer's 12 to 20). Reach by the cube root of a turret's powder: 62 m, 31, 14. The ball is 48 m thick, so three turrets' stand some 200 m along her side | `Battle::GunBlast`, `LayBlast` (`Effects/TheaterFxCore`), `Content/Effects/battle-fx-sea-broadside.json` |
| How the fire goes out | Through deep orange and rust into black, and the smoke pales only as it cools. Until 26 December the pale smoke showed from the first instant, and red light over it read as salmon pink for a fifth of a second after each salvo (`soot` in the block `muzzle.blast`; without it the old way, to the byte) | `Bit::FilmSoot`, `LayBlast` |
| The old smoke | On the MacBook Air (25 December) every salvo's smoke stood till its end as one or two round brown balls. Now its pieces are spread down the wind from the start, each is drawn out along it, pales and wears thin from a tenth of its life on (`thins`, `spreads`, `drawn`, `old` in the rows; without `thins` the old way, the same dice). Most of that pulling apart comes first (`bDriftFirst`): eased in, a cruiser seen from 220 m up still had one round clump by her for ten seconds | the same |
| The side guns' smoke | Rows `naval_side` and `naval_side_big`, one barrel at a time. Four big pieces a round stood close by as four round balls; since 26 December eight small, thin ones lie into each other from the muzzle out and tear from their first moments, gone in 5 to 9 s. A whole side firing covers the picture some two times over from 100 m | the same |
| The sea | Low, wide pieces of the filmed spray, taken from the middle of its film, stand in a fan under the muzzles, tear and fall back in 2 s (`sea_walls`). Until 26 December they were seven times as wide as a column of that height, and from 150 m the drops of the film were drawn out into streaks, like a sheet pulled over the water; now there are nearly twice as many, each half as wide, and it reads as spray. Each still stood on its own bright foot, a row of little trees along the ship; so the farther out in the fan, the wider, the thinner and the later in its film a piece is now, and its foot is under water (`sea_wall_late`, `sea_wall_far_wide`, `sea_wall_far_alpha`, `sea_wall_sunk`): one torn sheet. Before, sheets lay on the water under a skirt of mist, and on the Mac (25 December) they looked like stacked paper; without the filmed columns (`-TheaterSeaSplashFilm=0`) they still do that. On either sea: they ride what `SeaUpAt` says. The water's own files are not touched | the same |
| The light | The kit's lamp on her side, deck and near water, as bright as before and going down with the ball | `blast.lamp_s` |
| The camera | On the side she fires to, 1.4 of her lengths off, off her bow or her quarter by which leaves the fire clear and the smoke going away, 22 m up for a battleship. NOT under the switch: it stood on her other side, her hull before all of it | `SeaBroadside::EyeOf`, `EndOf`; `ShotEye`, `PlanShots` |

## Anti-aircraft bursts over the fleet

The same pictures had the bursts off Samar as a row of round dark dots, all alike. They are now of the filmed smoke, as in the
air battles (`Battle::FlakPuff`), by a row of their own, `Content/Effects/battle-fx-sea-flak.json`: black as it bursts, grey
after some ten seconds, pulled apart down the wind and torn, gone at 16 to 38 s, no two at once. Fewer pieces than the
painted ones (at Samar 983 at most, of 1474). `-TheaterSeaOldFlakPuffs` takes them away for a comparison. They belong to no
row on OPTIONS: they mend a fault of what is on already. `Tools/fleet_sea/look flak=AWAY:ASIDE:UP:AGE,...` draws them.

What it costs: half of what today's gun smoke covers of the picture, and under half its pieces, in a line of eight battleships and six
cruisers; far guns lay fewer, and all guns together 150 pieces a second at most (`most_a_second`). Each point of a filmed piece
costs the chip more than a plain one, so only Samar on the Mac says what it comes to.

Nothing in the battle reads any of it. The cloud test is `Tools/sea_broadside/run.sh`; its pictures come from
`Tools/fleet_sea/look` (`guns=`, `over=`, `ripple=`, `since=`).

## On the Mac

Samar with the row on and off (59 frames a second is what it has); the broadside's picture and the ten seconds after it in Samar
and Two lines, by day; one night action for the light. Look for: the ball going out inside a second, no hard line where smoke or
mist meets the sea or the ship, the white water lying on the waves and not over them, the lean only just seen.
