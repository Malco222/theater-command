# The sea against the ships (row `hullsea`)

The owner, 25 December 2026, of ships in the sea battles: "Make the waves dynamic hitting the hull", "So it just isn't gliding".

Row `hullsea`, launch word `-TheaterSeaHull=1`, material `M_HullWash`. Looks only: nothing the show decides, counts or checks reads
any of it. A submarine keeps the show's own ride (her men on the casing stand by it).

## What is seen

1. **She rides the waves.** Each ship heels, pitches and lifts by the water that stands down both her sides, on a damped spring of her
   own period. A destroyer is lively, a battleship slow and small. Her lean in a turn, a list and a sinking are as before.
2. **The waves strike her side.** Water heaps against the side it comes to, is thrown up white where it comes fast (highest at her
   bows, going into the sea), falls back, runs off in streaks and leaves foam that drifts aft along her.
3. **On either sea.** On the new sea (row `realsea`) she rides the very waves that are drawn, and the water at her side is raised and
   lowered in the wakes' picture. On today's level sea she rides waves made for her alone, which are not drawn: the thrown water
   starts at the level sea, and the foam beside her is the torn foam's (row `seafoam`).

## Where

| File | What it does |
| --- | --- |
| `Battle/HullSea.h/.cpp` | Plain C++. `Swells`: the waves under the level sea. `Fleet::Move`: one ship's ride and the water at 41 places down each side. `Hit`: a wave that struck hard |
| `Battle/HullSeaRide.h/.cpp` | Plain C++. `Riders`: the ships of a battle, as `SeaShow::Rider`; what the scene and the tests both use |
| `Battle/HullWash.h/.cpp` | Plain C++. The sheet of water on her plating: where her plates are (`Take`), what lies on them this frame (`Lay`) |
| `Battle/HullWashInk.inl` | The sheet's look, one text for the chip and the cloud (`M_HullWash`, `Tools/build_content.py`) |
| `Battle/HullSeaScene.h/.cpp` | Unreal's side: up to five sheets on the ships nearest the eye |
| `Battle/FleetWake`: `SideWash`, `Window::LayWash` | The new sea's water and foam beside her |
| `Battle/SeaFoam.cpp`: `Ship::Wash` | The same beside her on the level sea |
| `Battle/SeaBattle.cpp`: `OpenHullSea`, `CloseHullSea` | Where it joins the battle |

A frame: `ShipsSea->Step` (the waves set to now), `Show.Advance` (each ship asks `Riders::Ride`), `GatherWakes` (`Riders::Tell`),
`Stage->Advance` (where each hull lies), `ShipsSea->Draw`.

## For the spray

`FHullSeaScene::TakeHits` gives each wave that struck hard since it was last asked: place, way out, strength 0 to 1, how fast the water
went up. `FHeavyWeather::Step` takes them, and nothing else may, for one reader empties the list: each throws a sheet of water off her
side there (`SEA-SPLASH.md`, "A wave on a ship's side"). `Show.Ridden()` says that the waves carry the ships, so how often a ship meets them is already in her pitch
(`FleetSpray::Hull::bTableRide` false), and `ShipOut::StemSea` is the wave at her stem, so that a sheet is thrown over her bow as she
puts it into one.

## On the Mac

- `M_HullWash` is made when it is missing. After a change to it or to `HullWashInk.inl`: `TC_REBUILD=M_HullWash`.
- The log says `Sea battle: the ships ride the waves ...` once, and at the end `Hull sea: ... ms each for the water on the ships'
  plating`. The ride itself is in the show's own time.
- In the cloud, one thread: the ride and the sides 0.1 ms a picture in a small battle, 0.3 to 0.5 ms with 36 ships; 0.04 ms a sheet.
- Right: at any moment some ships are heeled and some are not; white water jumps up a destroyer's bow and falls back; behind it the
  plating is wet. Wrong: every ship swinging together; a white band that stays the same height all along her; water hanging clear of
  the sea; a ship's red bottom bare for more than a moment.

## Traps

- A mesh's texture places are held in half floats: a pattern that runs along her for minutes has to be moved by a number of the
  material (`Ran`, which comes round every 1,000 m), or it turns to steps.
- Rags finer than two of the sheet's columns flicker as they go by them.
- White laid evenly all along her reads as a painted slab. It has to lie in patches, and be thinner the higher it stands.
- White duller than the foam on the sea beside it reads as gray smoke on her paint: the two have to be one white (`Lit`, and `Heaps` in
  the ink).
- A sheet of water with bare sea at its foot looks pasted on her: what is thrown up comes down as torn foam 3 to 8 m beside her
  (`Tell`'s `Fresh`, and the net's reach in `SeaFoam::Lay`).
- Thrown up at one place and not at the next, it ends in an upright line on her plates, as if cut off. It needs shoulders (`Shoulder`,
  `Fades`) and has to lean aft the higher it hangs (`Trails` in `HullWash.cpp`).
- `look`'s single pictures all begin anew, so the patches lie at the same places along her in each of them, whatever `t` says: a gap
  that seems to belong to a part of the ship is the noise's. Another `speed=` moves it.
- Her side may rise about half a metre on the level sea and no more (`BandDeep` in `HullSea.cpp`): the black band at her waterline
  reaches no deeper, on a battleship as on a destroyer, and under it she is red.
- Her own bow wave must not end in a clean line on her plates (`Leaps` in `HullWash::Lay`).
- On the level sea the sheet starts at the sea that is drawn, not at the wave she rides, or it hangs in the air.
- Judge the sheet on a dark ship's shaded side, not on a pale one in the sun. There a smooth edge of mist or of clear water shows as a
  pane of frosted glass, the foam's cells as cracked ice, and the sky's mirror as gray fog. So all of it ends in rags, what is thrown up
  is drawn in upright threads (the lace picture's streaks, turned), and water seen this steeply mirrors little.
- On the level sea the sheet's foot has to end before the drawn sea (`Level`): it shows through the foam that lies there, which hides
  nothing, and would end in a straight line. On the new sea the waves hide the foot, and it has to go on down behind them.
- By her stem the foam on the level sea (`SeaFoam.cpp`, `AcrossHer`: `Leaps`, `AtStem`, `Bits`) must not be heaped to one height: it had a
  top like a ruler. No two metres of it are alike now, its face is round, its foot goes a little under the sea, and it begins a metre
  ahead of her stem, where bare water showed her dark forefoot.
- What falls back out beside her (`Falls`, the same place) opens from her stem on as a furrow does. Thrown out to its full 4 to 8 m at
  once, it stood across her bow as a stiff, pointed white flap. The net's rim lies on the sea; lifted with the rest it showed as a dark
  edge. And only the places outside her own wave's crest are drawn out for it: pushed out with their height they stood beside her in
  rough water as pointed humps of dark glass (found and mended by the thread "Make sea battles grand and epic").
- The foam on today's sea is a net that lies 0.2 m over the drawn sea (`Level`). Far off nobody sees it; from three metres up beside
  a bow, that is a strip of bare hull, red where she lifts, under the white. So by the bows its foot goes down to the sea and a
  little under it (`Down`), and `Falls` must not draw the face, foot and tongues there outward again (`Stands`).
- Clear dark water where the stem parts it stands up as a dark fin ahead of her from low down. There all of it is white (`Glass`).
- From a low eye any line on a level sea looks straight, however far it wanders in and out. What makes the foot of the white water
  ragged is the white itself: dips in it (`Frays`) with the wave's dark face showing through, not the shape of the net.
- What runs down her plating is drawn with the lace picture's long streaks turned upright. Its net of cells, bent by the slow patches,
  gave pale curls like oil paint on dark steel. Where the sheet stands off her plates (`Lies` in `HullWash.cpp`) nothing runs, or each
  run shows the bend.
- From 70 to 200 m the thrown water stood along a ship in upright tufts, like a fringe of fur or bales of straw, though it looked right
  from close by. Its pattern was drawn out upward at every height; now it is read by `Streams` (`HullWash.cpp`): by the sea it lies along
  her, dragged aft, and slants upward only where it is thrown high. The height over the sea alone may tell it. Told by how high the water
  is thrown at a place, the strands folded in zigzags. Judge a change from that far off, abeam, on a pale ship and on a dark one.
- The foam's pattern is read by the place on the level sea. On the steep faces of a bow wave that drew it out into bristles, and the
  whole wave read as white fur. So each point of the net says how far aside the foam that lies there belongs (`AsideX`, `AsideY`,
  worked out by `Spread` in `SeaFoam.cpp`: the true way along the face less the level one). It goes to the ink as the mesh's second
  texture place (`USeaFoamMesh::Spread`, `SendFoam`, `AAirStage::LayWakes`), and `M_SeaFoam` made before 26 December 2026 does not read it.
- Thick white must not be shaded by the lace picture's bubbles: those are dark at each cell's edge, and drawn over a whole white face
  they are lizard skin, or cracked glaze. There its slow patches (`w`) shade it.
  The same bubbles read at 9 m a picture, half a metre wide, were cobblestones in the foam beside a bow, by night most of all. What
  shades it now is the lace's own threads (`1 - x`) and bubbles of a hand's width (`Heaps` in `SeaFoamInk.inl`), as bright as before.
- Through the holes in the thrown water her black band showed, and where she lifts a red thread of her bottom. The sea's own dark water
  stands in them now (`Foots`, `Shins` in `HullWash::Lay`). By her own bow wave it must not go down so far (`Lain`): the sheet is drawn
  over the foam there and ended on it in a dark line.
- From dead ahead a bow wave of one height all along stood on her bows as two stiff wings. It is higher at one place than at the next
  (`Humps` in `AcrossHer`) and rounder on top; and the net is shaded over two rows, for over one each hump showed as a snowy spur.
- From high up (the commander's view, 300 to 1,300 m) two things of the torn foam looked drawn. The arms of a bow wave were laid out
  straight behind the ship as she heads now, and in a turn they stood out from her wake as thin white needles: they lie along the way she
  came now (`LayShip` in `SeaFoam.cpp`), break here and there, and are gone past 620 m. And a wake was one even painted band, since the ink's
  far form knew only how much foam there is: it is patchy (`Patchy` in `SeaFoamInk.inl`) until a picture point covers some three metres,
  where the picture's 41 m tile would show along a wake as the rungs of a ladder. Look at a turning column from 700 m and from 900 m up.
- What the foam costs. In a big battle the ships' net is laid anew each picture on the game's own thread. What holds for both sides of a
  row is reckoned once (`AbreastOf`), what the rows lie too far apart to show is not asked for (`Uneven`), and a point with nothing on it
  or beside it is not lit (`Shade`). Astern, where her bow wave is gone (`bWave`), the outer half of a row is folded up at the wake's edge:
  spread out clear, it was up to half of all that the graphics chip painted of the foam, for nothing. Samar in the cloud: 3.2 to 1.8 ms.
- White water that ends on bare sea ends in a ruled line. Its hem lies in the sea's own foam (`Hem` in `SeaFoam.cpp`, only with the row on).
  The hem pushes the net's columns out, and each has to have the foam of where it then lies: two that were given her side's white first
  and pushed out after it began the sea's foam anew, in a thin hard line some metres beside every fast ship. Seen best from her quarter.
- A ship at rest and a ship in a turn both need the wash to fade past her stem and her stern, or it ends in a step in the sea.
- A ship that lies still or limps throws nothing up, and the level sea met her in a ruled line, with her red bottom bare where she lifts.
  Under 5.5 m/s (`Calm` in `HullWash::Lay`) the wave that stands at her side is drawn on her plates as water, as high as it stands
  (`Lap`), and always over the end of her black band. Its foot runs out over the sea for a few metres (`Skirts`) and thins out: her dark
  side in the water, and no line where the two meet. Seen from 7 m up that strip is a hand high, so less than 2 m of it does nothing.
  Out at its rim there may be nothing of it, neither white nor water nor what runs off her (`Afloat`): any share left there lies beside a
  stopped ship as flat gray patches with corners.
- At 39 knots the wave she makes herself stood 4 m high beside her stem in the net, a smooth white wedge like folded paper, and what was
  thrown up her side ended on it in a ruled line. Where that is drawn on her plating (`FleetWake::Ship::bLow`) the net's own wave lies low
  (`LowRise` in `SeaFoam.cpp`), white right through under the thrown water (`Whole`; a gap there was a dark hole), and the sheet begins in
  it clear (`Tosses` in `HullWash::Lay`). Look at a destroyer at full speed that goes into a sea, from 4 m up and 60 m off her bow.
- Her stem rakes forward as it goes up, so a ship that plunges meets the level sea metres farther ahead, and one that rides high farther
  aft. `Tell` moves `Rake` by that; else the foam stood ahead of her bow, or began behind it.
- A ship that is lost runs on for half a minute. The water at her side used to vanish in the same picture, with a bare smooth heap of foam
  springing up at her bows, just as the film's camera turned to her. Now it goes from her over 14 seconds, over 4 where she breaks or
  blows up, and sooner as she leans over (`Shows` in `Riders::Ride`), and no heap comes back (`bLost`).
- That foot must not lie over the foam beside her (`Foot`): the sheet is drawn after the foam, and turned white water to gray.
- Her plating is read a metre about, so at her stem it is a metre too wide: drawn whole there, the water stood off her as a flag.
- So on a ship under way the water began some metres behind her stem, and from low down off her bow, as the film opens a battle, a corner
  of her black band and her red bottom stood bare. Where her stem cuts the level sea it is heaped a little now and parts white (`Parts`,
  `Heaped`), from the model's own first cell there (`Tip`, `Blunt` in `Take`), and only by the sea (`Cut`): brought forward too, what is
  thrown up high ended on her plates in a clean curve. Look at eight ships from under the bow, and at a destroyer at full speed.
- Every ship's stern is round, and the sheet's columns stand 3 to 4 m apart: its two sides ended there as two cut-off flaps, with the sea
  meeting her black band in a ruled line between them, in all that is filmed from behind. The last five columns (`Tails`) go round her now,
  as far out as the model itself is at each height (`Round`, `End` in `Take`; under her counter straight down), churn white (`Churns`,
  `Boils`), and the two sides run together on her middle line (`Mixes`). Their pattern is read by the metres along her plates (`Girth`) and
  leans (`Slants`), or it stood there mirrored, like a kaleidoscope. Only on today's sea, and only under way. Look from right astern at
  a destroyer at full speed, and from low on a battleship's quarter.
- That sheet hung straight down round her quarters with dark water along its foot (`Foots`): a clear rim like a glass bowl round her stern,
  and a dark ruled line between the white on her plates and the foam beside her. By her quarters, where foam lies at her side, the foot
  steps out up to a metre now and is torn white with no dark water in it (`Flares`). Farther forward the sea beside her is mostly bare:
  there the dark water has to stay, or the black end of her band shows as a line under the white.
- By her bows the sheet stands in the foam of her own wave, so its foot has nothing on it there (`Beds`): at half speed, by night most of
  all, it ended on that foam in a ruled gray line. Only as far aft as that wave lies at her side; beyond it her red bottom came through.
- Close behind her stem nothing may stand high (`Climbed`): what is thrown up climbs as she runs on past it. Else it stood there as a
  lone spire with a straight crease for its forward edge. Its top is white and torn, with hardly any dark water in it, or it hangs over
  her bow as smoke; and the dark water leans aft with the white, or a wet patch ends on her plates in a straight upright edge.
- On ships under way the same water did little and showed as a pane on dark hulls, so they have none of it.

## Ships that go down (row `sinkfoam`)

A ship that sank did so through a sheet of glass: the sea cut her hull, her decks and her funnels in one line as if ruled, and the row
`seaepic` films just that from close by until she is gone. With the row on (launch word `-TheaterSeaSinkFoam=1`) the water is torn white
wherever it comes over her, whiter the faster she goes, heaves there, and leaves foam on the sea where she was.

- `Battle/SeaClosing.h/.cpp`, plain C++. `Take` reads her skin once, as points a metre apart, off her decks' grid (`ShipDecks`); `Water::Step`
  finds, as she lies now, whole or in two parts, the points the sea has just come to, and works on a net round her (about 160 by 42
  points): new foam, old foam, how high the water stands. What is there already spreads and thins out.
- `Battle/AirStageClosing.cpp`, `StageClosing.h`: `AAirStage::SetClosing`. Up to three such ships within 1,400 m of the eye, at most 40 times
  a second, after `MoveShip` has laid them; it only reads how they lie. In harbour none, nor for a ship that burns where she lies.
- Both seas draw the net, for it goes with the wakes (`FleetWake::Scene::Closings`): `SeaFoam::Lay` as a sheet of torn foam on today's sea,
  `FleetWake::Window` into the new sea's picture. No material of its own. The two oval rings of a ship that breaks in two are left out
  where this water lies (`ClosesOver`); the boil over the gap stays.
- On today's sea and in the air battles the water also leaps up along her edge while she goes fast: from low on the sea her foam alone is
  seen edge-on and reads as a ruled white line. `Water::Throw` throws each leap where the sea is at her most, one in about every 2.7 m
  and second, as high as she goes fast (half a metre to three), and lets it rise and fall as thrown water does; `LayLeaps` in
  `SeaFoam.cpp` lays each as a small torn sheet that stands upright and turns to the eye, up to 900 m off. They are for an eye low
  over the sea and some way off: one that looks down on the foam, or stands within some 10 to 30 m of it, would see each as what it is, a
  gray square with a ruled foot, so there they fade out, and near by the foot of each fades into the foam it stands in. The new sea has
  only the heaves of the net.
- Most run on for a while, at 15 to 20 knots at first, and many go round as they do. The bow wave of a ship's wake (`FleetWake`) is an
  upright ship's, so `SeaShow` lets it fall away as she leans or breaks (`ShipOut::Wake`), and she cut through bare water. In its place
  what of her skin faces the way it goes (`Skin::FacesAhead`, `FacesRight`, `FacesUp`: her bows, a wall, a deck that goes under, the open
  end where she broke, her side as she turns) pushes white water before it wherever it now meets the sea, by the square of its speed
  (`Pushes`) and as much as that bow wave is gone (`Bares`). That wave runs a few metres ahead of her (`Rams`, `RunsOut`): a ship that
  turns hard goes over her own foam on the side to which she turns, and from a low eye only what stands up shows. It is white to its
  foot, wider than it is high, or her side shows dark between the foam and the sea. The net turns with her in steps of about six degrees (`Swing`), and what lies on it stays where it is on the sea.
- The air battles have it with `flyHullSea`.
- In the cloud 0.15 to 0.25 ms a step for a cruiser or a battleship, on whatever cores are free where there is more than one. Not
  measured on the Mac. The log: `Sea battle: the sea closes in torn white water over a ship that goes down`.
- Right: from close by, white water breaking along her deck, round her turrets and at last her funnels; foam left lying for half a
  minute; from low on the water small torn tongues that jump up along her and fall again. Wrong: a white band round a ship that has not
  begun to sink; foam that jumps from place to place; a square edge to it; tongues that stand still, or gray ones.

Traps: the net has to follow a ship that still has way on by whole points, with its edge left bare, or the edge shows as a line of foam
(`Follow`), and foam she leaves behind has to thin out before that edge, or it ends in a line (`Hem`). A net laid along her heading once
and for all loses her bow and her stern as she turns: at 36 degrees both stood in bare water. Seen for the first time she gets the foam
that the last five seconds would have made, but never more than she has been going down, or a white band pops up at the moment she is lost
(`Been`). Without the slow and the quick unevenness (`Surge`, `Finer`) the white is a chalk line drawn round her.

## Ships under an air battle

The row "flyHullSea" gives the same to the ships at sea in the air battles (AIR-SCENE.md item 213). They keep their places while the
water goes past them, so `Riders::Came` tells how far each would have come, and the waves are read there; `AirHullSea.h` fades them in
for the table those ships sway by, from 3.5 km off. `FHullSeaScene` is the same one: a change of the sheet, the ride or the foam shows
in both kinds of battle.

## Checks

`Tools/hull_sea/run.sh` (the waves, the rides, the plating, each recorded battle played with and without it, and `closing_test`: ships
that go down); `Tools/fleet_sea/look ... ends=sink endat=20 sinkfoam=1` (pictures of one: `ends=` sink, capsize, settle, break, torn);
`Tools/fleet_sea/scene_test ... hull=1` (the new sea's wakes with it); `Tools/fleet_sea/look ... hullsea=1` (pictures; `stage=2` for
today's sea; `rides=` and `frame=` for a film); `Tools/fleet_sea/chip_check.py` (the ink through a real shader compiler).
