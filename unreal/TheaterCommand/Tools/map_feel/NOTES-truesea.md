# A sea like the real one on the campaign map: what to run on the Mac (row `truesea`)

OFF as it comes. Brian has not picked it yet; the thread "Upgrade campaign map graphics" asks with a card and pictures drawn in the cloud. Until his pick is written here, flying it is only a trial, and the row stays false.
Not for the update of Saturday 26 December.

Content step, once, with the editor and the game closed: `Tools/build_content.sh` makes one new material, `M_SeaTrue`, because it is missing, and imports its two pictures, `T_MapSea` and `T_MapFoam` (from `Tools/true_sea`, to
`/Game/Campaign/Textures/Sea`). After a later change to it: `TC_REBUILD=M_SeaTrue`. No other material changed; `M_Sea`, `M_SeaSurf` and `M_Wake` stay as they are. No rules bundle. Look in that run's output for `M_SeaTrue was not built` and for
`Failed to compile Material`: either one keeps the row off. Without the material the old sea lies and the log says `True sea: ... M_SeaTrue is missing`.

What it does: the campaign map's water looks like the sea from a bomber. Real waves in three sizes lie across the wind that the flags and the smoke show, darker gusts run over them, crests break white here and there, shallow water is paler,
and surf breaks on the coasts the wind blows in on while the lee sides stay quiet. Before, the sea was one blue with pale blots and an even white line round every coast. From high up the waves lie down and most of the surf goes.
Ships' wakes are darker under their foam, as the old ones shone on dark water, and the foam has holes the sea shows through; every ship breaks water at her bows and along her side (numbers of `M_Wake` that the map sets, and the wake's
own shape: no content step). The paper map, the rings round a fleet, the fog over unseen sea, the storms, the mines and the rivers are as they were.

The switch is read once a launch: `-TheaterTrueSea` for on, `-TheaterTrueSea=0` for off, whatever the row says. Six short launches, about 11 minutes, straight after each other:

| | Steps | Words beside it | Looks |
|---|---|---|---|
| 1 | `truesea.steps.txt` | `-TheaterTrueSea` | the new sea |
| 2 | the same | `-TheaterTrueSea=0` | as it was |
| 3 | the same, 001 to 003 and 010 to 012 | the same as 2 | as it was |
| 4 | the same, 001 to 003 and 010 to 012 | `-TheaterTrueSea` | the new sea |
| 5 | the same, 001 to 005 | `-TheaterTrueSea -TheaterNight` | the new sea by moonlight |
| 6 | `truesea-world.steps.txt` | `-TheaterTrueSea -TheaterWorld` | the new sea on the whole world |

And the sea as a film, 24 pictures: `-TheaterTrueSea "-TheaterLook=@318,812:0.3" "-TheaterClip=24,0.15"`.
Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in, screen lit and unlocked.
The log of 1 must say `The campaign map's sea: dark water with the wind on it, and surf where it blows in`, that of 2 `even blue, a pale line round the land`.

## It goes off when
1. In 004, 005, 007 or 008 the sea is black, white, checkered or one flat colour, shows a picture that repeats in squares, or a line where one sheet of water meets the next.
2. In 004 or 006 a coast, a fleet, a flag, a sea's name, a ring or a trade lane is harder to find than in launch 2.
3. In 006 or in the film the water crawls like ants, flickers, or runs the other way than the flags fly.
4. In 009 a wake shines like a beam or is a solid white stripe, the foam at the bows is a blot broader than the ship, or the ships are harder to tell apart than in launch 2.
5. By night (launch 5) the sea is brighter than the land beside it, or the surf glows.
6. On the whole world (launch 6, 005 and 006) a line, a step or a change of the waves runs down the Gulf of Alaska, where the map's two ends meet.
7. The mean of launches 1 and 4 over 010 to 012 is more than 2 frames a second under the mean of 2 and 3, or any falls under 45. Its paint is longer than the old one's (508 steps for 307) but looks up fewer pictures (13 for 17),
   so its price can only be known on that Mac: these three are flown over water for it.

## If it is only a little off
Numbers can be tried without a build, on launch 1's line: `-TheaterTrueSeaLook=Sky:0.8` (darker water; 1.2 lighter), `Foam:0.8` (duller foam), `SurfHigh:0.3` (less surf from high up), `Shine:0.2` (less of the lamp in it),
`SkyNight:0.3` (darker by night). Several with commas between them. All of them stand in `Campaign/CampaignTrueSea.h`.

## Send back
Pictures 004 to 009 of launches 1 and 2, 004 and 005 of 5, 004 to 006 of 6 and the film (JPEG, 90), and the frame rates of 010 to 012 for launches 1 to 4 with the heat word at each start.

## Without the engine
`Tools/true_sea/run.sh` runs the real paint out of `Tools/build_content.py` as numbers: whitecaps on about half a hundredth of the open sea, surf on the windward coasts and not in the lee, no seam, no beat, the paper map as `M_Sea` draws it.
`Tools/sea_surf/run.sh` checks that `M_Sea` is as it was, node for node.
