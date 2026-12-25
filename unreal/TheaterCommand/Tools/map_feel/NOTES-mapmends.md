# Shipyards, airfields, night fires, rivers and names: what to look at on the Mac (no row of its own)

Six mends of what the Mac's own pictures of the night of 24 to 25 December 2026 showed (M1 to M8 of the visual check of that morning). Code only: no content step, no new picture, no material, no import, no rules bundle.

**1. A shipyard stood across a runway, Kent's airfield hung over the sea, one near Rome was half inside a hill** (`tc.Map.TrueSeats`, 1 as it comes; Campaign/CampaignTrueSeats.cpp). Each was set down by one point beside its town, whatever
lay there. Now each has a place of its own: the shipyard on its province's shore with its slips running into the water, the airfield on dry and level ground, clear of the town, the shipyard, the railways and the army's place, with a grass
bank down to the land round it. Trees, houses and names keep off both. Both are built finer and wear the towns' painted sheet. The aircraft on a field, its outline and the click on it go with it.
Back to the old: `tc.Map.TrueSeats 0`, or `-TheaterTrueSeats=0` for a launch.

**2. Slabs of town lay over the surf at Rome, houses stood in the sea at Maldonado.** A block that reaches over the water gets no floor and no terrace, only the houses that stand on land. It goes with the same switch.

**3. One fire turned the whole of Berlin a flat red by night, and its flames looked green** (`tc.Map.FireGlow`, 1 as it comes). Every face of the light was laid twice, once for each side, in a material that shows both sides (M_Glow), so it was
twice as strong as reckoned. Now it is laid once, bright and orange at the fire, and falls away fast. The flames are drawn redder by moonlight.

**4. By night the rivers were the palest thing on the land.** Their night colour was mixed for the bright map. Under the film look they are now a cold gleam, darker than the fields. It goes with `tc.Map.FireGlow` too.
Back to the old for 3 and 4: `tc.Map.FireGlow 0` (for a launch: `-TheaterSet=tc.Map.FireGlow=0`).

**5. POLAND was lettered across the flags of its own armies, Bohemia across an army's men, Kent across its airfield's plate** (`tc.Map.NamesUnder`, 1 as it comes; Campaign/MapLetters.h, BuildWords, CampaignHUD.cpp's SMapLettering). The names are painted
by the screen over everything the table shows. Now a letter is cut round every army's flag in front of it, as if it lay on the ground. A province's name is set down off the places where armies stand, its own and its neighbours', off
the airfields and shipyards and off other names. Where a province has no such room, its name sinks back while an army stands on it. Of Europe's 375 names 178 lay where an army stands, now 17; on the whole world 506 of 1,692, now 56.
Back to the old: `tc.Map.NamesUnder 0`, or `-TheaterSet=tc.Map.NamesUnder=0` for a launch (the names are set down when the map is made).

**6. The Salado stopped in a field in sight of the sea, and the Uruguay was drawn on dry land beside its own estuary** (`tc.Map.RiverMouths`, 1 as it comes; Campaign/CampaignRiverMouths.cpp, MapRiverMouths.h). Two causes. The rules' last point of
a river often lies short of the shore, or of the river it runs into: 19 rivers in Europe and 170 on the whole world. They are carried on to it. And beyond Europe a river's last miles lay under the ground, since they were laid on the coarse sheet of
the world, which slopes down to the sea sooner than the fine one the eye sees: they are laid at the fine one's height. A river that ends in a swamp or a desert thins out. The Uruguay's last leg is drawn down the middle of its estuary.
Back to the old: `-TheaterSet=tc.Map.RiverMouths=0` for a launch (read when the land is laid).

## Two launches, about 6 minutes

| | Steps | Words beside it |
|---|---|---|
| 1 | `mapmends.steps.txt` | `-TheaterWorld` |
| 2 | `mapmends-night.steps.txt` | `-TheaterWorld -TheaterNight "-TheaterBombedAt=Berlin:hard;Magdeburg"` |

What must show and what must not is written at each step. To price it, if there is time: launch 1 once more with `-TheaterTrueSeats=0`, and compare 010 and 011.
Both ways back of 5 and 6 at one launch: `-TheaterSet=tc.Map.NamesUnder=0,tc.Map.RiverMouths=0`.

The log must say `Seats (tc.Map.TrueSeats): ... provinces' shipyards and airfields seated in ... ms` and `... shipyards and airfields stand, in ... points`.
On the whole world in September 1939 there are about 48 shipyards and 210 airfields. In the cloud all 2,199 that could ever stand took 2.6 seconds on one thread; the game does them on all of them and only for the works there are, so the line
should say well under a tenth of a second. Over a quarter of a second is worth telling the thread. Two new meshes, `Seats` and `SeatsFlat`, about 1,400 points for each thing; the old models of the same things are no longer drawn.
And it must say `River mouths (tc.Map.RiverMouths): carried on to the shore: ...; to the river they run into: ...; sinking into the ground: ...`. In the cloud that took 38 ms on the whole world on one thread and 5 ms in Europe, once a war.

## It stays off when
1. An airfield or a shipyard hangs in the air, is cut by a hill, lies over water, a town, a railway or another one, or is gone from a province that had one (`-TheaterTrueSeats=0` shows where they were): `tc.Map.TrueSeats` to 0 in CampaignTrueSeats.cpp.
2. Aircraft stand beside their field instead of on it, or a click on an airfield no longer finds it: the same.
3. The map moves more than 2 frames a second slower in 010 or 011, or falls under 45: the same.
4. Letters of a country's name flicker, vanish or leave scraps beside a flag (012), or a province's name lies outside its province (013, 014): `tc.Map.NamesUnder` to 0 in CampaignMapActor.cpp.
5. A river runs across a town or the open sea, doubles back, or hovers over the ground near a shore (015, 016): `tc.Map.RiverMouths` to 0 in CampaignRiverMouths.cpp.
6. By night a burning city can no longer be found from high up (night step 006), or the rivers cannot be seen at all: `tc.Map.FireGlow` to 0 in CampaignMapActor.cpp.

## Not in it
Ships drawn across the beach at Maldonado, flags of Latvia and Lithuania one province out. Those come in the update after.

## Without the engine
`Tools/true_seats/run.sh` seats and builds every shipyard and airfield of both maps with the game's own files and looks for one over water, in a hill, on another or seen from behind. `Tools/big_works/run.sh`, `Tools/true_towns/run.sh` and
`Tools/true_land/run.sh` hold what they share with them.
`Tools/map_names/run.sh` letters every province of both maps with the game's own BuildWords and counts the names on an army's place, on a work, on another name or off their own land; `Tools/river_mouths/run.sh` runs every river of both maps to
its end with the game's own file and looks for one that stops on dry land or runs through a town.
