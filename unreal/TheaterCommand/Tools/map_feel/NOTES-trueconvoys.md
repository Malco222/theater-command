# Convoys and submarines on the campaign map: what to run on the Mac (row `trueconvoys`)

ON as it comes, for the update after the one of Saturday 26 December. This one is not Brian's own pick: the thread "Upgrade campaign map graphics" chose it for him on 26 December 2026, on his words "Don't wait on me for a yes" (02:49Z), "keep going" (11:39Z) and his wish of 14:08Z that day ("I feel like we have totally skipped the submarine aspect and I want that added to the game"). If he says no, set the row to false. The terms are those of his other picks: it stays only if it looks right and the map moves as smoothly as now on the MacBook Air. If not, set the row to false and tell that thread, which tells Brian.

Code only: no content step, no new picture, no material, no import, no `TC_REBUILD`, no rules bundle, nothing in the save. No rule reads any of it, and nothing the player does changes by it: what the month's submarines sink is the rules' own count, as before.

It needs `trueships` (the map's own ship models) and `truesmoke` (the billows, `M_FlakSmoke`). With either off the sea lanes are dotted lines, as they were.

What it does: on each of the two sides' sea lanes that is open or raided (the dotted lines the map draws already), convoys sail the way the goods go: four to nine merchant ships in two or three columns, freighters, tankers and now and then a troopship, with one to three destroyers around them, along the lane but off the coasts and round fleets and battles. A cut lane has none. Seen from high up there are none; from about 7,600 down they come in, at most four at once (`tc.Map.ConvoysMost`), those nearest the eye. The destroyers are of the country that holds the harbor the goods come to.
On a raided lane a submarine strikes now and then at a convoy that is looked at from close by: the white track of a torpedo, a merchant ship that burns and sinks, one or two destroyers that turn out and drop depth charges, and in one attack of three the submarine blown to the surface and sunk by gunfire. An attack lasts one to two minutes. It is drawn in the smoke's own mesh, and it is silent until the thread "Make battle sound feel real" has laid its sounds under it.

Checked in the cloud by `Tools/map_convoy/run.sh` (a minute): 3,000 attacks by themselves, then every lane of both maps from eleven heights and moments; no ship comes on land, leaps, turns on her heel or passes through another. It costs 0.05 to 0.15 ms a frame to move and as much to draw there, 8 draws more (28 at most) of about 50,000 points.

## Pictures: two launches, about 4 minutes each
Both with `-TheaterSteps=Tools/map_feel/trueconvoys.steps.txt -FilmCritic -FilmCriticStrip=12,8 -TheaterSet=tc.Map.ConvoyStrikes=2`:

| | Words beside it | Looks |
|---|---|---|
| 1 | `-TheaterTrueConvoys` | the Atlantic lane under attack, and a convoy in peace, new |
| 2 | `-TheaterTrueConvoys=0` | the same places, as they are: a dotted line on an empty sea |

`tc.Map.ConvoyStrikes` 2 is for pictures only: a convoy is wherever a lane is looked at from near by, and is attacked at once if the lane is raided. As the game comes it is 1.

## Speed: three launches, about 4 minutes, straight after each other, without the strips
A convoy under attack below the eye all the while, which is the dearest it gets. All with `-TheaterSteps=Tools/map_feel/trueconvoys.steps.txt -TheaterSet=tc.Map.ConvoyStrikes=2`:

| | Words beside it | Looks |
|---|---|---|
| 3 | `-TheaterTrueConvoys` | the convoy and the attack |
| 4 | `-TheaterTrueConvoys=0` | none |
| 5 | the same as 3 | |

Beside the release 2 ship list, `-TheaterShots=<a folder for each>`, `-TheaterScreenSize=medium`, `-TheaterSpeedLog`, Brian's window (1441 by 878), charger in, screen lit and unlocked.
The log says `Convoys (tc.Map.TrueConvoys): lane ...` for each lane once the map is up, and `Convoys: a submarine strikes at the convoy of lane ...` as an attack begins. If the second line is missing in launch 1, say so: then no attack was laid at that place.

## It goes off when
1. In the strips of 003 to 010 and 015 a ship lies on land, in another ship or in the air; leaps, slides sideways, sails stern first or turns on her heel; has no wake while she sails, or a wake that stands still behind her; or is gone or there from one frame to the next close by.
2. The torpedo's track misses the ship that blows up; a flame, a smoke or a white column is a square, a disc or a ball; white water stands over land; or the sinking ship is gone before the sea has closed over her.
3. The ships are so many or so large that they hide a fleet, a harbor's name or the lane's own dots.
4. The mean of 011 and 012 of launches 3 and 5 is more than 2 frames a second under launch 4, or any falls under 45.
5. The log shows a frame over 100 ms in launch 3 or 5 as a convoy comes in or an attack begins, that launch 4 has not.

If only the attacks do not look right, set `tc.Map.ConvoyStrikes` to 0 where it is made (CampaignConvoys.cpp) and leave the row on: then the convoys sail in peace.

## Send back
The strips of 003 to 010 and 015 of launch 1, the pictures of 003, 004 and 015 of launch 2 (JPEG, 90), the `Convoys` lines, and the frame rates of 011 and 012 of launches 3 to 5 with the heat word at each start.
