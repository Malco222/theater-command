# The sea battle filmed grand (row `seagrand`, `-TheaterSeaGrand=1`)

The owner, 25 December 2026: "i want the air battles to be grand and epic feeling", "do the same for land battles and sea
battles", "make it realistic and cinimatic feeling".

ON for the update of Saturday 26 December, the owner's choice of 25 December, 13:49Z: "Use the new movie camera" on the card
"Film the sea battles in your WW2 game like a movie?". It stays only if it looks right and battles stay smooth on his MacBook Air;
else it goes OFF and he is told. Off, every picture is the one of before, bit for bit (the film's eight test battles
were compared). No new material, nothing more to draw: it only stands, moves and lights the camera's picture differently.

## 1. The film camera's great shots (`SeaDirector`, `Director::bGrand`)

Only in the film view of a battle he commands (row `seacommand`), and in the film after its last blow.

| Shot | Where the camera is | When |
|---|---|---|
| Under her bow | In a small boat 3 m over the water, 14 m and a little off her side: she comes on and goes by like a wall | In place of the older passing shot |
| From her bridge | Made fast to her bridge wing on the side away from the blast, looking over her forward guns; it is the horizon that leans | As her guns are about to fire forward |
| Low broadside | 3 m over the water, a ship's length off, against a low sun where there is one | As her guns are about to fire |
| Near miss | 60 m and more off her bow, down on the water, off the shells' line | As a salvo is about to fall beside her |
| Down the line | 11 m up, 700 to 1,500 m off, a long lens (11 to 15.5 degrees, creeping in): of three lenses and five places to aim at, the one with the most ships whole and clear of each other, near ones large and the rest along the horizon, which stands in the lower third under the sky | In the quiet minutes |
| Rising | From 6 m up to over the masts, so that it ends with both fleets in the picture | In the quiet minutes |
| On the watch | From her bridge wing as above, on her sunlit side, while no gun is about to fire: her foredeck, her men and the enemy's quarter of the sky | In the quiet minutes |
| Sinking | Begins 4.5 m up, as the men in the water see her | A ship going down |

A battleship's first broadside of the battle is worth more to the camera than anything beside it, until one has been filmed.

Limits: no water nearer than about 25 m in the picture's lower edge (nearer, today's flat sea looks like paint: the water's
thread), never under 2 m; no jolt over 900 degrees a second squared; nothing seen from inside a ship.

The camera goes behind a torpedo or an aircraft only while there is a run left to go with and no ship lies in its way: begun all
but there, or as the torpedo left its own ship's side, the picture was given up in the frame it opened, four times in a tenth of a
second in one battle. A ship that blows up is not given up for another that steams between: her fire stands high over
any. And where a sinking ship swings across the
wind, so that her oil burns on the camera's side of her, the picture ends.

**Her sunlit side.** `Lit` only keeps the camera out of the sun's own quarter: with that alone a ship's dark side filled 45
seconds of 100 of the shots at one ship. So every way round her is weighed by the light on what he would see of her. `Sunny` asks
which side the sun is on: from her bridge, past her guns and in the low broadside there is none on her dark side at all (it filled
a third of the picture like a wall), but one: a black outline in front of a low sun's own light, the best pictures of the lot
(`Glows`). `Bright` asks how squarely it falls on her side and on her end, as much of each as shows: a sun that only grazes a hull
leaves it as black as one behind it, so then she is seen from ahead or astern, where it does fall on her. Black hulls on
grey were 16 seconds of 100 with `Sunny` alone, and are 7 now, over twelve battles (none in the pictures of ships that sink). Two pictures
that nothing asks for just then, under her bow and rising over the fleets, are laid aside where she is black. From behind an aircraft or a
torpedo the light does not choose the way in, but it chooses which of them: one that goes in on a ship's sunlit side is worth more.

**The horizon** leans with the ship whose deck the camera stands on, whole up to eight degrees, then less and less, and never past eleven
(`Upright`): a man aboard holds himself up too.

**From her bridge** he stands a tenth of her length behind the second of her forward turrets, by where they stand on her model
(`Seen::Great`, `AAirStage::Turrets`): with one share for every ship he stood level with that turret on Yamato, Iowa and Arizona, and had
an empty foredeck with the ends of its guns at the edge (found by the thread "Playtest sea battles"). There is no such picture where the
steel beside him lies in the shade: it is a third of the picture, and a black wall.

### Smoke in the way

Every picture of four battles drawn and looked at showed the camera's other fault: it knew where every hull stood and nothing of the
smoke. It filmed ships behind the brown cloud of their own salvo, or behind the smoke of a fire to windward, up to ten seconds on end.
`Battle/SeaVeils.h` tells it, from what the show itself tells: a cloud before the guns for 22 seconds after a salvo, the
band down the wind of a fire a hit has lit and of a ship afire, a screen being laid, the black column over the oil that burns
where a ship has gone down, until the battle ends, and a column of water for as long as it stands. A great ship under way has the veil
of her funnels astern. **A ship that goes down smokes herself**: for certain where she breaks, blows up or burns, one in two of
the others, and which of them do the stage says (`Seen::Alight`, `AAirStage::FiresOn`; without it each counts for half). Before that was
known a destroyer's last twelve seconds were filmed through her own black smoke from beginning to end, and no number showed it.
`Hides` says how much of a line of sight they take, 0 to 1. Of the twenty ways round a ship one is laid aside where more than half of
her is hidden, now or as far on as the shot is foreseen (for the picture of a hit two thirds, and of an end four fifths: there the smoke
is the picture), and one that is less hidden is worth more. A shot is left after a second behind smoke that hides nearly all of her,
unless it shows an end. A dive bomber goes down at a burning ship through her smoke, and behind it the picture was black (3 of 348
pictures of six battles): the camera goes with another, or with none, where smoke hides over 0.4 of her in either of the two moments.
Nor does it go down at a cruiser or a battleship whose guns fire within two and a half seconds: from above their cloud lies over all of
her. It is a sketch of the kit's smoke, not a copy: it errs on the side of a picture that is clear. Held against the smoke as the kit
draws it, puff by puff, over four battles, it misses one second in forty.

The oil beside a sinking ship burns only once her way is off her (`ShipOut::bLies`), so while she still runs on, that side of her
is as good as the other: she is seen from the sunny one. And a destroyer's going has one picture and her last another; before
that the same one could be shown three times while others went down unseen (`Ended`).

**The oil on the way she came.** A struck ship leaves burning oil astern of her too, lit by the show itself (`FxKind::OilFire`,
"burning"). The camera did not know of it, and in a night battle (0 0 att 613 SOV ITA) it filmed the last ten seconds of a cruiser
from right astern of her through that fire: flames from edge to edge, and no ship. `Air::Note` keeps it now with the rest. In 24 battles
by day the camera looked through such a fire for 8.0 of the 18.7 seconds there was one near a ship going down, and now for none.
Smoke is what an end looks like and costs a place little, so such a fire between the camera and her is weighed by itself (`Air::Flames`):
one battle more in sixty had 12 seconds of it.

**When the sea has closed over her** she hides nothing, burns no more and gives no measure to a picture, though the show counts her
end on for up to a minute yet (`Director::Above`, by `ShipOut::Under`, which the stage tells with `Show::HullUnder`). A test that does
not tell the show so films other ends than the game does: her men leave later, and her oil is lit later.

**A salvo that is called off.** A camera that waits for her guns waits for a salvo the scene has promised (`Ahead`); the battle
can still call it off, when her aim has gone down or she has turned away. It used to wait on to the end of its time beside silent
guns. Now it leaves her as soon as the promise is gone (`Take::bOff`), and where a ship's last is about to begin, goes to that
a little early rather than wait for it there.

While it does stay beside such silent guns, for the picture's shortest time, that is 2.9 seconds now and no longer the 4 or 5 of a
shot that got its broadside.

**Down the line** weighs a line by the ships of one side, hers. It used to count every ship in the picture alike, and often
showed one ship of her line with the other fleet as specks behind her. The others together count for a third of a ship now, and
a line that has not two of hers whole in the picture is none.

**Another ship that comes up.** Down on the water the camera is lifted over a ship that passes close, gently. In a battle that runs
eight times as fast one was upon it within a second and threw it up over her deck in one jerk. It leaves before that (`Lost`).

Six of the scene's fourteen columns of water are kept for what falls within 900 m of a camera that waits beside a ship under
fire (`SeaShow::ColumnRoom::Kept`); otherwise far destroyers' small shells used them all up and the great ones fell unseen.
In every other shot three are kept, room for one salvo: a column stands nine seconds, and the cut to such a ship comes only three
seconds before her shells do, so by then the fight elsewhere had often taken all fourteen (5 of 74 such shots showed no water; 1 now).

**Not her sister the same way.** While nothing is about to happen the film shows ships for their own sake: from under a bow, alongside,
rising, down the line. Two destroyers of one class shown so from the same side look like the same picture twice, 18 times in twelve
battles. It remembers its last forty pictures (`Director::Portraits`: the kind of picture, the kind of ship, the side she was seen from);
the same portrait among the last eight again is worth less than another kind, and where it comes all the same it is from another side of
her (`Again`).

The same holds since 26 December for the pictures that have a moment of their own. Of 1,400 shots in twenty-five battles 230 were an
earlier one over again (the same kind, the same sort of ship, from within 25 degrees of there and about as near), most of all the black
cruiser on the low sun's light as she fires, up to five times in a battle. Now a place loses by how near it is to the earlier one's, and
the third such picture in the last forty is worth ten less than the first (`Told`), so that it is her guns seen another way: 143 of
1,380. What happens to a ship, a hit or her end, is shown however often it happens, only from elsewhere. `film_test` holds it: three in
eleven at most. The light is behind a ship no oftener for it (259 seconds of 6,020, 235 of 5,950 before).

### Not the same battle twice

Sixty battles the test never saw, drawn by lot over places, sizes, sides and navies, showed what eight known ones had not: forty of
them began with the very same four pictures in the same order. So the film has an opening now (`Director::Open`): one of four ways for the sweep past the flagship, and
which three kinds of picture it would rather have next. Eight such are written down (`Openings`), and the battle picks one by what
it is, its ships and its sun, so that a battle played again opens as it did, but never the way the battle before it did in the same sitting.

| Way | The flagship is seen |
|---|---|
| 0 | from astern, beside her wake, and up past her masts to rest over her guns |
| 1 | from ahead: she comes on, and the camera rises by her bow |
| 2 | from 210 m up over the whole fleet, down to 9 m beside her on her sunlit side; it looks at her all the way |
| 3 | from low and close, along her whole side |

It is a wish and no order: a picture that is black, hidden or not to be had is passed over as ever, and what is worth much more comes
first. Over sixty battles the four ways come about 20, 14, 13 and 13 times, with some thirty different openings, the most frequent one six times.
Way 2 was first drawn over her masts from the other side; the pictures showed three seconds of empty sea and then a black ship against the
sun, so it comes down on the side the light falls on and keeps her in the middle.
`Tools/sea_director/run.sh` fails when one of the four ways is missing from its films, or fewer than five of eight battles open differently.
The quiet before the first gun is no longer for it: 21.8, 33.2 and 35.2 seconds of film (least, middle, most of sixty).

### The quiet minutes at the ships' own weight

Before the first shot the battle hurries at eight times its pace (`SeaAdmiral::Desk`, `Rush`), and at eight times a
battleship close by goes past like a speedboat. So while the film camera is rolling there, the ships move at their true pace
(`SeaLive::Action::Stroll`), and the time owed is made good all at once at the cut from one shot to the next
(`Action::RunOn`, `ASeaBattle::RunOnTo`; 90 battle seconds a leap at most, and what is owed beyond that is left for the next
cut: while it was forgiven, a cut to a bow that is about to strike a sea, where nothing can leap, cost him up to five seconds more). First contact comes no later than before, within
one shot's length. Nothing leaps inside a shot. After 24 seconds of film every further picture is a short one, five seconds or a
quicker rise: nobody is to wait longer for the battle. As soon as he takes the camera himself the hurry is the old one.

N (straight to the first gun) ends the film while it runs, so nothing is strolled or owed then; at the first gun the film is back
with a fresh shot. `Tools/sea_director` presses it in the middle of a filmed quiet: 149 battle seconds in 1.4.

### The chase at the ships' own weight

Once a fleet has broken off, the battle hurries at eight times its pace once more, for 150 battle seconds, unless he took the pace
in hand (CHASE THEM does it for him, at twice the pace): it is how a battle that he loses ends, every second one. Filmed so, battleships raced past
like speedboats, and no ship was seen going down, for a battle that fast shows no end (below). Now the film strolls there too
(`SeaAdmiral::Desk::Chases`), with the leaps at its cuts, and two things stop a leap short: a ship that is lost on the way (the
picture goes on two battle seconds before it), and the last moments of one that is going down already (`Director::Awaits`; of small
ships only the first one's). Its pictures are short: guns and shells their moment, a ship going down all of hers, anything else four and
a half seconds (`Director::Enough`). In 62 of the test films this ending took 30 seconds on average and 57 at most, for the 19 it took before.
`film_test` fails when the picture runs faster than the battle in a shot of the chase, when time leaps inside a shot, or when a leap goes past a ship that is lost.

N goes straight to the end of the battle from there, under the same dark as over the quiet; the line under the bar says so and is its
button (`Desk::Inner::Leap`, `bLeapEnd`).

### Among her men (row `seaaboard`, `-TheaterSeaAboard=1`, ON for the update after Saturday 26 December's by the owner's choice; only with `seagrand` and `deckcrew` ON)

Two more shots, for the living crews in their real clothes (`Battle/DECK-CREW.md`). The camera is made fast to the ship, so it
rolls with her and the men stand still in the picture while the sea tilts.

| Shot | Where the camera is | When |
|---|---|---|
| At a gun | 5 to 8 m off the side of a light gun, a little over the men's heads: the crew from the chest up and the gun out to its muzzle, their faces rather than their backs, the sun on them where it can be | While that gun fires at aircraft, and has for 0.4 to 1.1 seconds: a burst that has only just begun is often over with its third round, one that lasts is soon to end. How long it still lasts cannot be foretold: over 38,000 moments of twelve battles neither the plane's distance, nor its way, nor how much the gun had fired before said anything of it. It stays through the crew's rests between bursts, up to two seconds, and goes when the gun has been silent for longer (left after 0.6 seconds, two shots in five went just before the next burst). None at a gun whose plane is flying away, which would be silent within a second, nor at a crew in their own ship's shade |
| Over her side | 9 to 13 m off the high rail where her men come together, looking along it at them, the sea beyond where it can be | While men go over that rail from a ship going down; the first of a battle goes before nearly all else, as soon as one man jumps. Not at a rail that the sea will have reached within four seconds (`Director::Stays`): such a picture was gone after one or two. Nor at the rail of a ship that rolls over, once she lies more than 55 degrees to a side: the camera stands off her side as she is headed, for her own starboard turns round as she rolls and threw it across her |

`SeaDirector` chooses the moment, `Battle/SeaAboard` the place. A gun's shield stands half a metre from the faces behind it, too
fine a thing for the half-metre heights of her decks (`ShipDecks`), and half of the places those heights allowed looked at steel.
So `Tools/sea_aboard/bake.sh` tries 192 places at every gun of every ship against her finest model, triangle by triangle, and
writes the best of them into `Content/Data/SeaAboard.json`: how many faces each shows, and what the picture is worth. Faces alone
are not enough: places chosen by them had a shield across half the picture, or cut the muzzle and its flash off at the edge,
which only drawing them showed. So steel close before the camera counts against a place, the muzzle in the picture and open sea
or sky behind the men count for it.

Her rails likewise. Her men come together at a rail in two or three crowds, with long empty stretches between, so the bake sends
six crews there by the game's own rules (`ShipCrew::Crew::Lose`), a dozen men of each over the side already, and keeps the places
that see the crowds from near: about twelve men; one at 9 m counts four times one at 18. Which rail fills differs from crew to
crew all the same, so in the battle the men who stand there at that moment are counted (`AAirStage::CrewAtRail`): no picture of
a rail with fewer than three, and the fuller one first. Besides, in the battle the place is chosen for its worth, for the sun, and
for being near her waist, where most of those who go over do so (`SeaShow`, `SeaAboard::RailWorth`): without that a film of a
destroyer had long moments with nobody jumping. The bake keeps ten of a rail's fourteen places by the same rule, and the other
four for their worth alone: when it chose all by worth, a German destroyer's lay near the stern, every one, and her men jumped
out of the picture. Places within 10 m of where she was struck hard are left out, since her men keep away from there too
(`ShipCrew::Fleet::Burns`).

**Run `bake.sh` again after a finest model, a crew's file (`Content/Models/Ships/Crew`) or the way crews leave a ship has
changed**, or a gun's file (`Content/Models/Ships/Mounts`) (a minute and a half): a model with other points gets no shots aboard until then, a crew that has moved gets wrong
ones. `bake.sh check` says whether the file is old.

Which men are a gun's own, her crew's file says (`ShipCrew::Post::Gun`). There is no such shot while the ship is not yet drawn
in her nearest form, is torn in two, or has fewer than two of a gun's men left at it (`AAirStage::CrewAtGun`); 53 of the 613
light guns with a crew have no place that is worth it, nor have the submarines' rails but the American one's. Among her men the camera may
stand nearer than elsewhere (4 m and more from a face): the sailors' thread found that their clothes hold up from there. Without
that row a sailor stays 12 m off.

**The men who go over her side** are soon gone, so they do not wait. While they jump the camera no longer stays with a ship on her
way because something may happen soon; and from her own sinking, seen from a way off, it cuts to that rail once that picture
has stood its shortest time, if enough of them are still to go (`Show::Leavers`: four seconds' worth, one and a half men a second).

### At a gun that turns (row `seagunsturn`, `Battle/ShipGunMounts`)

With that row a gun seldom points the way it was built: of 6,900 bursts in six battles two in three were more than 30 degrees
round from it, and one filmed gun in four would have pointed into the camera. So the bake turns every such gun, with its shield
and its men, by 30 degrees at a time (12 ways) and keeps up to eight places for each, one from every way round. On all 44 ships 98
in 100 of the turned guns the test asks for have one. Then:

- **Where its men are** the crew's own rule says (`ShipCrew::StoodBy`, page `DECK-CREW.md`), in the bake as in the battle: those on
  the gun's platform go round with it, the gunner at the shoulder rests follows and crouches as the barrel rises, the loaders walk
  after it, and a man without room waits at the end of his ground. A gun whose gunner has no room to follow it is not filmed (32 of
  the test's 2,812). In the battle the stage tells where each man's head is that moment (`AAirStage::CrewStandsAtGun`,
  `SeaAboard::Her::Heads`), a loader who is still on his way too, and the camera looks after those.

- **Which place.** The scene tells what each gun fires at (`Men::Fires`), and how that moves. The place is one of those for the
  turn nearest to where the gun will lie, and not one the barrel comes within 26 degrees of in the next 3.5 seconds.
- **In the first picture** the gun lies on its plane and its men are at it. The stage turns only the 20 guns nearest the eye, and
  chooses a ship's form and draws her crew by where the camera was a picture ago, so a cut used to open on her plain form, with
  nobody aboard and every gun as built. `ASeaBattle::LiveCut` has it all shown again from the new place (`AAirStage::CutTo`), and
  the filmed gun put on its aim at once (`ShipGunMounts::Settle`).
- **While it lasts** the camera stays where it is, looks after the men and the gun as they go round (`Aboard::Holds`: a third of a
  second behind, so that it is a hand that turns it) and widens its lens where they need it. If the barrel comes within 20 degrees
  of it, it cuts. In six battles (15 such shots, the guns up to 95 degrees round as they open) none came nearer than 39.

Off, or on a ship without a measured file (`Content/Models/Ships/Mounts`), the guns stand as built and all is as before.

### To her very end (row `seaepic`, `-TheaterSeaEpic=1`, ON for the update after Saturday 26 December's; only with `seagrand` ON)

Eight whole battles, watched as section 1 films them, fell short in one way above all: the camera left a sinking ship after a few
seconds, while she had only begun to lean, and a magazine was seen from so near that most of it was out of the picture. Five shots
more (`Director::bEpic`); without the row not one picture of a battle changes (29 films, byte for byte).

- **Going under** (`LastOf`): from a boat that lies still, 4 m over the water among her people, as she rears up, rolls over or
  slides down, until the sea has closed over her and her last air has come up. A ship that went down unseen makes the next one's end worth
  more. A battleship, a cruiser and a carrier get two such
  pictures where there is time, a destroyer one, and never one destroyer straight after another; the third destroyer to go in a
  battle, and those after her, give way to other pictures.
- **Blowing up** (`Blast`): from low on the water, 560 to 1,500 m off (5.4 times her length), so that the column of fire and the
  cloud, one and a half times her length high within seconds, stand whole in it. It cuts in at once, whatever else is on. No other ship
  may cover her as it begins, in the middle or as it ends: of 57 explosions 4 seemed to be another ship's (found and mended by the thread
  "Playtest sea battles").
- **Past her guns** (`Shoulder`): a long glass behind a ship and a little to one side of her line of fire. She fills half the
  picture and fires; the one she fires at, a mile or ten off, stands small beside her with the salvo falling round him.
- **Bracketed** (`Bracket`): a long glass from 750 to 1,700 m at a ship as a salvo falls round her: the columns of water before and
  behind her stand as tall as she does. (Columns are kept for shells near the eye, `SeaShow::ColumnRoom::KeptWithin`; for this
  shot that reaches as far as the ship, `Director::KeepsWithin`.)
- **Sweeping in** (`Sweep`): the film's first picture, 12 seconds along the player's flagship from astern, up past her masts, and
  to rest over her guns looking the way the enemy is. That is one of four ways it opens ("Not the same battle twice", section 1).

**How she goes** is written once, in `Battle/ShipEnd.h`: `Lies` (depth, pitch, roll, break by the clock) is what
`AAirStage::MoveShip` lays her by, moved there without a change (`end_test`: 456,960 poses, bit for bit), and what the camera and
the cloud's drawings know her end by. `Boards` is how high her side stands over the water, measured on the finer models; `Shows`
the stretch of her still over the sea; `Under` when the last of it goes; `LastAir` where and when her last air comes up (over the
end that goes last, 2.5 seconds before that); `Acts` what of it is worth a picture. The stage tells the camera of each ship's end
(`SeaDirector::Doom`, `AAirStage::GoesDown`).

**The frame** looks at the middle of what still stands over the water, not at her middle, which is long under by then, and in the
end at where the last air comes up. The boat lies as near as shows that stretch, the water before it and the top of the raised end
the whole time: about 90 to 350 m.

**Steam and boiling water.** Seen from there, the kit's painted steam and boil read as balls of cotton wool. `battle-fx-sea-end.json`
is laid over the kit's recipe with this row only: `steam.vent` out of the filmed smoke (`Battle::SteamFilm`), `sizes.churn` out of
the filmed water (`Battle::FilmBoil`), and `sizes.churn_last`, her last breath, which `AAirStage::Breathe` sets off. The boil's mist
is filmed water too, thin, slow and leaning down the wind: out of the filmed smoke, pressed flat and seen through, each piece was a pale
plate with an edge from low on the water, and three over each other a stack of them (seen 26 December 2026, 110 m off and 7 m up).
For the same reason no such smoke lies on the sea between the rags any more: from low on the water it was an ice floe, from a deck's
edge spilled milk. The white there is the spout's own foam and the sea closing over her (`SeaClosing`).
They need the film's sheets (rows `seafire` and `splashfilm`); without those the painted ones stay.

**Her burning oil.** The stage sets the oil of a ship that goes down burning as she comes to rest: a slick 0.6 of her length long and
a quarter of it broad. It lay over her middle, which from a boat close by is a wall of flames with no ship to be seen, and the
cloud's first drawings of these shots did not have it. With this row it lies along her, beside her, down the wind, where a slick drifts
(`ShipEnd::OilSide`, `OilOff`; `AAirStage::BurnOil`, `OilBeside`), and the camera keeps to the other side: she goes down in front of the
burning sea, and her men, who go over the side the wind comes from, are not in it. `film_test` holds that in every battle: of the film of
a ship going down with her oil alight, less than a tenth has it before her, beyond the three seconds after which the camera leaves a ship
whose oil was laid on its side after all. A ship ablaze from end to end (`burn`) keeps her own fire.

**Her own pace.** The pursuit after a won fight runs at twice the pace, which put a cruiser under in five seconds. While the film
shows a ship's end or a magazine the battle runs at its true pace, whatever the desk says (`Director::Holds`, `SeaLive::Action::Holds`),
and goes back to the desk's at the cut; nothing of it is made good, but where the film strolls. Where the picture before was already of a great ship going
down, her end cuts in as it begins. A battle run faster than two and a half times shows neither her end nor the sweep.

### The alarm (row `seaopening`, `-TheaterSeaOpening=1`, ON for the update after Saturday 26 December's, the owner's pick of 25 December, 23:55Z; only with `seagrand`, `seaaboard` and `crewstations` ON, and only in a battle he commands)

The sailors run to their guns when the gong rings (`Battle/DECK-CREW.md`, "Battle stations"), and nobody saw it: it rang a
second after the scene opened, behind the opening card, and by the time he had read that and pressed BEGIN the run was over.
With this row the gong waits for him, and the battle opens as a film would:

1. **At ease** (4.5 s). BEGIN; he is on his flagship's deck among men off watch. A second later the gong, and they jump up.
2. **To their stations** (4.75 s). Along her decks and up her ladders.
3. **At the guns** (5.5 s). A light gun as its men come to it, their helmets on, shells handed along.

Then a straight cut to one of the four openings ("Not the same battle twice", section 1). About a quarter of a minute,
at the battle's own pace; what the quiet approach would have run faster meanwhile is made good at that cut (section 1, at most
90 battle seconds), so the first gun comes about when it did. Any key, and his hand on the camera, ends it at once with the view
over his fleet, and he has the command (`SeaAdmiral::Desk::OpensOnFilm`). His flagship is his heaviest ship with a living crew.
By night (row `seanights`, `SEA-NIGHT.md`) it is the same film under the moon, and an enemy who is made out ends it like the first gun.

**Nobody is placed for the camera.** Who takes which way to his post is each crew's own chance. So the camera looks ahead:
`ShipCrew::Fleet::Foresee` plays a copy of her crew some seconds on, in a thousandth of a second, and tells where each man will
be. What was foreseen up to seven seconds ahead is 9 cm out in the middle; one man in fifty is more than 0.6 m from there, for
he was kept waiting at a ladder. Which place shows those men best is `SeaRush::Judge`'s choice: how many, how near and how
clear, whether they run, the sun on them; and it turns the camera with them. **A place a man would run through is none.**
In the second picture only men on the move make it: one who waits at a ladder's foot or stands at his gun already counts for next to
nothing there, and a broad back close by counts against the place. Before that rule five men who stood round a gun outweighed one
who ran, and on Iowa the rush was filmed over their shoulders.

**The places** are baked, as those at her guns are: `Tools/sea_aboard/bake.sh` tries some thousands on every ship, on her decks
and just off her rails, against her finest model, with a dozen crews running past, and writes the 13 to 30 best into
`Content/Data/SeaRush.json`, each with a coarse picture of how far off her steel is every way it can look (576 cells). Judging
one in the game reads that, and never the model. The places for the third picture are those of the shots at her guns above.
Where no gun makes a picture, the third is of men still on their way, from a place of the second kind: Arizona's light guns, as
she was in 1941, have one man each. On all 36 surface ships with a crew the film had its three pictures in each of 180 battles.
**Submarines have none**: the few men of theirs come up out of the tower, and nobody runs. There, and where a ship's finest form
is not at hand, the battle opens as it does without the row, only that the gong still waits for BEGIN.

**So that nothing stands still at a cut.** While the card stands the scene keeps the flagship's finest form at hand
(`AAirStage::KeepAtHand`) and looks at one place a frame; at BEGIN only the four best are looked at once more. The next picture
is looked for while the one before it runs. In the cloud BEGIN takes at most 10 ms, a frame of the film 0.05 ms.

**The ships' alarm** (`ShipAlarms`) waits for the same moment, so what is heard and what the men do are one. Off, every bit of
it is as before: the gong a second after the scene opens.

**Run `bake.sh` again** when a ship's finest model, her crew's file or her men's ways (`Content/Models/Ships/Stations`) have
changed: first `Ships/Crew`, then `Ships/Stations`, then this. It says when it is old.

### Water over the bow (row `seadrench`, `-TheaterSeaDrench=1`, ON for the update after Saturday 26 December's, the owner's pick of 26 December, 02:29Z; only with `seagrand` ON)

The sea itself as what is filmed: the owner, 25 December 2026, "Make the waves dynamic hitting the hull", "So it just isn't
gliding", "Make the water missed shots dramatic", "With water splashing out everywhere". Two shots:

- **Into a sea** (`Plunge`; needs `seaspray`). From a boat that goes along low off her bow: 22 m and a fifth of her length from
  her stem, 26 to 44 degrees off it, the eye 3.4 m up, the lens drawing in from 46 to 43 degrees. Her stem lifts, comes down and
  throws its sheet. The cut comes 2.1 seconds before she strikes and the picture stands until 3.4 after it.
- **Drenched** (`Drench`; needs `seafling`, `seaaboard` and `crewstations`). A shell goes in close beside her and the cut is to
  her deck in that moment, among her men: 62 degrees wide, 7 seconds. It looks at the column for 0.7 seconds, then turns for 3 to
  where the water comes down on her.

**Nobody says beforehand that a bow will strike**: `FleetSpray` throws the sheet in the moment she does. So `SeaPlunge::Watch`
watches every ship's stem, four times a second for the last quarter of a minute, fits a rule that gives the next height from the
last eight, runs it on 4.75 seconds, and asks `FleetSpray::BowSea` when she would throw. Two seconds ahead it is right 97 times in
100. It knows only the stem's height over the water, not what lifts her, so it holds for any swell. With the waves that carry the
ships (`hullsea`) short seas pass her stem too, and they can call up a sheet that never comes; such a word does not last. So the
camera goes only where five looks running have said the same moment (with three, 8 of 54 such shots saw no wave, or saw it late; with five 4 of 46), and for nothing under 7.5 m: at 6.5 m, the height from which
a sheet is a picture at all, a small mistake of the word is no sheet. When she has not struck by the moment told (`Watch::Struck`) the
picture stays for the next sea, up to 6.2 seconds in all (4.4 in the quiet), and only then leaves her: it used to go just before.

**Where the water comes down is known** in the frame the shell goes in (`SeaDeluge::Over`, the same call and the same seed that
draw it). `SeaSoak::Judge` picks among the places on her weather deck that were baked for the men's run (`SeaRush.json`): the
column in the open, the falls in the picture and none nearer than 4 m, men between. Her great guns are trained by then, so a place
beside a barrel or before a muzzle is none (`Aboard`'s `Barrels`, from the stage's turrets). With no such place there is no shot.
Of the places left it takes the one with the column clear of her steel, its water coming down on somebody, men in the picture from
the first moment, no wall or drum close before the lens, and the sun not straight ahead (against it her men and steel are black
before white water). The first pictures showed blank walls and black shapes where every number was right.

**The sun is on what it shows.** The evening's sun stands 9 degrees up, so half of a ship lies in the shade of her own houses, and
a camera with the sun behind it still saw black decks: of 53 such pictures in twelve battles 18 had next to nothing in the sun.
So `SeaSoak::SunAt` goes from a place aboard toward the sun, step by step over her deck's and roofs' heights, and the picture
wants her steel lit (four tenths of what is seen of her, and that a fifth of the picture), men who stand in the light, and no man in
the shade right before the glass (a black shape as tall as the picture); now it is 2 of 43. For a gun's crew it is asked too, of the six crews that began to fire last (`SeaAboard::ByGun`): 1 of 15 in the shade,
and 5 before. And not the same place again: ships of one class have the same ones, so the last six are remembered, none is used
a third time, and another ship than the last goes before the same one.

**The water beside something.** A column is flung out nearly as far to each side as half its height, and from thirty metres off that is
all there is to see: a blank white picture for three seconds, and the dearest one there is to draw, with four sheets of water one behind
the other over the whole of it. So `Judge` counts how much of the picture's width it takes while it hangs there (`Shot::White`) and what is
over 0.40 counts against the place (up to 0.50 beside the greatest shells, whose water hardly leaves room for more): she stands on one
side and the water on the other. Found by the thread "Finish the sea battles"; `film_test` holds it. Until 26 December over a half counted,
and lightly: in 48 battles 148 such pictures, the water over 0.56 of every other one and over 0.6 of 63, and in many neither sea nor
enemy (the film critic, that morning). So the open sea counts too, what is neither white nor steel within 45 m: under 0.22 of the picture's width
the place loses. That alone chose water that came down sixty metres off with nobody under it, so a fall farther than 34 m from the glass
counts no more. The same 48 battles now: 90 pictures, the water over 0.46 of the middling one, over 0.6 of 5, twelve men in
it as before. A near miss with no such place goes by without a picture from her deck.

**No lifeboat in the middle.** Every place had been tried for steel right before the glass and for walls above it, but nothing asked
what stands 4 to 16 metres off below the level of the eye: of 27 such pictures in twelve battles about eleven had a lifeboat in its
chocks, a mast or a seaplane on its catapult for their middle, and one a sailor whose head the picture's edge took off. So `Judge`
goes over the stand's own picture of her steel (`Stand::Far`), takes what rises more than 0.7 m off her deck or hangs over it, the
middle counting five times the edge, what lies in her shade from farther off than what the sun is on, and a place loses for what is
over a fifth (`Shot::Barred`). In 16 battles 16 of 55 had it before, none of 42 now; 13 near misses go by without a picture
from her deck. Found by the thread "Playtest sea battles"; `film_test` holds it by her decks' heights, another way than `Judge` has it.

**Not in her own fires.** A near miss beside a ship that burned was filmed from the middle of the flames, eight seconds of them (the
Black Sea by night, 26 December 2026): nobody had told the camera where she burns. `AAirStage::FiresAboard` tells it now, each
fire that rides with her and how wide it is, and `SeaSoak::Burns` what they do to a picture: a place within 6 m of the flames is
none, flames over a sixteenth of the picture count against it, and so does the smoke the wind takes across the lens. The shots of a gun's crew keep
out of them too. A place not seen yet in the battle goes a little further before one that was (0.5, 0.3 before). `film_test` holds it.

**Her decks' heights are kept the other way round** (`ShipDecks::Grid`: as her model is built, bow toward -X, right hand at -Y);
men, falls and stands count ahead and to starboard. `SeaAboard::DeckUnder` turns it. Until 26 December the falls took their
height from the far end of the ship, and the test made the same mistake, so it saw nothing; `Tools/sea_aboard` holds it now by
where her men stand.

**The men beside it duck** (`Crew::Water`, `DECK-CREW.md`, "Water from a shell"): with the row on every miss is told to the crews near it.

**The eye is still elsewhere** in the frame the shell goes in: the cut comes in that frame, often from a mile or more away. The
game lays no falling water on a deck more than 4 km from the eye, and so left out the water of this very shot; with the row on
`FHeavyWeather::Deluge` lays it at any distance (`bFilmed`).

**With `hullsea` on** the ships ride the waves by themselves. The stem's height is then read less what the sea lifts under it
(`ShipOut::StemSea`), and the seas meet her at the wave's own pace (`SeaPlunge::Watch`, `Show.Ridden()`).

One bow at most every 28 seconds of film and one deck every 42; one bow in the quiet before the first gun and only in its first 22
seconds (after 26 the rise over the fleets takes 7 seconds, not 10: the battle is what everyone waits for), none above one and a
half times the pace. Off, neither is looked for.

### Struck, from her own deck (row `seadamage`, `-TheaterSeaDamage=1`, OFF until the owner has said yes; only with `seaaboard` and `crewstations` ON)

Until 26 December no picture of the film showed a hit from aboard, or the men who fight its fire, though the crews had acted both
out since `deckcrew`: every hit was seen from the sea, a flash on a gray side. Two shots (`Battle/SeaDamage`):

- **Struck aboard** (`Blow`). A shell or a bomb bursts on her and the cut is to her deck in that very frame, the burst 14 to 40 m off,
  60 degrees wide, 6.6 seconds: it holds on the burst for a breath and a half, then turns for 3 to the men who were thrown down.
- **Fire party** (`Hoses`). Behind the men on a hose, or beside them, as their water goes into the fire: 52 degrees, 7 seconds, drawing in.

**The crews say what happened** (`ShipCrew::Fleet::Foresee` with a `Hurt`): where the last blow burst and how hard, what each fire party
fights, where the man at the nozzle will stand, who is behind him, and from when to when the water plays. The stage says where flames
still stand on her (`AAirStage::FiresAboard`): a party that plays on bare planks is no picture. Her other fires are held to
`SeaSoak::Burns`, as under falling water: the camera stands in none of them, nor behind their smoke.

**A hit's fire burned elsewhere than its burst.** The places of a look's steps are words, and "deck" is anywhere along her, drawn anew for
each step: the fire stood up to 80 m from the burst that set it, and the men, who had seen the burst, played their water on
nothing. `FShipLooks` now takes the burst's own draw for the steps of the same word that follow within two seconds. That is a repair
and has no switch.

**Where it stands** (`Judge`). For a burst, the stands that were baked for the men's run (`SeaRush.json`); for a hose, sixteen places about
the men besides, each with what stands every way from it found on the spot by her decks' heights (`Around`). Those heights know her
as she was built: they have every great gun stowed, and no masts and no light guns at all. The first pictures were half a turned gun
house, or stood against one. So the turrets as they are trained now, their barrels, the masts and the light guns' mounts are put
into the picture of what stands every way (`GunsOf`, `Among`); so is, close by, whatever is too narrow to be a deck
(`ShipDecks::BulkAt`: a ventilator's cowl a metre from the lens filled a third of one picture), and a hose is not filmed from
where a gun's barrel can swing. What counts is what is seen: the burst or the fire in the open,
the men who lie or run, the nozzle and the water's whole way to the fire, no head cut off and none right before the glass, no
bare wall close by, no post in the middle, the smoke going the other way, some sun on her. Where no place will do there is no shot.

**What it costs.** Foresee plays her whole crew six and a half seconds ahead (0.7 ms in the cloud), and the search takes 2 to 5 more, only
in the frame of a cut; a hose that finds no place is asked again after half a second. Who has a hose out is asked twice a second.

**She may go down while it stands there.** Then it stays 3.2 seconds in all, unless she lies over, and the film goes on to her end from the sea:
cut at once, such shots lasted half a second.

One burst at most every 36 seconds of film and one hose every 40, not the same ship's hose again within 120, 13 seconds between a
burst and a deck under water; none above one and a half times the pace. A battle of ten minutes has one to four of the first and one to four of
the second among its sixty shots. `film_test`'s word `struck` holds them: the burst young and in the picture, hose and fire both in it
all the while, men in it, clear of the great guns, not a black deck.

## 2. The camera's shaking (`Battle/SeaGrand`, `Body`)

It comes with the sound (343 m a second), not with the flash: a kilometre off, 2.9 seconds later. How much: the cube root of
the charge over the distance, to the power 0.62. A battleship's broadside shakes the picture by about 0.6 degrees at 60 m, 0.13
at 1,000 m and next to nothing on the horizon; never by more than a fiftieth of what the lens sees. A knock of 8 to 10 swings a
second that is over at once, and a slower sway that dies in one or two seconds. Between, the hands that hold the camera are
barely alive (0.05 degrees). In the eight test battles it is seen in 12 of 260 seconds.

Only the camera turns, never its place, and never `EyeFacing` (no cut comes of it). In his own view, high up, a third of it. None
under the water (it has its own), on picture runs, while the battle is held, or with `FBattleEffects::bShake` off.

## 3. The hour (`SeaGrand::HourOf`)

About six battles in ten are fought under a sun 7 to 16 degrees up, mornings and evenings alike; the others between 8 and 16
hours as before. By the battle's seed, latitude and month, never by its year. `-TheaterSeaHour=` still wins. The lowest sun is 6
degrees (12 without this row), and under 12 the sun's lamp is up to 1.35 times as strong, about half of what the engine's air
takes from it. The sky's own light on the ships is up to 1.6 times as strong under a sun of 10 degrees and less (`FillOf`; 1
from 24 degrees up): without it ships against the light were black cut-outs, and with 2 the foam and the sea went pale.
What lifts a shadow side under any sun is the sea's own light (`SeaDay::OffTheSea`, 26 December): the sky's lamp was the campaign
map's, whose lower half is a dark ground, so a cruiser with the sun behind her stood at 20 of 255 on the Mac. Its lower half is now the
bright sea, 1.1 of the horizon's light (`-TheaterSeaBelow=`; 0 as before). It reaches walls and undersides and nothing that faces
up, so the sea and its foam keep their dark. By day only; laid and taken back in `TakeTheRoom` and `GiveBackTheRoom`.
The film sky (row `seaclouds`), where it is on, picks its low sky by itself.

## Tests, without the engine

- `Tools/sea_grand/run.sh`: the shaking, the hour and its light, and the scene's lines (seconds).
- `Tools/sea_director/run.sh`: eight whole battles filmed, each with the row and without: also that the ships keep their own
  pace before the first shot, that the battle leaps only at cuts, and that nobody waits longer for first contact. Word `epic` in a
  line films it with `seaepic` too: that what still shows of a sinking ship, and the place of her last air, are in the
  picture, and that she goes at her own pace; word `all`, with the sailors' shots too; word `every`, with the water's as well
  (`wet`: with the water's alone): that the sheet foretold is thrown in the picture, that the water of the shell comes down in it
  and not on the glass, and that no great gun swings to within a metre of the camera; word `rides`, all of that with ships that
  the waves carry (`hullsea`); word `struck`, with the hits and the hoses too (`seadamage`). It films 68 battles. Sixty others, drawn by lot, found what those had grown used to: before a
  larger change to the camera is called good, film some that it never saw.
  `end_test` holds `ShipEnd` to the poses the stage laid ships by before, and its acts, sides and last air to every kind of end.
- `Tools/sea_aboard/run.sh`: every light gun and rail of the 44 ships, each place held to her finest model (a minute), and every
  gun that turns at six turns between those it was baked at, a living crew about it (`ShipCrew::Crew`) against where the camera
  takes the men to be; six of `sea_director`'s battles are filmed with those shots, with the
  guns as built and with guns that turn, and it looks whether the gun fires, whether men go over, and where the barrel points
  while they last. `opening_test` films the alarm five times aboard each ship: men in the picture, nobody through the camera, the
  camera clear of her steel, and the men where they were foreseen. `battle_test` plays 28 battles, four of them by night, of the game's own rules from the
  opening card to the first gun: the film to its end, cut short by a key, by his hand on the camera, and with the row off.
- `Tools/sea_live/run.sh`, `Tools/sea_admiral/run.sh`: the desk and the clock behind it, unchanged without the row.

## Owed on the Mac

The light under a sun at 6 to 12 degrees with the stronger sky light (too dark, too orange, too pale?), the hitch at a leap
between two quiet shots (up to 90 seconds of rules and trails in one picture), the shaking at 60 pictures a second, the shots at the water
beside a real hull, the tags over ships while the picture leans, and frames a second with and without. For
`seaaboard`: the men's faces and clothes from 5 m, the cut to a ship whose nearest form has only just come, and whether the gun's
flash and smoke hide its crew; with `seagunsturn`, how long the picture of the cut itself takes (it lays ships, guns and men
twice), and that no gun swings round in the first moments of a shot.
`Tools/sea_live/mac/aboard` is a battle for it, with a picture wherever such a shot came in the cloud.
For `seaepic`: frames a second while a great ship goes under close by (filmed steam, boil and smoke at once, 90 to 350 m off),
the light on a hull seen from the water against a low sun, and whether the last breath meets the sea without a seam.
`Tools/sea_live/mac/end` is a battle for it.
For `seadrench`: the sheet and the water from the shell seen from this near (do they look like water, or like cloth?), whether the
men and the ship's finest form are there in the picture of the cut itself, whether the men crouch before the water is down, and
frames a second while it comes down. `Tools/sea_live/mac/water` is a battle for it; its pictures wait for the shots by their names (`shot:`, `Battle/SeaLiveDrive.h`).
For `seaopening`: the cut at BEGIN from the view over the fleet to three metres from a face (is the finest form there, are the
men dressed, does the picture stand still?), and whether gong and men start together. `Tools/sea_live/mac/opening` is a battle
for it.
For `seadamage`: the burst from 14 to 40 m (does the fireball look like one from this near, is anything cut by the deck?), whether the men
fall in the picture of the cut itself, the hose's water from two metres beside it, the fire's light on their backs, and how long the
picture of the cut takes. Its pictures wait for the shots `struck-aboard` and `fire-party`; `Tools/sea_live/mac/struck` is a battle for it.
