# The campaign map's softer fog of war: what to run on the Mac (row `softfog`)

One content step first, with the editor and the game closed: `Tools/build_content.sh` makes ONE new material, `M_MapShroud` (built because it is missing; no other material
changes, `Tools/sea_waves/graph_pin.py` says so). Commit the new `Content/Campaign/Materials/M_MapShroud.uasset` with the others. Then the C++ build. No import, no rules bundle.
Without the material nothing breaks: the log says "M_MapShroud is missing" and towns out of sight are only lighter, with no mist over them.

The row counts from the game's next start, so on and off are two launches. Six short launches, about 12 minutes, straight after each other:

| | Steps | Words | Fog |
|---|---|---|---|
| 1 | `softfog.steps.txt` | `-TheaterSoftFog` | soft |
| 2 | the same | `-TheaterSoftFog=0` | as it was (the pictures "before") |
| 3 | the same | `-TheaterSoftFog=0` | as it was |
| 4 | the same | `-TheaterSoftFog` | soft |
| 5 | `softfog-chart.steps.txt` | `-TheaterSoftFog -TheaterChart` | soft |
| 6 | the same | `-TheaterSoftFog=0 -TheaterChart` | as it was |

Beside the release 2 ship list with `filmmap` on, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in,
screen lit and unlocked. One more launch, 30 seconds, steps 001 to 005 with `-TheaterSoftFog -TheaterNight`: the night's fog must look as it does in the game today.
The log of 1 must say `The campaign map's soft fog of war: laid`, `islands of no province go with their nearest shore`, and nothing of a missing M_MapShroud.

The bright arrowhead in the North Sea (today's step 006 at Kent, with no fleet in hand and no chart open) was not the chart. It was the weather: in September 1939 the west lies under
a closed sky, whose edge at sea was counted in steps of the picture and so ended in ruled lines, with clear water between the British and the Dutch side. The same closed sky lay over
the fog and greyed Britain, France and the Low Countries once more. The row mends both. Its cost is once, at the start of a war and at each month's end: about 40 ms in the cloud where
the old way took 7 to 9.

## It stays off when
1. In 004 to 008 it cannot be told at a glance what is in view and what is under the fog.
2. In 004 a town's name, a tag, a badge or an army piece is harder to read than in launch 2 at the same step.
3. In 004 to 006 towns or trees under the fog look like pale stickers on darker ground, or are still near-black blocks.
4. In 004 to 006 of launch 5 it cannot be told which sea is searched, or the edge still shows a point or a ruled line.
   The same for 004 of launch 1: no bright arrowhead between East Anglia and Holland, and it must still be plain that the weather over the west is bad (rain, bands of mist, a dimmer ground).
5. Steps 009 to 011: the mean of launches 1 and 4 is more than 2 frames a second under the mean of 2 and 3, or any falls under 45. (Three sums more in the towns' and trees'
   material; a difference is not expected.) Also: the first time a fleet is taken in hand the map must not stop for longer than it does today.

If only the seas fail, or only the towns, say which: they are mended apart, and the row stays off until then.

## If it is only a little off
Numbers can be tried without a build, on launch 1's line: `-TheaterSoftFogLook=Mist:0.12,Stands:0.6` (towns darker, less mist), `Mist:0.28` (more mist), `DarkFilm:0.42` (unseen
ground darker), `Drain:0.1` (less colour in it), `SeaVeil:0.45` (thinner veil over the seas),
`SkyDim:0.6` (ground under a closed sky darker), `SkyFar:100` (the bad weather reaches further out to sea, more softly). All names are in Campaign/CampaignSoftFog.h.

## Send back
Pictures 004 to 008 of launches 1 and 2, 004 to 006 of 5 and 6, the night picture 004 or 005 (JPEG, 90), and the frame rates of 009 to 011 for launches 1 to 4 with the heat word at each start.
