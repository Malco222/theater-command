# The sea battles' own warships on the campaign map: what to run on the Mac (row `trueships`)

ON as it comes, for the update after the one of Saturday 26 December. This one is not Brian's own pick: the project's coordinator chose it for him on 26 December 2026, 03:30Z, on his word not to wait for a yes, and he is told so in the morning.
If he says no, set the row to false. The terms are those of his other picks: it stays only if it looks right and the map moves as smoothly as now on the MacBook Air. If not, set the row to false and tell the thread "Upgrade campaign map graphics",
which tells Brian.

Content step, once, with the editor and the game closed: `Tools/build_content.sh` makes one new material, `M_WakeTrue`, because it is missing. It reads `T_MapFoam`, the picture `truesea` brought in, so `M_SeaTrue`'s step has to have been
run before or in the same run. After a later change to it: `TC_REBUILD=M_WakeTrue`. `M_Wake` and every other material stay as they are. No new model, no import, no rules bundle. Look in that run's output for `M_WakeTrue was not built` and for
`Failed to compile Material`: either one keeps the row off. Without the material the ships are the new ones and throw the old wakes, and the log says `M_WakeTrue is missing`.

What it does: the ships of every fleet at sea and in harbour are the warships of the sea battles (`Content/Models/Ships`, in their light form) instead of plain ones with bright cream decks. Navies that have ships of their own wear them:
battleships of Germany, Britain, America, Japan, France and Italy; cruisers of the same but France; destroyers of Germany, America and Japan; carriers of America and Japan; submarines of Germany and America. The others take the plain warship in
their navy's grey. Their decks are duller and darker, and they are shaded under the guns and round the bridge. The paint is clean: no rust and no dirt, as Brian picked for the sea battles on 24 December. Behind them the foam is torn, has holes
the sea shows through, and lies on the water while the ship runs on; that needs `truesea`, and on the old sea the old wakes are thrown. How many ships a fleet shows, where they lie, their flag, number, name and rings are as they were.

It should make the map lighter, not heavier: 198 test fleets of 33 countries come to 5.2 million triangles for 20.2 million today, since a carrier's fighters are no longer in the unit cards' finest form (4.0 million today with `tc.Speed.DeckPlanes`
1, which does the same for the old ships). That is counted in the cloud, not timed. What is new is reading: one file of 1 to 3.5 MB for each kind of ship and navy in sight, on threads of their own from the moment the war is laid; the plain ships
stand until all are there, and then one ship is made a frame.

`-TheaterTrueShips=0` takes it off for one launch, `-TheaterTrueShips` puts it on, whatever the row says. Four launches, about 9 minutes, straight after each other:

| | Steps | Words beside it | Looks |
|---|---|---|---|
| 1 | `trueships.steps.txt` | `-TheaterTrueShips` | the real warships |
| 2 | the same | `-TheaterTrueShips=0` | today's plain ones |
| 3 | the same, 001 to 003 and 012 to 014 | the same as 2 | today's plain ones |
| 4 | the same, 001 to 003 and 012 to 014 | `-TheaterTrueShips` | the real warships |

Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in, screen lit and unlocked. `tc.Speed.DeckPlanes` the same in all four, whichever way it then comes.
The log of 1 must hold a line `Map ships: Battleship:UK from Battleship_UK: ...` for each kind and navy in sight, and none of `cannot be read`, `has no list of places` or `M_WakeTrue is missing`.

And the carriers, once by hand or with any save of 1942 as America or Japan: `-TheaterTrueShips` and a look at a carrier close to; her aircraft stand on the deck, in rows, none over the side.

## It goes off when
1. In 004 or 011 a ship stands clear of the water or is sunk to her deck, lies sideways or backwards, wears another navy's paint, has holes in her side, or her aircraft stand beside or over the deck.
2. In 004 smoke starts beside the funnels, or a ship leans while she lies still.
3. In 005 or 006 the fleets are harder to find, or a battleship is harder to tell from a destroyer, than in launch 2.
4. In 008 the foam slides after the ship, crawls, flickers, stretches in the turn, or lies as a hard-edged white strip.
5. The map comes to stand more than half a second later at the start of the war than in launch 2, or the log shows a frame over 100 ms in the ten seconds after it that launch 2 has not.
6. The mean of launches 1 and 4 over 012 to 014 is more than 2 frames a second under the mean of 2 and 3, or any falls under 45.
If only the foam fails (4): put `M_WakeTrue` out of the way or tell the thread; the ships can stay with the old wakes.

## On OPTIONS
THE CAMPAIGN MAP's shelf would have held forty-one rows with this one, and forty are the most a page takes (`Campaign/CampaignOptionShelves.h`; a test holds it to that). The three rows of the raids (`trueraid`, `nightraid`, `flakring`) stand on THE AIR
now, so the map's shelf holds thirty-eight.

## Send back
Pictures 004 to 006, 008 and 011 of launches 1 and 2, the carrier's (JPEG, 90), the `Map ships:` lines, and the frame rates of 012 to 014 for launches 1 to 4 with the heat word at each start.

## Without the engine
`Tools/true_ships/run.sh` builds 198 fleets of 33 countries from the game's own code and models: every ship right way round, afloat, inside her place, her aircraft on the deck, no gap where the decks are cut; and it runs `M_WakeTrue` out of
`Tools/build_content.py` as numbers. `Tools/pieces_spread/run.sh` sails fleets with the torn foam: it stays where it was laid to the last point.
