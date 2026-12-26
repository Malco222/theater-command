# Fleets that sail like ships on the campaign map: what to run on the Mac (rows `shipway`, `shipride`, `shipsmoke`)

ON as they come, by Brian's pick of 26 December 2026, 00:21Z ("Sail like real ships", on a card of the thread "Upgrade campaign map graphics", which showed him a clip drawn in the cloud), for the update after the one of Saturday
26 December. The terms: they stay only if they look right and the map moves as smoothly as now on the MacBook Air. If not, set the rows to false and tell that thread, which tells Brian. They were built in November and never flown; the
thread has fitted them to the map of December.

No content step of their own, no new material, no rules bundle.

- `shipway`: a fleet that is sent somewhere gathers way, turns in a curve no tighter than a ship can, and lays her wake along the water she has crossed; come to rest, that foam stays where it lies and is gone in two and a half seconds, while the shorter wake she lies with grows out from her. Before, she slid along straight lines with a straight wake pinned to her stern. A voyage takes about twice as long to watch (2.8 to 6.5 seconds for 1.4 to 3.6).
- `shipride`: each of her ships leans in the turn and rises and dips in the swell, while the eye is near (`tc.Map.ShipRideReach`, 3,000). On the sea of the row `truesea` (on by Brian's pick) every ship also breaks water at her bows and along her
  side, and the foam astern has holes the sea shows through: three numbers of `M_Wake` that the map sets at its start, and the wake's own shape. The material itself is unchanged, and without `shipride`, or on the old sea, all wakes are as they were.
- `shipsmoke`: smoke from her funnels, dark as she works up to speed, thin and pale as she lies still. With `truesmoke` on (as it comes) it is painted billows like the towns'; without, the soft grey plume of November.

`-TheaterShipWay`, `-TheaterShipRide` and `-TheaterShipSmoke` put them on for one launch, whatever the rows say; `-TheaterSet=tc.Map.ShipWay=0,tc.Map.ShipRide=0,tc.Map.ShipSmoke=0` (called "the three off" below) takes them off for one. Four launches, about 9 minutes, straight after each other:

| | Steps | Words beside it | Looks |
|---|---|---|---|
| 1 | `shipsail.steps.txt` | `-TheaterTrueSea -TheaterShipWay -TheaterShipRide -TheaterShipSmoke` | fleets that sail like ships |
| 2 | the same | `-TheaterTrueSea` and the three off | as they sail now, on the same sea |
| 3 | the same, 001 to 003 and 013 to 015 | the same as 2 | as they sail now |
| 4 | the same, 001 to 003 and 013 to 015 | the same as 1 | fleets that sail like ships |

If `truesea` has been turned down or taken off by then: the same four with `-TheaterTrueSea=0` in place of `-TheaterTrueSea`.
Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in, screen lit and unlocked.

## They go off when
1. `shipway`: in 007 or 011 the fleet stands on land, sails backwards or sideways, or her wake lies beside her instead of behind her; in 008 or 012 she is not where she was sent, or two wakes still lie behind her.
2. `shipride`: in 004 a ship stands clear of the water, lies under it, or leans while she lies still; or she has no shadow while the ships of launch 2 have one.
3. `shipsmoke`: in 004, 007 or 011 the smoke is grey discs or squares, starts beside the funnels, blows against the flags, or hides the ship under it so that her class cannot be told.
4. `shipride`: in 004 the foam at the bows is a white blot broader than the ship, or the wake is a solid white stripe.
5. The mean of launches 1 and 4 over 013 to 015 is more than 2 frames a second under the mean of 2 and 3, or any falls under 45. Then take `shipride` out first and fly 4 again: it gives every ship near the eye a model of her own to move.
Any one of the three can stay without the others.

## If it is only a little off
Numbers can be tried without a build: `-TheaterSet=tc.Map.ShipSmokeMuch=0.7` (thinner smoke), `tc.Map.ShipSmokeLong=0.7` (shorter), `tc.Map.ShipSwell=0.6` (calmer), `tc.Map.ShipHeel=0.6` (less lean), `tc.Map.ShipPace=0.8` (a quicker voyage). `-TheaterSet` reads one word: several go in it with commas between them.

## Send back
Pictures 004, 007, 008, 011 and 012 of launches 1 and 2 (JPEG, 90), and the frame rates of 013 to 015 for launches 1 to 4 with the heat word at each start.

## Without the engine
`Tools/ship_way/run.sh` (the course), `Tools/ship_ride/run.sh` (the lean and the swell) and `Tools/ship_smoke/run.sh` (the smoke, both ways of drawing it) check the game's own code in the cloud.
