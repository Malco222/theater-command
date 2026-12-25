# Shipyards, airfields, night fires and night rivers: what to look at on the Mac (no row of its own)

Four mends of what the Mac's own pictures of the night of 24 to 25 December 2026 showed (M1 to M6 of the visual check of that morning). Code only: no content step, no new picture, no material, no import, no rules bundle.

**1. A shipyard stood across a runway, Kent's airfield hung over the sea, one near Rome was half inside a hill** (`tc.Map.TrueSeats`, 1 as it comes; Campaign/CampaignTrueSeats.cpp). Each was set down by one point beside its town, whatever
lay there. Now each has a place of its own: the shipyard on its province's shore with its slips running into the water, the airfield on dry and level ground, clear of the town, the shipyard, the railways and the army's place, with a grass
bank down to the land round it. Trees, houses and names keep off both. Both are built finer and wear the towns' painted sheet. The aircraft on a field, its outline and the click on it go with it.
Back to the old: `tc.Map.TrueSeats 0`, or `-TheaterTrueSeats=0` for a launch.

**2. Slabs of town lay over the surf at Rome, houses stood in the sea at Maldonado.** A block that reaches over the water gets no floor and no terrace, only the houses that stand on land. It goes with the same switch.

**3. One fire turned the whole of Berlin a flat red by night, and its flames looked green** (`tc.Map.FireGlow`, 1 as it comes). Every face of the light was laid twice, once for each side, in a material that shows both sides (M_Glow), so it was
twice as strong as reckoned. Now it is laid once, bright and orange at the fire, and falls away fast. The flames are drawn redder by moonlight.

**4. By night the rivers were the palest thing on the land.** Their night colour was mixed for the bright map. Under the film look they are now a cold gleam, darker than the fields. It goes with `tc.Map.FireGlow` too.
Back to the old for 3 and 4: `tc.Map.FireGlow 0` (for a launch: `-TheaterSet=tc.Map.FireGlow=0`).

## Two launches, about 5 minutes

| | Steps | Words beside it |
|---|---|---|
| 1 | `mapmends.steps.txt` | `-TheaterWorld` |
| 2 | `mapmends-night.steps.txt` | `-TheaterWorld -TheaterNight "-TheaterBombedAt=Berlin:hard;Magdeburg"` |

What must show and what must not is written at each step. To price it, if there is time: launch 1 once more with `-TheaterTrueSeats=0`, and compare 010 and 011.

The log must say `Seats (tc.Map.TrueSeats): ... provinces' shipyards and airfields seated in ... ms` and `... shipyards and airfields stand, in ... points`.
On the whole world in September 1939 there are about 48 shipyards and 210 airfields. In the cloud all 2,199 that could ever stand took 2.6 seconds on one thread; the game does them on all of them and only for the works there are, so the line
should say well under a tenth of a second. Over a quarter of a second is worth telling the thread. Two new meshes, `Seats` and `SeatsFlat`, about 1,400 points for each thing; the old models of the same things are no longer drawn.

## It stays off when
1. An airfield or a shipyard hangs in the air, is cut by a hill, lies over water, a town, a railway or another one, or is gone from a province that had one (`-TheaterTrueSeats=0` shows where they were): `tc.Map.TrueSeats` to 0 in CampaignTrueSeats.cpp.
2. Aircraft stand beside their field instead of on it, or a click on an airfield no longer finds it: the same.
3. The map moves more than 2 frames a second slower in 010 or 011, or falls under 45: the same.
4. By night a burning city can no longer be found from high up (night step 006), or the rivers cannot be seen at all: `tc.Map.FireGlow` to 0 in CampaignMapActor.cpp.

## Not in it
Names that lie over each other or over an army's flag (M7), a river that ends in a field (M8), ships drawn across the beach at Maldonado, flags of Latvia and Lithuania one province out. Those come in the update after.

## Without the engine
`Tools/true_seats/run.sh` seats and builds every shipyard and airfield of both maps with the game's own files and looks for one over water, in a hill, on another or seen from behind. `Tools/big_works/run.sh`, `Tools/true_towns/run.sh` and
`Tools/true_land/run.sh` hold what they share with them.
