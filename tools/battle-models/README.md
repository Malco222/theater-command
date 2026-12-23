# Battle models: warships and aircraft

Models for the real-time sea and air battles, made wholly by script in the cloud (Blender as a Python module, no
window, no Mac). The battle is decided by its numbers (ruling 217); these models only act the result out. Every
shape is our own: no names, art or models from any other game. Markings are each nation's plain period marking.

The sister set (infantry, tanks) is the land team's, in `/mnt/project-files/battle-models/land/`. Both sets use
one format, described here.

## Where things are

| What | Where |
| --- | --- |
| These scripts | `tools/battle-models/` in the repository |
| The models for the game | `/mnt/project-files/battle-models/sea/` and `air/`: `<Name>.json`, `.glb`, `.fbx` |
| What each model has (parts, sockets, clips) | `/mnt/project-files/battle-models/index-sea-air.json` |
| Review clips and line-up sheets | `sea/clips/`, `sea/sheets/`, `air/clips/`, `air/sheets/` |

Ships: `Battleship_UK/GER/USA/JAP/ITA/FRA`, `Battleship`, `Cruiser_UK/GER/USA/JAP/ITA`, `Cruiser`, `Destroyer`,
`Destroyer_UK/GER/USA/JAP`, `Destroyer_UK_1939/1940/1941/1942/1944`, `Carrier`, `Carrier_USA/JAP`, `Submarine`, `Submarine_GER/USA/UK/JAP/ITA/SOV/FRA`, `Submarine_UK_1940/G3`, `Submarine_JAP_1944`, `Submarine_ITA_1942`, `Submarine_FRA_1943` (the plain name is the
layout for any other navy). For convoys and landings (`merchants.py`): `Freighter`, `Tanker`, `Troopship`,
`LandingCraft` (an infantry boat, 36 men in her well) and `TankLandingCraft` (three tanks on her deck). The aircraft a
carrier ranges on her deck are models of their own, kept with the ships: `DeckPark_CarrierFighter`, `DeckPark_Hellcat`,
`DeckPark_Zero` (see "A carrier's deck" below). Aircraft: the game's own fifteen (`Bf109`, `Spitfire`, `Zero`, `Mustang`, `Yak`, `Fw190`,
`Hurricane`, `Warhawk`, `Fighter`, `Stuka`, `Sturmovik`, `He111`, `Lancaster`, `B17`, `Bomber`), the jet `Me262`
(a battle's own, from 1944), plus `Parachute` and `Bomb`.

## The file

`<Name>.json` is the game's own model file (`points`, `facings`, `paints`, `triangles`, `blend`, `soot`, `wear`
for a fine mesh `near` and a plain one `far`, and `colours`) with four things added:

- `part` (in `near` and `far`): for every point, the number of the part it belongs to. A point belongs to one part.
- `parts`: `{name, parent, pivot, kind, axis?, limits?, slide?, slide_limits?, note?}`. `kind` is `root`, `fixed`,
  `turn` (turns about `axis` through `pivot`), `slide` (moves along `slide`), `spin` (turns without limit) or
  `free` (a piece that can break away: a clip gives it a turning and a move).
- `sockets`: `{name, part, at, facing, note?}`: named places for flash, smoke, fire, wake and so on. A socket rides
  its part.
- `clips`: `{long, loop, about, after?, tracks, events}`. A track moves one part: `turn` `[[t, degrees], ...]`,
  `slide` `[[t, metres], ...]`, `rot` `[[t, w, x, y, z], ...]`, `move` `[[t, x, y, z], ...]`, `scale`
  `[[t, s]]` or `[[t, sx, sy, sz]]`. Read keys in a straight line between times (quaternions by slerp) and hold
  them outside. `after` says what follows a clip that does not loop: `hold` its last pose, or `gone` (take the
  model away). An event is `{t, fx, socket, cue}`: start effect `fx` at `socket`, play sound `cue`.

Rules that matter when reading it:

1. Metres; x forward, **y to the right**, z up. Triangles are wound as in the game's other model files.
2. A turn of +t degrees about `axis` carries a point p (measured from the pivot) to
   `p cos t + (axis x p) sin t + axis (axis . p)(1 - cos t)`.
3. A part's own pose is applied about its pivot, then its parent's, and so on up to the root.
4. A part with both `axis` and `slide` (a gun) slides along its slide direction **as its own turn has carried it**:
   lift the gun, then it runs back along its lifted barrel.
5. A turret's axis is given so that plus is clockwise seen from above; its bearing is its rest bearing plus its
   turn (0 ahead, 90 to starboard, 180 astern). Fore turrets rest at 0, after turrets at 180.
6. Poses from several clips are laid over each other part by part (turnings multiplied, moves added): a ship can
   ride the swell (`sail`), heel to her own broadside (`broadside.heel`) and run her guns back (`fire.A`) at once.

The `.glb` and `.fbx` carry the fine mesh skinned to a skeleton with one bone per part (same names) and every
clip that moves a part as an action. Events and sockets are only in the `.json`.

## Ships

Parts: `ship` (root), `fore` and `aft` (her two halves: everything is a child of one or the other, so she can
break in two), `tear.fore` and `tear.aft` (the deck's last strip at her break, each hinged across her: see "Where
she breaks" below), `turret.A/B/…` with `turret.A.gun.1…` (turn, then slide for the run-back), `director.*`, `radar.*`,
`sec.P1…/sec.S1…` (secondary mounts, port and starboard) with their guns, `tubes.N` (torpedo tubes), `screw.N`,
`rudder`, a carrier's `lift.N` and `deckpark`, a submarine's `periscope.N` and `planes.bow/stern`.

Sockets: `muzzle.turret.A.1…`, `muzzle.sec.P1.1…`, `aa.N` (light guns), `funnel.N`, `fire.N` (where fires start,
bow to stern), `hit.port.N` / `hit.starboard.N` (torpedo and shell strikes along the waterline), `wake.bow`,
`wake.stern`, `wash.N` (the screws), `ensign`, `jack`, `torpedo.*`, `depth.*`, `break` (where her back breaks: steam
and smoke pour from the gap), a carrier's `launch`, `land` and `lift.N`.

Clips: `sail` (loop), `fire.<turret>` and `fire.sec.*`, `broadside.heel`, `hit`, `list.port/starboard`,
`sink.bow`, `sink.stern`, `capsize.port/starboard`, `break` (a magazine hit: she breaks in two);
destroyers `torpedoes.port/starboard`, `depth_charges`; carriers `lift.N`; submarines `dive`, `surface`,
`periscope`, `torpedoes.bow/stern`.

**Where she breaks.** The first sinking showed her parting "along a straight, clean vertical line, flat plating on
both sides of a dark wedge, like a model sawn in two" (the art director, 2026-11-18: destruction must look broken,
never cut away). So her halves meet along a ragged line (`Yard.hull`, `tear`: by her beam, 0.6 to 2.6 m fore and
aft of the break; a submarine's is still 0, a clean cut). The frame at the break has its points thrown fore and aft
by turns and both skins share it: whole, she shows nothing; broken, each half ends in teeth of plating that fit the
other's. Her deck's edge is not thrown, so what stands on her deck is as it was; a scuttle or a seam near the break
belongs to the half whose plating it lies on (`Yard.half_of`, `Yard.jag_at`). Behind each ragged edge a fine model
has (`Yard.torn_ends`) the plating's thickness, a dark lining, a bulkhead a few metres in, two frames (the nearer
stands bare wherever the plating is torn back past it), her lower decks broken off short or long, and tongues of
plating bent inward: these reach past the break into the other half while she is whole and stand out of the torn
end when the halves part. Nothing that must show outside her can be hidden so: what is bent outward has to be a
part that moves. The deck's last strip on each half is therefore `tear.fore` / `tear.aft`, a turn part hinged
across her at the next frame, and the `break` clip heaves it up in its first third of a second (+ lifts the torn
edge of `tear.fore`, - that of `tear.aft`). The clip's event `steam` at the socket `break` asks for steam and smoke
from the gap until it goes under. A carrier's flight deck and hangar are still cut clean above her hull.

A submarine seen close: her tower's top is an open bridge inside a thin screen with a turned-out lip (the hatch, the
sight on its post and the periscope standards stand inside it), her deck gun is an open mounting on a pedestal with no
shield (`style="open"` of `Yard.turret`: its breech lifts with the gun), her light gun a single slender one, her
casing has free-flooding slots with round ends (Germany's in two rows, America's a row of arched limber holes) and a
deck laid in slats, with bollards, a capstan, hatches and her anchor in its bed. Germany's boat has the spray
deflector round the fore end of her tower and a direction-finding loop; America's a door in each side of her
fairwater. Parts, sockets and clips are as they were; only the plain (`far`) mesh keeps a solid block for the screen.

Her tower is plated (seams round it and up it, a row of rivets beside each: `plating` in `ships.py`), with small
flooding holes above its foot, and the foot curves out to the casing. She is the most streaked ship in the fleet (the
art director, 2026-11-18): rust weeps down from her slots, her bollards and her anchor's bed, each weep a dark brown
core with a softer orange-brown edge, some of them running into the dark band at her waterline; salt dries in a pale
chalky bloom along the edge of her casing, on the lower third of her tower and in runs down from the lip of her
bridge screen; a dark band lies above her boot topping where the sea washes her. (First built at about half
this strength, she "read new from the yard" from the battle camera: judge weathering on the picture of the whole
boat and on the sheet, not on the close looks.) Two close-up lessons from the same review: a weep under every
hole of a row, all of a length and crisp, reads as a dotted line of "little flowerpots", so the weeps under her
tower's holes are narrower than the holes, taper to nothing, and vary (half the holes none, most others a short faint run, one or two
long ones out over the curve of the tower's foot); and salt alone is a broad soft tongue, palest a quarter of the
way down its middle and thinning to nothing at its edge, never a wedge with straight sides. Her rust is her own colour, 8A4E28: her file says so in `rust`, and
a file without the key takes the usual 6E4A34. Her boot topping's top is level at 0.55 m (`boot` of `Yard.hull`: the ships' rule by the height of the deck
does not suit so low a side). Her torpedo doors lie under water (they had been drawn at the waterline: `Hull.side`
serves only above it), and the `torpedo.bow.*` and `torpedo.stern.*` sockets with them.

`Submarine_UK` is Britain's T class (83.8 m by 8.1; the historian's measurements of 2026-11-24), built by the same
`submarine` with the tag "UK" and these of her own in `ships.py`. Her hull is `TBoatHull`: saddle tanks give her
8.1 m at the waterline under a casing 2.8 m wide, so her side has a shoulder (rows of points crowd over it, one where
it meets the casing), her casing climbs to 3.35 m at her stem head, and her frames crowd toward each end and lean with
her stem, so her bow is smooth; its own `seams` keep the scribed plating lines clear of her two rows of holes. Group 1's
bow (`STEM`, `HC`, `_nose`) swells into a round bulb at the waterline, its most forward point, with a knuckle over it
and a vee above; the bulb carries the caps of her two bow tubes (`tboat_bow_cap`: oval doors 0.8 by 0.7 m standing
7 cm proud, hinged outboard, toed out 3 degrees). Her bridge is `tboat_bridge`: the 4-inch gun (`tboat_gun`: tapered
barrel with its jacket step and muzzle ring, cradle, breech, sights, handwheels and shoulder rests) on a round platform
flush with the casing's side, built onto the tower's front; the tower's front and the screen above it rake back 0.2 m
in every metre over the gun deck (`tboat_rake`); the open bridge at 4.5 m inside the screen, its windscreen panes on
the capping; one periscope standard to 7.86 m, narrow and with its after edge upright, its plates' butts upright,
the periscope heads at 8.3 m (`periscope.1` the slim attack periscope, `periscope.2` the search periscope); the W/T
mast and D/F loop abaft it; and at the tower's after end the round bandstand with its Oerlikon (`aa.1`). The jumping
wires run from a post at her stem head to the standard's front and from its back to her stern, an insulator near each
end, and a stem bar runs down her stem (`tboat_wires`). Her fore planes are housed folded up against the casing on the
surface: `planes.bow` tilts the pair, and each blade is a child of it, `planes.bow.port` and `planes.bow.starboard`
(0 housed as built, 80 rigged out level); `dive` rigs them out before it tilts them, `surface` folds them last,
`periscope` holds them out. Her tubes (`tboat_tubes`): six inside her bow and four outside it, two in her bulb and two
in bulges of the casing's side before her tower (`tboat_bulge`: the casing swells out round the tube, its top flush
with the deck's edge, its underside faired into the tank top, tapering away aft to nothing; a flat face forward with a
closed shutter and its hinge), toed out and firing forward, so `torpedo.bow.1-10` and no `torpedoes.stern` clip. Her
coats go by the month in her file's `schemes`: black to 1940-03, black with a green cast to 1942-05, then Admiralty
dark grey 507A, which is her own paint; all matt. Two more boats are in `BUILDERS`: `Submarine_UK_1940`
(`submarine("UK", fine, year=1941)`: Group 1 with the open rail and a machine gun each quarter in place of the
bandstand) and `Submarine_UK_G3` (`submarine("UK", fine, group=3, year=1943, radar="291")`: a fine stem with the bow
pair set back in cheeks, bulges of their own, the pair beside her tower in bulges turned to fire aft, one in her stern
(`torpedo.stern.1-3`), welded plating and the turning radar of 1943). Which one the game shows goes by the battle's
month, as a carrier's deck park does: `Submarine_UK`'s file lists them,

```
"models": [{"model": "Submarine_UK_1940"}, {"from": "1942-01", "model": "Submarine_UK"}, {"from": "1943-01", "model": "Submarine_UK_G3"}]
```

and the last entry whose month has come is the one; `radar` "286" or "291" gives the aerial of the year.

Her weather is her own (in `submarine`): little wear on her plating; a dark band where the sea washes her, from the
top of her boot topping 0.35 m up her side, strongest on her upright plating and faint on the tops of her saddle tanks
(`wash` in `weather`: it is mostly soot, with a little rust, so it reads as wet dark paint and never as red
antifouling); her boot topping nearly black low down. Rust weeps from her holes in clusters of two to four with bare
plating between, each one a brown core (0.8 rust, 0.75 darkening) with fainter shoulders (0.5, 0.45), narrowing to a
third of its width and dying out before its foot, so it is darker than the grey beside it and never an orange
pinstripe (r-b about 20-35 in a picture). Most that cross her saddle tank stop on its upper rows; about a quarter run
on, faint, to the band. A weep that crosses the sharp edge where her casing meets the tank top is laid in two pieces
there, so neither piece takes the other face's light. Under her tower's holes half the holes have none, most have a
faint run of 3-8 cm and one or two each side run long over the foot's curve. A chalky bloom of salt lies under her
deck's edge, in runs of 1 to 12 of her frames with gaps of 1 to 8, its foot wandering a row up and down along her
length and kept clear of the weeps from her upper holes; broad soft patches of salt (0.2-0.35 at their palest) over
the tops of her saddle tanks; on her tower a few broad faint runs from the screen's lip and two or three uneven
patches along each side above the holes at its foot; her hull's salt is half the usual strength. Her plates' butts
are upright seams on her own leaning frames every 3.5 m, staggered by strake, over her whole length from stern to
stem (`lay_butts`), kept clear of her bow caps, her anchor's bed, her fore planes' glands and, on Group 3, her cheeks
and her stern tube; two strake landings run down each side of her bow (`landing`; one on Group 3): riveted on Group 1,
plain welded lines on Group 3. Group 3's stern tube lies in a fairing under her counter built as her side bulges are
(`tboat_bulge` with `centre`: one cap, hinged to port), painted by height like her hull, its muzzle in its after face.

`Submarine_JAP` is Japan's Type C1 fleet boat (the I-16 class), 109.3 m by 9.1, on her own lines (`KaidaiHull`, by the
share of her length from her stem head, `kd_x`): a round hull under a narrow casing 3 m wide, the round showing from
her waterline to the crease at the casing's foot 1 m up amidships; her casing 2.1 m over the water amidships, climbing
from 0.3 of her length forward to her stem head 4.6 m up over a straight stem raked 26 degrees, with a net cutter; a
narrow round counter. Black all over and matt: her paints are rougher than the usual (`info.rough` (0.8, 0.92), which
`stage.ship_look` reads), or the sky lies on her as a satin sheen. What stands on her is built by the `kd_` functions:
`kd_tower` (the long low fairwater, its rounded front leaning back, the bridge screen with its lip, the step down to
the railed platform of the twin 25 mm, `aa.1`, and the low faired tail dying into the casing; plated and riveted,
the tail too, a row of holes along the foot and round the tail's sides, the foot flared into the casing in one ring
round tower, platform and tail; a waist-high rail along the after bridge), `kd_gun` (the 14 cm abaft the tower,
`turret.A` and `turret.A.gun.1`, stowed forward), `kd_masts` (two W/T masts on tabernacles at the ends of the tower,
`mast.fore` and `mast.aft`, 0 raised: `dive` houses them, `surface` raises them again, `periscope` keeps them
housed), `kd_planes` (her bow planes, housed folded flat against her side: `planes.bow` and the blades
`planes.bow.port` and `planes.bow.starboard`, 0 housed, about 98.7 rigged out, each hinged along her skin so the
housed blade lies a centimetre off it, its gland nearly flush and a seam drawn round it) and `kd_deck` (the capstan,
the hatches, the torpedo loading hatch, the gun's working platform, the ready-use locker, cleats, her anchor's
pocket). Her ensign is hoisted on the staff at the after end of her bridge (the staff at her stern is a fitting
only, with its stern light). Eight tubes in her bow, `torpedo.bow.1-8`, none aft, so no `torpedoes.stern` clip.
`Submarine_JAP_1944` (`submarine("JAP", fine, year=1944, radar="22")`, `kd_late_fit`) is her fit from mid 1944: the
Type 22 radar's two horns, one over the other on a trunk at the bridge's front, about 1 m over the screen; the E27
detector's hoop on a post at the after end of the bridge; a single 25 mm (`kd_single25`) on the bridge's after corner
(`aa.2`) and another on the after casing (`aa.3`); and more rust. `Submarine_JAP`'s file lists them,
`"models": [{"model": "Submarine_JAP"}, {"from": "1944-06", "model": "Submarine_JAP_1944"}]`.

Her weather (the review of 2026-11-24 found her, from the battle camera, one clean black slab): rust 6E3B22 and salt
BEC0BB (`info.rust`, `info.salt`); her black faded in broad uneven patches up her casing's side and her tower and
along her deck's edges (`jap_fade`), none of it lower than 0.4 m over her boot topping and full only from 1 m up, so
she is black down to the water with no pale tide line (the third review: one read as a dashed white boot topping); the
band where the sea washes her a little rusty and darkest of all. Her casing's slots run from f 0.965 to f 0.05, spaced
wider where the casing narrows, clear of her gun's platform, her bow planes, her bollards and the two ends of her
tower's foot (the big low ones a metre clear of those, where her longest weeps spread). Her longest weeps, five or six
a side spread along her (from a bollard forward and one aft, the two ends of her tower's foot and an upper slot or
two; `streak`'s `hold`), are 0.18-0.24 m to either side, seven points across for a rounded profile, a rusty brown that
holds its strength down her casing to the crease and spreads below it into a soft darker fan down the round of her
hull into her band. The rest weep from her slots in clusters of two to four with bare plating between, one hole in two
in the last metre and a half at each end of her tower's foot and near her bollards and hawse, one in four of the lower
row and hardly any of the upper abreast her tower: no wider at the head than the hole (0.05-0.1 m to either side),
most short (0.1-0.4 m) and faint, one or two a cluster 0.5-1 m; two or three a side run on over the crease, narrowed
and darkened below it, dying within a metre (`cross`); the big low slots on the round weep darkened, never lighter
than her black (`dim`); under her anchor two or three, one clearly the longest. Salt: the bloom under her deck's edge
in runs of 3 to 14 frames, each swelling and dying away smoothly with no edge to it; six to ten broad faint runs a
side down her casing's side from the deck's edge, stopping just over her upper slots; a few faint soft patches on the
round of her hull, 0.05-0.1, with no regular spacing; long faint streaks along her deck, most on her forecastle; on
her tower soft patches low along each side (0.15-0.26) and two to four broad runs a side from the screen's lip, each
its own length (0.8-2.5 m), one or two to the foot, wider and fainter. Her plating runs on to her stem and her counter
(the third review found her bow and stern plain plates): forward of x 46.7 and abaft -44 the seams at 0.32 and 0.735
of her side and the line of her casing's foot run on as riveted landings, and her butts, 3.5 m apart in each strake,
run on with them, riveted there, clear of her hawse, her bow planes' glands and her weeps. Her insulators are brown
porcelain (7A6A58).

`Submarine_ITA` is Italy's ocean boat of the Marconi class as built (1939-41), 76.5 m by 6.8 over her side bulges, on
her own lines (`ItaHull`, by the share of her length from her stem head, `ita_x`): 1.9 m of freeboard amidships rising
to 3 m at her stem head and falling to 1.2 m at her stern (`sheer_aft` below nothing); a casing 3 m wide narrowing to
a flared vee at her stem and 0.6 m at her stern (`ItaHull.HC`); a soft bulge, 0.2 m, along her waterline between 0.2
and 0.8 of her length. What stands on her is built by the `ita_` functions: `ita_tower` (11.5 m long and 2.6 m across,
its front a half round the whole way up leaning back a little, a spray ledge round it at 55% of its height, the screen
3.6 m over the casing with its lip rolled out, the bridge 1.1 m under that; the plated periscope fairwater in the
bridge's after half with the two standards' heads out of its top, the forward one taller, `periscope.1` and
`periscope.2`; the after step 0.8 m lower inside its bulwark; the compass, the torpedo sight's 1 m post, a voicepipe,
three scuttles in the front, the D/F loop to starboard, ladders, a ready-use locker on the step (where a door into the
tower would have been only a crawl hole), the ensign's staff at its after end and her two code letters on each side;
plated and riveted, a row of holes along its foot), `ita_twin13` (a twin 13.2 mm Breda in a well at the front of the
bridge, x 6.0, well 0.42 deep in the round of its front so that nothing pokes out of it, and another on the step,
`aa.1` and `aa.2`: `aa.mount.N.guns` lifts the guns upright, `aa.mount.N` lowers the mount 2.3 m into its well and
`aa.lid.N` shuts the lid over it; `dive` houses them, `surface` raises them again, `periscope` keeps them housed),
`ita_gun` (the 100 mm/47 at 0.32 of her length on its round platform flush with the casing, open, no shield,
`turret.A` 150 degrees each way and `turret.A.gun.1` -5 to 40), `ita_planes` (the fore planes housed folded up against
the casing, 0 housed and 78 rigged out, as the T boat's; the after pair under her stern), `ita_tubes` (four bow and
four stern, only their shutters' outlines), `ita_stern`, `ita_bow` (the net cutter, the jumping wire's fore end) and
`ita_deck` (the oblique loading hatches and round hatches at 0.10 and 0.86, the induction grilles, the vent mast
folded in its trough, the ready-use locker at the tower's foot, the anchor's pocket to starboard and its hawse, the
stanchion sockets). The pocket is a recess, not a hole: its back in paint `pocket` (her side's grey at 0.48), lined
dark above and in her grey below, the anchor housed in it (shank, crown, flukes) in `gunmetal`; the stanchion sockets
low collars in her deck's paint, and her bollards in it too, so in her light grey her fittings are grey and not black
studs. She carries no rails at sea; only their sockets show. Her coats by the month (`schemes`): the light grey with
her code letters white (our own pair, "RT") from 1939-06; the same grey with the letters painted out from 1940-06; the
Atlantic dark grey from 1941-01, which is her own paint here. In the light grey her fittings are `gunmetal` 8E9496, a
grey, not near black. The letters are in paint `code.on`, which weathers as the tower's wall under it (`weather` takes
`code` as `upper`), so painted out they are gone, with no ghost of them in the dark coat; each stroke is its own strip
a few millimetres off the one before (two strokes of one paint overlapping in one plane shaded each other black).

`Submarine_ITA_1942` is the same boat with her tower cut down, as the Atlantic boats were at Bordeaux from 1942: its
screen 3.0 m over the casing rather than 3.6, its after end at x -3.45, the after step low and open with no bulwark, a
railing round it with a gap at the ladder; her Bredas in the open on fixed pillars (`aa.mount.N` fixed, no wells and
no lids: `dive`, `surface` and `periscope` lift only their guns); no code letters; the Atlantic dark grey only; and
from 1942-09 the Metox search receiver's aerial, a wooden cross on a post on her bridge (`radar.1`, in her file's
`fits`). Her file is `Submarine_ITA`'s `models` list's second entry: `[{"model": "Submarine_ITA"}, {"from": "1942-01",
"model": "Submarine_ITA_1942"}]`, so the game takes her by the battle's month. The Marconi stands for the whole family
of Italy's ocean boats in the Atlantic (the Marcello, Marconi and the like): at the battle camera's distance they
differ by a few metres of length and the shape of a tower that was cut down on all of them alike, so there is no
Marcello of her own.

Her slots are holes, not marks: two rows of long low slots in bays of four to seven with a gap of a pitch or two
between bays and gaps where her tanks end (f 0.25 and 0.75), by her bollards and at the two ends of her tower's foot;
0.75 m long at a 1.6 m pitch through her middle, 0.48 m at 1.25 m forward of f 0.2 and abaft f 0.8; the lower row only
from f 0.25 to f 0.75. Their insides are paint `hole`, 0B0B0C, which the pictures draw with no sheen at all
(`stage.ship_look`) and the game should draw unlit, so that in her dark grey a slot reads as a hole (45 or darker in a
picture) and not as a raised pad catching the sky.

Her weather follows the T boat's lessons for a dark grey boat and the Japanese boat's for reading from the battle
camera. Her side: a band 0.35 m deep, dark rather than rusty; her grey faded in broad uneven patches (`ita_fade`,
0.02-0.12, none in the lowest 0.4 m, palest toward her deck's edge) and dulled in patches between them (`ita_grime`,
up to 0.14 darkening), so it is mottled and not one even grey; the bloom under her deck's edge at 0.45-0.65 and her
side's salt at 0.9 of what it carries; six to ten broad faint runs a side down her casing's side from her deck's edge
(0.15-0.25). Her longest weeps (`streak`'s `hold`), six a side: from a bollard forward and one aft, the two ends of
her tower's foot and two upper slots amidships, 0.22-0.3 m to either side, seven points across with the middle three at
full strength (`broad`), so that the core is 0.25-0.35 m across, wandering a little, a dark brown (core 0.84 rust and
0.92 darkening, shoulders 0.58 and 0.74). The second review of 2026-11-24 found them, all six from her deck's edge into
her band, alike in length, strength and spacing with a core two or three pixels wide, reading from the battle camera as
ruled pinstripes or frame ticks. So only the two at the ends of her tower's foot run on into her band at full strength,
spreading over their last 0.4-0.5 m (`fan`) into a soft fan 0.6-0.8 m to either side at about half of it, each with a
narrower, fainter one beside it toward the tower's middle that dies a third of the way down (rust gathers there in a
pair); the others stop 40 to 75% of the way down to her boot topping, on one of her side's own rows, each its own
strength (0.6-1.0 rust), holding over their first half or so and dying before their foot. The rest weep from her slots
by bays: a short bay in three none, a long bay always; in a bay half the holes none. One a bay is long (0.9-1.6 m
where her side allows, 0.14-0.2 m to either side and at most 0.4 of its slot, `broad`), and so are about half the
other weeping holes of her upper row and a quarter of her lower row's; each holds its strength over its first two
thirds (`keep`) and then dies, the upper row's three in five on into her band at part strength and the rest on a row
just over it, the lower row's into it. Most of the other weeping holes give a middling run (0.3-0.6 m, fainter, broad
too) and a few a faint run of 3 to 15 cm no wider than the hole. Each fades in under its hole (a weep at full
strength right under the lip read as a crisp wedge, "a dotted line of little flowerpots"); all are brown through and
through (core 0.8 rust and 0.91 darkening, shoulders 0.54 and 0.72), about 80,69,66 at the core in a picture with the
sky's sheen on it. Her side from the slots to her band is short (0.6 m from the upper row amidships, 0.2 m from the
lower), so from the battle camera these show as 15 to 20 brown runs a side besides the held ones, and her hull pixels
there are about 1.5% warm (red over 1.15 times blue: 0.46% before this). Every weep of hers loses its rust faster than
its darkening, as it fades along it and to either side (rust as the 1.6th power of how strong it is there), so it
stays a brown darker than the grey out to its edge and its foot: rust and darkening faded alike made each fading edge
lighter and redder than the paint, salmon pink. A bollard her longest weep runs from has that one only; from most of
the others a soft broad run that dies half way down. Under her hawse one long held weep, clearly the longest there, and
one or two short faint ones beside it; these and the bollards' are seven points across (`streak`'s `seven`), soft with
no edge, not two thin parallel lines. Her tower (the second review: from the battle camera one clean grey box, all its
weathering too small or faint to see): its own fade over its upper half; two to four salt runs a side from the screen's
lip, 0.45-0.6 at their palest and 0.22-0.35 m to either side with a broad core (shoulders at 0.7 of the width carrying
0.6 of the middle's), one or two to the foot (0.35-0.45, 0.3-0.4 m), each stopping on the spray deflector where it
meets it and kept off the scuttles, the side lights, the ladder and the code letters; soft patches low along each side
(0.3-0.45) clear of the runs; rust weeping from the after end of the spray deflector on each side (0.75-1.05 m), from
under it below each side's after scuttle and from under each side light down to the deflector; the small holes along
its foot half weeping nothing, most of the rest a few centimetres, one or two a side 0.2-0.35 m and two a side long
(0.6-0.9 m of rust, 0.07-0.1 m to either side, core darkening 0.95: there is only 0.36 m of wall under the holes, so
each runs strong down it and over the foot's curve to the fillet's edge, and spreads along the fillet); and the fillet
at its foot dark (with salt on it, it read as a pink pinstripe). From the battle camera three to six streaks a side
show on its wall, 10 to 35 levels off the wall beside them. Her deck: the walkway worn greyer along her
middle line, her deck faded toward its edges in broad patches, long faint salt streaks along it (0.18-0.34). Her
insulators brown porcelain (7A6A58); her paint matt (`info.rough` (0.72, 0.88)).

`Submarine_SOV` is the Soviet S class (Series IX-bis), 77.75 m by 6.4 over her saddle tanks, on her own lines
(`SovHull`, a `TBoatHull` with one group of tables, placed by the share of her length from her stem head, `sov_x`):
1.6 m of freeboard amidships rising to 2.75 m at her straight raked stem and falling to 1.2 m at her stern; saddle
tanks from 0.25 to 0.75 of her length, their tops rounding in to the casing at the crease (`SovHull.SH_SHARE`). What
stands on her is built by the `sov_` functions: `sov_tower` (the fence from x 7.6 to -0.4, 3.4 m over the casing and
2.2 m across, its front rounded and raked 10 degrees, an 8 cm lip and no glass, the bridge 1.1 m under its top; the
attack periscope's standard at x 4.28 and the search periscope's at 2.72, `periscope.1` and `periscope.2`; the low
after enclosure to x -4.6, its deck 1.4 m over the casing inside a bulwark 2.4 m over it; compass, sight, voicepipe,
two scuttles a side and a lamp, ladders, a ready-use locker, the ensign's staff; plated in uprights every 2.1 m, a
row of holes along its foot; its seams' belt has a point at every point of its plan, `plating(on_plan=True)`, so that
it lies on the facets of the half round and never across them; her number "С-56" in a dull off-white D6D2C6 with a
Cyrillic С, 0.75 m high, centred at x 4.9 on each side, on a panel of her tower's grey, `code.patch`), `sov_gun` (the
100 mm on its 2.2 m platform at 0.297 of her length, `turret.A` 150 each way, `turret.A.gun.1` -5 to 45),
`sov_45mm` (the 45 mm on the enclosure at x -2.6, `aa.mount.1` trains, `aa.mount.1.gun` lifts, `aa.1`), `sov_dshk`
(the DShK 12.7 mm machine gun on a demountable pedestal on the bridge's floor at the main fence's after end, x -0.05,
to port of the ensign's staff, its receiver 0.3 m over the fence's lip, a barrel of 1.07 m finned over its first
third, a ring sight on its post, a small round ammunition drum on its left: `aa.mount.2` trains, rest astern,
`aa.mount.2.gun` lifts -10 to 85, muzzle `aa.2`; her file's `fits` has it from 1942-01, and the game leaves it off
her before then), `sov_masts` (the two wireless masts at 0.38 and 0.6, folded down for `dive` and raised again for
`surface`), `sov_planes` (the fore planes at 0.07, hinged 0.35 m over the water, blades 1.9 m long and 1.4 m wide,
housed folded up; the after pair at 0.96), `sov_tubes` (four bow and two stern shutters), `sov_stern` (two screws at 0.93, the rudder at
0.985), `sov_bow` (the stem head's post for the jumping wire, which runs stem, fore mast, fence, after mast, stern in
four lengths `wire.1`-`wire.4` that drop away for `dive` and come back for `surface`) and `sov_deck` (the oblique
loading hatches at 0.2 and 0.86, round hatches, the diesel grilles at 0.56-0.62, bollards and fairleads, the anchor
housed in its pocket to starboard at 0.093, a rail abreast the gun only, the stanchion sockets). Her slots, small
(0.48 by 0.12 at a 0.6 m pitch) in bays, and her weather follow `Submarine_ITA`'s path (`itl` in `submarine`), with
her own: a redder rust 6E3A1C and the chalky salt BEC0BB; weeps with more rust and less darkening (`SOV_WEEP`, core
1.0/0.48, shoulders 0.78/0.36; on her tower `SOV_WEEP_TOWER`, browner), each fading in under its hole; round
limber holes along the tanks; her tanks welded: plain seams with no rivets (as Group 3's), landings along her side's
0.14 and 0.34 rows from 0.2 to 0.8 of her length and butts every 3.5 m in the three strakes between her boot topping,
those landings and the crease, each strake's half a plate from the next one's, clear of what `laid` holds (weeps and
their fans, limber holes, slots; a seam may cross a patch of salt, her skin's own points under it: `limbers` lists
what it may cross), weathered as the plating under them and a little darker; riveted butts on her casing's strakes
and at her ends, plumb there. Her slots' weeps by bays (`sov_bay`): about a third of the middling ones dropped; the rest
long (0.5-1.6 m, under the hole 0.06-0.09 m to either side and never wider than half the slot, widening to 0.11-0.15 m
two fifths of the way down, then tapering out), middling (0.1-0.5 m, 0.035-0.05 m, soft) or short, each fading in from
nothing over its first third, and no two neighbours ending alike (their lengths at least a quarter apart). Five in six
of those that reach her tanks' crease stop on it and the rest die within 0.055 m under it as a small spreading stain
(2.5 times as wide, rust 0.3, darkening 0.6); only her held weeps (the ends of her tower's foot, two bollards and three
slot bays a side) run on over the crease and down the whole tank side into her band, each a soft brown fan 0.5-0.7 m
to either side at its foot (under the crease rust 0.92, darkening 0.5, at its full spread 0.2 m over her boot topping,
and no dying at the crease). The pair at each end of her tower's foot a main weep and an inner one of half its width
and strength that dies a third of the way down, both soft (seven across, outer shoulders at 0.4) and wandering; a rusty
grime over the round of her tanks, 0.25-0.6, in broad patches streaked frame by frame (`sov_grime`, drawn straight
between her side's own frames as her skin draws it, so a streak's edge matches the skin under it), a little of it up
her casing's foot; her band dark but less so than Italy's; salt patches on her tanks' tops in her tanks' paint
(`lay_rows(paint=)`); the bloom under her deck's edge at 0.5-0.7 in runs of 3 to 12 frames, each run laid along the
margin of her waterway too, where the sea runs off her; her casing's side and deck faded and grimier than Italy's, a
worn walkway and faded edges along her deck and salt streaks on it; her tower faded over its upper half (lightly, so
that its runs show against it), its runs and weeps laid on its flats only (broad soft salt tongues at 0.55-0.72: one
across her number, two or three abaft it, one or two of them to its foot, one down her after enclosure; one long and
one short weep under its scuttles, none under its lamp; both freeing ports at the bridge's floor weeping, each its own
length; the scupper at the enclosure's round end). (The third review, 2026-11-25: her slots' weeps were little
flowerpots, crisp wedges at full strength under every lip; the weeps that crossed the crease read as orange slashes on
her tanks' sky-lit tops; she read far cleaner than the German boat (1.8% of her hull warm from the battle camera to
its 9.9%); and close up her tanks were one blank sheet. Now 5.5%, and 1.5% on the broadside.) Her casing's side above
the crease is `hull.side` (565E6A, her tower's grey; `Yard.hull(side=...)` paints those faces, and it weathers as
`hull`), her tanks below it `hull` (454B55). Her coats (`schemes`): the prewar light grey 7C858C all over from 1939-01, her number white, and the wartime
greys (upper and casing side 565E6A, hull 454B55, deck 3E4448, boot topping 1E2023, antifouling 6B2F26) from 1941-07,
which is her own paint here, her number D6D2C6. Not by the month, her file's `variants` (paints the game may choose
for a boat whatever the month: `in_month(m, month, variant=...)` paints them for the pictures): "number painted out
(Baltic)", her number's strokes and its panel both 5E6672, a fresher grey than her tower's, so the panel shows faintly
and the number not at all.

`Submarine_FRA` is France's 1,500-ton ocean boat, the Redoutable class (92.3 m by 8.1 over her saddle tanks; the
historian's measures of 2026-11-25), on her own lines (`FraHull`, a `SovHull` placed by the share of her length from her
stem head, `fra_x`): 2.0 m of freeboard amidships, rising from 0.3 of her length to 3.2 m at a sharp stem nearly upright
and falling to 1.3 m at a low pointed tail; a casing 2.6 m wide (3.4 m over her two tube mounts, 2.8 m round her gun) on
saddle tanks from 0.15 to 0.8 of her length. What stands on her is built by the `fra_` functions: `fra_tower` (from 0.355
to 0.47 of her length, 10.6 m at its foot and 2.2 m across, flat-sided with a little tumble-home, its rounded nose leaning
back 15 degrees; the open bridge in its forward half inside a screen 3.4 m over the casing with a turned-out lip round its
front; the periscope fairing in its after half, a tapered sheath 3.2 m long to 5.6 m over the casing, its front sloping and
its back upright, so that the profile is two steps, the periscope heads out of its top, `periscope.1` and `periscope.2`;
the step down to the after platform; the two telescopic W/T masts, `mast.fore` at the bridge's front and `mast.aft` on the
fairing (slide parts, 0 raised: `dive` lowers them and takes in the jumping wire, `wire.1-3`, `surface` raises them,
`periscope` keeps them down; the after one stands 6.8 m over the casing, not 6, so the wire clears the periscope heads);
binnacle, sight, hatch, voicepipe, a navigation light in its box each side, ladders, the ensign's staff; plated and
riveted, a row of holes along its foot), `fra_gun` (the 100 mm/45 at 0.28 on its 2.6 m platform, 7 m clear of the tower,
open with no shield, a tampion in its muzzle, the layer's and trainer's wheels and seats, the ready-use locker abaft;
`turret.A` 150 degrees each way, `turret.A.gun.1` -5 to 40), `fra_hotchkiss` (the twin 13.2 mm on the after platform, a curved box
magazine on each gun, `aa.mount.1` and `aa.mount.1.gun`, muzzles `aa.1-2`), `fra_mounts` (her two trainable tube mounts, inside her casing and
not tube banks on deck: a bolted turntable flush with her deck, 3.2 m across at 0.52 and 3.4 m at 0.765, the tubes lying
fore and aft under it, three 550 mm forward, two 550 mm and two 400 mm aft; parts `tubes.1` and `tubes.2` train 100
degrees each way, sockets `torpedo.tubes.N.k`, clips `torpedoes.port` and `torpedoes.starboard` as a destroyer's),
`fra_windows` (each mount's window in each side of her casing, from the crease at its foot to just under her deck's edge
and as long as the tubes' sweep needs: `fra_reach`, the outer tube's muzzle at 100 degrees, so that no tube passes
through her plating as it trains; her skin cut away on its own frames and rows, faces straddling an end clipped there,
the opening lined in her casing's paint, its corners rounded, a riveted doubling frame round it, and the recess behind
in `recess`, a dark grey: the review of 2026-11-25 found black slabs. The tubes in it are a lighter grey, `tube`, banded
`tube_band`, on a cradle under the turntable, so that from abeam they read as grey cylinders in a dark recess), `fra_planes` (the fore planes at 0.08 housed folded up flat against her casing, rigged out for
`dive`; the after pair under her stern), `fra_tubes` (the four bow shutters' outlines under water; no stern tubes, so no
`torpedoes.stern`), `fra_stern` (two screws at 0.93 on short shafts in bossings, the rudder at 0.985), `fra_bow` (no net
cutter: the jumping wire's post at her stem head, a stem bar) and `fra_deck` (the inclined loading hatch at 0.12, hatches
at 0.22, 0.62 and 0.875, the battery's ventilation mushroom at 0.58, the capstan, bollards and fairleads, an anchor housed
in its pocket each side at 0.03, guard rails 0.10-0.30 and 0.55-0.72, the diesels' louvred mufflers on her sides at the
waterline at 0.82-0.86, sooty). Her slots (0.6 by 0.12 m at 0.82 m, in bays; three rows on her fore casing before her
tanks begin) and her weather follow the Soviet boat's path (`sov` in `submarine` covers her too; `fra` marks what is hers),
with her own. The first look (2026-11-25): on her light blue-grey the Soviet boat's red rust read orange, her held weeps
lay down the sky-lit tops of her tanks as long brown slashes evenly spaced, and the rusty band at her waterline read as red
anti-fouling riding over it. So her rust is a dark brown, 5E3F2A; the grime on her tanks is the Soviet boat's in that
brown and darkened besides (0.45 of it), since rust alone on a sky-lit top reads pale and pinkish from above.
The review of 2026-11-25 found her new from the yard, and what weathering she had ruled. Now: broad grime patches up her
casing's side and her tanks' sides (`fra_grime`: 0.1 to 0.36 darkening with a little rust, 4-12 m long and streaked frame
by frame, less toward her deck's edge) and her fade stronger where the grime is not; a wet band at her waterline visibly
darker, its top soft about 0.5 m up; her weeps a brown 20-30 levels darker than her grey (`FRA_WEEP`, `FRA_HELD`), never
a 45-55 level bar. Six to eight held weeps a side, each its own length, from two bollards, her hawse (the longest, down her
bow's flat side), the two ends of her tower's foot, a slot bay and a lower corner of each mount's window: down her casing's
side to the crease, faded in and holding (`to_crease` of `streak`), and from there `fra_fan`, a soft fan on over her tank's
sky-lit top, straight down the skin on her own frame with 3-5 cm of wander, spreading within its first third to 0.3-0.7 m
to either side, seven points across with faint outer shoulders, its points on her skin's own facets between her rows (a
narrow run there read as a brown cord turning diagonal); only the pair at her tower's foot reaches her band. Her slots weep
by bays (`sov_bay`): one long a bay, 0.8-1.5 m of her skin, down to the crease and on as a small fan; a third of the middling
and half the short ones left out; where her upper row runs alone toward her ends one weep in two or three holes and one long
a stretch; her fore casing's three rows the same, by their own bays. Rust rings at the feet of her deck fittings, her
walkway worn darker as well as greyer. On her tower (`fra_tower`) a weep fades in from nothing over min(0.35 m, 0.3 of its
length), spreads to its full width over its first 30%, carries 1, 0.85, 0.45 and 0 of its core across at 0, 0.38, 0.72
and 1 of its width, wanders 3-5 cm, and is 19-28 levels darker at its core; of the holes along its foot half weep nothing,
most a faint run narrower than the hole, one or two a side long over the foot's curve; its salt runs two to four a side,
unevenly spaced, each its own length, one or two to its foot, and no weep hard beside one. The panels weather as the wall
does by where they are, the number's strokes alike: a salt run or two, a faint weep, the grime of the foot along their
lower edge. Her nose has its upright butts and rivets; the fairing its plating (upright butts staggered strake by strake,
rivet rows, rungs up its after face, drain holes low on its sides), faded over its upper half, grimy toward its foot, salt
runs and a short rust weep from its top. Her capstan gunmetal grey.
The second review of 2026-11-25 found her weathering unreadable from the battle camera, her anchor a flat decal and her
tail a bevel. Now: her anchor's pocket (`fra_pocket`) is a real recess 0.28 m deep, her skin cut away on its own rows
(0.34 to 0.6 of her side) and frames, its four inner walls shaded by their facing (the upper one in shadow, `pocket.rim`;
the lower lip lit, in her hull's paint), its outer edge flush with no proud rim, a dark round hawse hole at its top; in it a
stockless anchor in gunmetal, its shank 0.12 m square, its crown and two flukes 0.1 m thick filling the lower half; a brown
held weep from its lower lip, the longest on her bow. Her deck's hawse openings have a gunmetal collar and are dark only
inside. Her tail's frames crowd toward her stern (every 0.25-0.4 m over the last 6 m, a few centimetres at the tip), her
tail is round in plan, her casing's side rounds into her deck's edge over her last six metres, and `fra_tail_faces` turns
outward the faces of her overhanging counter that `Model.skin` had turned inside out (they folded 170 degrees against their
neighbours and read as a dark bevel). Her held weeps down her casing's side are broad (`broad`: a core 0.25-0.3 m across)
and keep 0.85 of their width down to the crease, where `fra_fan` takes them on at that width and strength, rust over
darkening (0.62 and 0.26 at its head, the rust as the 1.6th power of its strength), widening over its first third, each of
its seven lines dying at its own length over its last 40%; a fan is laid only under a weep that was laid. Her bow quarter
and after casing (`fra_end`, forward of 0.15 and abaft 0.8 of her length) carry grime patches of their own, 0.12-0.42, and
a stronger fade between them. Her tower: two or three held weeps a side (`held` of its `weep`: under each light box and
from the freeing ports at the bridge's floor), cores 0.25-0.35 m across, 0.8-1.6 m long, rust 0.45 as the 1.6th power of
their strength and darkening 0.18 (at 0.6 and 0.42 a core came out 45 levels under her light grey from the battle camera,
a near-black dash; 25-30 now); a broad uneven grime over the lower third of its walls, 0.1-0.2 darker at the foot. Its
panels a dull white, CCC9BE, on a grid fine enough to carry a weep (0.06 by 0.075 m): along their foot the grime of the
tower's, 0.3 darker from the deck up to the wall's third ring, just over their lower edge, and dying straight to nothing at
its fourth, 0.44 m higher, all round the tower (`panel_foot`: their grid is painted in the wall's grey in her other coats,
and grime held to their width, even fading out half a metre beyond their ends, showed their outline there, as did a band of
any other shape on their fine grid than the wall's rings can carry); one or two brown weeps from their top, 0.08-0.12 m to either
side, one over the white; a salt run or two on the red and the blue only, 0.3-0.45; the wall's fade over their upper half, none at their edges.
Her coats by the month (`schemes`): blue-grey 7D878D on her tower and casing, her hull 7A848A, her walkway 656D72, her
pennant number "Q 170" white high on her tower, from 1939-01; the number painted out from 1939-09; the tricolour panels on
her tower's sides from 1940-07 (blue forward, a dull white, red: three upright stripes 0.85 m wide from just over the holes at its
foot to under its lip); the panels painted out from 1942-12, her own paint here. Her number lies wholly on the panel, each
stroke cut exactly at the stripes' edges (`code.over.red`, `.white`, `.blue`: her number's colour in the coats that show it
and the stripe's own in the coat of the panels), and each leg of a stroke is a strip of its own where it turns sharply: the
first look found a grey "Q 170" over the tricolour, then a blue notch where a square-ended piece poked into the white. Not
by the month (`variants`): "darker grey (some boats, 1940-42)", the panels with it; a variant may carry `from` and `until`
(this one 1940-07 to 1942-11), months outside which the game does not lay it, so that it never shows the panels in her
other coats nor light grey panels on her darker tower.
`Submarine_FRA_1943` is her fit as refitted in America in 1943 (`submarine("FRA", year=1943, radar="SJ")`; her file's
`models` is `[{"model": "Submarine_FRA"}, {"from": "1943-09", "model": "Submarine_FRA_1943"}]`): `fra_tower(late=True)`
cuts her bridge's screen down to 2.8 m over the casing and her fairing back to two slim periscope standards braced
together, with no masts and no jumping wire (no `mast.*` or `wire.*` parts; `dive`, `surface` and `periscope` without
them); the SJ surface-search radar's bedspring, 1.0 by 0.5 m with a lattice back, on a mast at the bridge's after end, its hub
0.6 m over the standards' tops so that it turns clear of them and of the housed periscope heads (`radar.1`, turning) and the SD's pole aerial over it (`radar.2`); a 20 mm Oerlikon in a railed bandstand (a rail ring 1.0
m across its middle, `fra_bandstand`) before her tower at 0.35 and another on the after platform in place of the twin
13.2 mm, their muzzles `aa.1-2`; the 100 mm as before. Dark grey 4C5257 all over, matt, her weeps darkened more on it
(`FRA_WEEP_LATE`) and her salt lighter (0.55 on her tower, 0.6 on her side: at full strength the runs from her tower's
lip and the salt under her deck's edge read as white bars and lines); no panels, her number "Q 168" small and light on her tower. Not by the month: "near-black upper works
(some boats, 1943-45)", 2A2D30.

**Streaks: what lies on a skin.** Weather in these files is a number at each point (`wear` toward rust, `soot`
toward black, and where a model carries any, `salt` toward a pale grey: `info.salt`, D2D5CF if it is not given), so
a streak finer than the skin's own points needs points of its own. It is a ribbon lying on the skin, three points
across (`Model.band`, or `Model.ribbon` along a line): its middle points carry the rust or the salt, most at its
head, and its edges none, so it fades to either side. With `core` a ribbon is five points across (`Model.bands`
takes any number of lines): a weep of rust has a middle line and two shoulders that carry rust and darkening, and
edges that carry none. Five things keep it from showing as a panel, and the first four were each found by a picture
from 6 m:

- No two things lying on one skin may overlap: neither can show through the other, and where they share a triangle
  of the skin they fight. So the casing's salt lies on the rows above her slots, where no rust runs; a weep is made
  narrower, or left out, where it would touch the one beside it (`laid` in `streak`); the tower's bloom lies between
  the weeps from the holes at its foot.
- Its paint is the skin's own colour under the skin's name with `.on` after it (`hull.on`, `upper.on`:
  `Model.on_paint`), so that pictures and the game can treat it apart. In the pictures it is seen by the camera
  and by nothing else (`stage.ship_look`), so it stops no light: otherwise its edge draws a hairline of shadow
  and the skin seen under its near edge is dark. In the game give `.on` paints no shadow and a small depth bias.
- When the mesh is made its points are brought down onto the skin's drawn triangles and take the skin's shading
  there (`lay_on_skin` in `rigid.py`). A ribbon's own facing differs from the skin's by a degree or two, and a low
  sun shows that as a panel.
- The skin's own weather is kept broad where streaks lie (nothing finer than a few metres on a submarine's side),
  so a ribbon's edge, which carries only that, cannot be told from the skin under it.
- It must not lie across a ridge of the skin deeper than its lift (8 mm on her side, 3 mm on her tower, under the
  seams): a streak down her side has its points at the heights of her side's own rows, a run along her side is laid
  on those rows and frames themselves, and a run down her tower keeps within one flat of its wall.

A file has the list `salt` (0 to 100 at each point, like `wear` and `soot`) only where a model carries any; the
.glb and .fbx carry it already in their point colours.

The convoy's ships are ships like the rest (`ship`, `fore`, `aft`, a screw, a rudder, every ending), with the guns
such ships were given: `turret.A` in the bows and `turret.Y` on the stern (clips `fire.A`, `fire.Y`), light guns at
`aa.N`. The tanker has one clip more, `ablaze` (her cargo takes fire: oil fire at her fire sockets, burning oil on
the water at her hit sockets).

Landing craft add a `ramp` (a turn part: plus lowers it), the socket `ramp` at its lip (where men and tanks go off),
and the clips `beach` (she takes the ground), `ramp.down` and `ramp.up`. What they carry is in parts of its own so
the game can hide it or stand its own models there: `troops.1`, `troops.2` in the infantry boat (stand-in figures),
`cargo.1…3` in the tank landing craft (stand-in tanks, each with a socket of the same name facing the ramp). A
landing: `sail` while she runs in, then `beach`, then `ramp.down`; unload; `ramp.up` and she backs off.

### A carrier's deck

The three carriers are told apart by their islands first. `Carrier_USA` has the tall American island (the art
director, 2026-11-18: built low, 8 m to the bridge roof with a 12 m funnel, it "reads like a Japanese island"; the
historian's sizes, his own reckoning from plans and photographs, scaled from a 266 m ship): four bridge levels to
about 11 m over the flight deck with a director box and its aerial on top; a stout mast to 28 m with the big square
air-search aerial on a platform; a big flat-sided upright funnel in the after half, its top at 17.5 m (`flat=True`
of `Yard.funnel`); a second director at the after end and a smaller aerial on a pole by the funnel; and, the surest
sign of all, four twin gun houses on the flight deck (`style="house"` of `Yard.turret`), two before the island and
two abaft it, the inner of each pair on a deckhouse, firing over the outer. They are parts `sec.S1` to `sec.S4`,
counted from forward; her port pair, `sec.P1` and `sec.P2`, stay on their sponsons under the deck's edge.
`Carrier_JAP` keeps a small island well forward with her smoke led out over the side; `Carrier` a middling one
with the funnel in it.

A wall the size of that funnel, left bare, reads as a plain slab (the art director again), so it shows its work:
soot over its top third, fading down in uneven tongues and further down the after side (laid point by point on the
wall's own rings, since the general weathering fades over the top half of a three-ring wall and hardly shows);
three steam pipes up its after face, each to its own height, with a dark lip; a railed gallery round its sides and
after end two thirds of the way up, on brackets; a railed searchlight platform on each side; and ladders, one up
each side to the gallery and another from there to the top. `railing` and `ladder` in `ships.py` serve any other
wall or platform that wants them.

A carrier's own mesh has no aircraft on it. Her part `deckpark` is empty: its pivot is the deck under the foremost
row of her range, about a quarter of her length abaft her middle. Her file says which range stands there, by the
battle's month:

```
"deck_park": [{"model": "DeckPark_CarrierFighter"}, {"from": "1943-01", "model": "DeckPark_Hellcat"}]
```

Take the last entry whose month has come (the first has no `from`). `Carrier_USA` wears the generic carrier fighter
until 1943 and then the Hellcat, `Carrier_JAP` the Zero, `Carrier` (Britain and every other navy) the generic
carrier fighter. Stand the range's origin at the pivot of `deckpark`, x forward and z up as the ship's are, and let
it ride that part, so it rolls and goes down with her. When her air group is up, hide it.

A range (`deckpark.py`) is eleven machines, two abreast and one between, noses forward. Each is that aircraft's own
plain mesh (the `far` mesh of her own file: the same shape, paints, camouflage blend and marks as the one that
flies) with nobody in her, standing on her undercarriage with her tail down and a wooden chock (`chock`) before and
behind each main wheel. Her airscrew is stopped, each machine's at its own angle (eleven stopped alike read as one
aircraft copied eleven times), and the last hand's breadth of each blade is a paint of its own, `blade_tip`: yellow
where her nation's airscrews wear yellow tips (America's and Britain's). On the generic fighter it is the blade's
black, and the file's `blade_tip_for` gives the yellow and the owners whose machines wear it. A Zero has no such
paint: Japan's navy airscrews wore no yellow (see "Japan's navy airscrews" under Aircraft). A Hellcat is ranged without the tank under her middle. Parts:
`park` (root) and `plane.1` … `plane.11` (fixed, pivot on the deck under the machine), so the game can take them
off the deck one at a time. In the file: `machine` (the aircraft it is made of), `places` (where each stands),
`pitch` (how far her nose is up, degrees), and the aircraft's own `schemes`, `mark_months`, `nation_paint`,
`number_ink` and `finish`, so a range is painted by the month exactly as the aircraft is: the Hellcats go from the
three blues to gloss sea blue in 1944-07, the Zeros from pale grey to dark green over grey in 1942-07, and the
American star changes with the rest. The generic fighter is painted for her owner as the flying one is
(`nation_paint`): on the American carrier in 1942, blue-grey over light grey with the plain star.

Two keys on a range's `marks` that an aircraft's do not have: `part` (the machine the mark is on) and `up` (which
way is up for the mark, since she stands nose-high). The range's plain mesh (`far`) is a simple stand-in shape per
machine, about 2,000 triangles for the eleven; the fine one is 37,000 to 42,000.

### Decks by the month

A ship's file may carry `schemes`, read exactly as an aircraft's are: a list of `{from: YYYY-MM, name, colours}`
where `colours` holds only the paints that change, and she is painted in the last one whose month has come. So far
there is one: American wooden decks (`planks` on `Battleship_USA`, `Cruiser_USA`, `Carrier_USA`) are stained dark
blue from 1941-12 (`DECK_STAIN` in `ships.py`); pale wood was the peacetime deck. Japan's decks stay wood and
Britain's armoured flight deck stays grey. The pictures show a ship in her last coat unless a month is given.

A ship's file may also carry `fits`: a list of `{part, from: YYYY-MM, name}`, a part she was fitted with later than
she was built: in a month before `from` the game should hide that part and what hangs from it, as the pictures do
(`ships.in_month` leaves its faces out when a month is given). The British corvette (`Corvette_UK`, `escorts.py`) has
both: her coats are Admiralty 507B medium grey all over from 1939-09 (her pennant white on it) and the Western
Approaches white with its pale blue and green panels from 1941-04, which is her own paint; and her radar lantern,
`radar.1`, is fitted from 1941-09 (the plain `Corvette` has the same `fits` and no coats).

A ship's file may also carry `variants`: a list of `{name, colours}`, paints the game may choose for one boat whatever
the month, laid over her coat (`ships.in_month(m, month, variant=name)` for the pictures). So far one: the Soviet
boat's "number painted out (Baltic)" (`Submarine_SOV`).

The British destroyer (`Destroyer_UK`, `vw_destroyer` in `ships.py`; `destroyer("UK")` builds her too) is a V&W of
the Modified W group in her Short Range Escort fit, pennant I78, 95.1 m by 9.0 (the historian's measurements of
2026-11-25): the North Atlantic convoys' escort destroyer, with single 4.7-inch guns in open-backed shields, a tall open
bridge, a thin fore funnel and a fat after one, and the Hedgehog in place of A gun. Chosen over the J/K/N, which had
three twin gunhouses and one funnel, stayed with the fleet and very rarely carried a Hedgehog. Parts: `turret.B`,
`turret.X` (4.7-inch, each with its `.gun.1`; X faces astern), `turret.Q` (the 12-pounder high-angle gun in place of
the after tubes, with `.gun.1`), `tubes.1` (triple torpedo tubes), `radar.1` (the Type 271 lantern at the back of her
bridge), `radar.2` (the Type 291 at her masthead, turning), `radar.3` (the HF/DF birdcage on her mainmast, from 1943-06 by `fits`),
`screw.1-2`, `rudder`, and the `tear.*` of her break. Sockets: `hedgehog`, `depth.1-2` (her stern rails),
`depth.thrower.port`/`.starboard` and their `.2` (four throwers), `aa.1-4` (20 mm), `torpedo.tubes.1.1-3`,
`muzzle.turret.*`, `funnel.1-2`, `jack`, `ensign` (at the peak of the gaff on her mainmast: at sea her ensign flew
there; the staff on her stern is a fitting only), `wash.1-2` and the usual. Clips: the destroyer's set,
`torpedoes.port/starboard`, `depth_charges` (a ten-charge pattern) and `hedgehog`. Her other fits are models of their
own, shown by her file's `models`: `Destroyer_UK_1939` (to 1940-04: A, B, X and Y guns, two 2-pounders, both sets of
tubes, `tubes.1` and `tubes.2`, the after set a little forward of the 12-pounder's later place and her mainmast stepped
aft against the deckhouse to clear them, two throwers, no radar, no degaussing cable; 507A dark grey, her pennant
D78), `Destroyer_UK_1940` (from 1940-05: the 12-pounder in place of the after tubes; 507A, her pennant I78),
`Destroyer_UK_1941` (from 1941-06: Y gun landed, four throwers, 20 mm in the bridge wings, the Type 286 bedstead; the
director and rangefinder until 1942), `Destroyer_UK_1942` (from 1942-01: 20 mm in place of the 2-pounders, the 271 in
place of the director), `Destroyer_UK` (from 1942-11) and `Destroyer_UK_1944` (from 1944-06: her forward tubes landed
for a low platform with two more 20 mm in tubs, `aa.5-6`, so no torpedo clips). Each fit's file has only the coats
of its months (`schemes`), so that her weather is laid for them: 507A for 1939 and 1940; Western Approaches (our own
panels, the two sides unlike) for 1941 and 1942; Western Approaches and, from 1943-06, the simplified Western
Approaches for `Destroyer_UK`; the Admiralty Standard (G45, a B20 panel) for 1944. Her side's faces name the Western
Approaches panel they lie in and, between F(0.13) and F(0.85), `_q` under a row about 0.8 m below the deck's edge and
`_p` above it, so a coat changes only colours. Lessons of her pictures: on so low a side (2.9 m at the waist) the first
row over a boot topping at 0.4 m lay under the yard's rule for the boot's top (`boot_hi * 0.75`), so the boot came up
to 0.75 m in steps and the band's tongues showed as pale teeth across it; her boot topping is now at 0.52 m, with
three close rows over it (0.1, 0.2 and 0.33 m up) that carry the band the sea washes there (full for 0.15-0.2 m, its
top soft at 0.35-0.5 m, tongues of mixed reach licking up from it), repainted from the boot's colour to her side's. A
funnel's patch with a sloping edge laid face by face is a stair: her funnels' patches run along their rows and round
them. The review of round 1 (she read new from the yard; her runs were ruled bars, orange pinstripes on her B20 and
claw marks under her hawse; her salt read as dashes): a weep is seven points across carrying 0, .45, .85, 1 of its
core from edge to middle, its head fading in over min(0.35 m, 0.3 of its length), full width only after its first
30%, wandering 3-5 cm, each its own length and shoulders; on her dark greys and her B20 it is darkening with little
rust (rust as the 1.6th power, darkening 0.4-0.5), on her white and light greys a brown core 30-45 levels under the
paint; five to seven held runs a side (her break, her throwers, her davits' feet, her fairleads, a scupper), two
spreading into the band; one broad soft fan from each hawse, its strands only a quarter's change in strength; broad
patches of fade and grime on her side (none in its lowest 0.4 m) and on her houses' flanks (laid as a net of points,
since a flank is one face); her salt in runs of 3-14 frames, swelling and dying away, on her dark paints only; her
walkways darker, her waterways rusty in their last 0.2 m in runs with cleaner gaps, rust rings at her fittings' feet
and broad patches where her deck's paint is worn through (a sixth of it, most at her edges, forecastle and quarterdeck);
her funnels' seams wider and darker, the butts of their plates staggered with rivet rows, their soot in tongues
reaching 1.5-2 m further down aft, a faint run from a ladder's clamp. A number on her quarter stands clear of her
degaussing cable by 0.15 m.

The American destroyer escort (`Escort_USA`, `destroyer_escort` in `escorts.py`) is a Buckley-class ship of 1943, 94 m
long, numbered 153 (`DE_NUMBER`). Parts: `turret.A`, `turret.B` and `turret.Y` (her three 3-inch guns, each with its
`.gun.1`), `tubes.1` (her triple torpedo tubes), `director.1`, `radar.1` (the SL surface-search lantern), `radar.2`
(the SA air-search aerial at her masthead), `foxer` (the noise-maker's reel at her stern), `screw.1-2`, `rudder.1-2`.
Sockets: `depth.1-2` (her stern racks), `depth.thrower.port`/`.starboard` and their `.2-.4` (eight K-guns),
`hedgehog`, `aa.1-11` (the 40 mm and 20 mm mounts), `torpedo.tubes.1.1-3`, `funnel.1`, `pennant` (on `fore`, at the
pole topmast's truck) and the usual. Clips: `torpedoes.port/starboard`, `depth_charges` (a fourteen-charge pattern),
`hedgehog`. Her file shows `Destroyer_USA` before 1943-04 (`models`), fits `foxer` from 1943-10 and `radar.2` from
1944-01, and her coats by the month: Measure 21 (Navy Blue on every upright, Deck Blue on every horizontal surface)
from 1943-04, a Measure 32 dazzle of our own pattern from 1944-01 (Dull Black, Ocean Gray and Light Gray, unlike port
and starboard: each of her side, house and seam paints comes in three tones, `hull`, `hull_d`, `hull_l`, so a coat
changes only colours), Measure 21 again from 1945-01 and Measure 13 Haze Gray from 1945-09; her rust is 5A361E,
darker and browner than her Navy Blue. Lessons of her first review (2026-11-24): her boot topping runs down to 0.6 m
under her waterline (`EscortHull.BOOT_FOOT`), or the red under it shows as a line at the sea's edge from the battle
camera; soot cannot show on Navy Blue, so her dark coat is weathered by fading toward the salt's pale (`de_fade`:
broad patches, more at her bow and round her hawse, none within 0.4 m of her boot topping), with broad faint salt
runs from her deck's edge and a chalky bloom in runs with gaps; a weep is rust 1.0 with a little soot in its core
and the faded coat's salt is taken off under it, else it reads grey or salmon; the tongues of the band at her
waterline are few, of mixed reach and width, with blunt soft heads and fainter on a pale tone (short alike ones
evenly spaced read as sharks' teeth); and the rust on her deck is laid in ribbons (`deck.on`), in patches in the last
0.2 m of her waterways and in rings at the feet of what stands there, never on the deck's own points, which spread it
over her whole passage. A lesson of her second: every wire ends on something. Her two radio aerials, seen from abeam,
stopped in the sky over her after deckhouse; they now run from the yardarms (a pendant and a strain insulator at each)
to a pipe post braced to each after 20 mm tub, a shackle and a second insulator at the post's eye, and a downlead from
that insulator's live end to a lead-in trunk on the roof; the stay from her mast ends on a lug on the funnel's front
face with a turnbuckle. `shipcheck loose` cannot find such a wire, since its other end touches the yard: look along
each one in a picture.

The Japanese escort ship (`Escort_JAP`, `kaibokan` in `escorts.py`) is a Type D kaibokan of 1944, 70 m long, numbered
46. Parts: `turret.A` and `turret.Y` (her two 12 cm high-angle guns, each with its `.gun.1`; gun A behind a box
shield, gun Y bare on its bandstand facing astern), `radar.1` (the Type 22's horns on the foremast's platform, turned
by hand), `radar.2` (the Type 13 ladder on the mainmast), `chute.2`, `aa.late.fore`, `aa.late.aft`, `screw.1`,
`rudder`. Sockets: `depth.thrower.port`/`.starboard` and their `.2-.6` (her twelve Type 3 throwers), `depth.1-2` (her
stern chutes), `aa.N` (the triple and single 25 mm), `funnel.1`, `ensign` (at the mainmast's gaff), `jack` and the
usual. Clips: the destroyer's set and `depth_charges`. Her file shows `Escort_JAP_1943` before 1944-02 (`models`),
fits `radar.2`, `aa.late.fore`, `aa.late.aft` and `chute.2` from 1944-07 (`fits`; the game skips an event at a
socket on a part `fits` hides, so her `depth_charges` drops nothing down `depth.2` before her second chute is
fitted), and her two coats: IJN grey with her number in white on both bows from 1944-02, and her number painted out
from 1945-01. Her number lies on her side as `pennant.on` (`m.info["lies_on"]["pennant"] = "hull"`: `rigid.lay_on_skin`
lays a paint on another's skin), each stroke a few millimetres off the one before, and the 1945 coat recolours both
`pennant` and `pennant.on`: painted as her hull, laid on its skin, rough as it is and weathered as it is, read off the
corners of the skin's face under it, it leaves no ghost. `Escort_JAP_1943` (`kaibokan(year=1943)`) is the escorts'
fit before the Type D came, on the same hull: a plain tripod with no radar, twin 25 mm in the two tubs, no throwers,
one Type 94 Y-gun on her quarterdeck (`depth.thrower.port`/`.starboard`), one stern chute (`depth.1`) with racks of
charges along her after deckhouse, a minesweeping winch and two paravanes. Lessons of her first review (2026-11-25):
from the battle camera her weathering did not show, so she has held weeps first, five or six a side 0.22-0.3 m to
either side (from her hawse, the forecastle's break, two scuppers under her throwers and her davits' feet; two a side
run on into her band and fan out, the rest stop 40-75% of the way down), and every weep fades in under its hole, holds
over its first half and dies, its rust as the 1.6th power of its strength; half her scuttles have no weep and most of
the rest a few centimetres; dirty water runs as a tongue, strongest a quarter of the way down; her grey fades by up
to 0.2 in broad patches with grime patches up to 0.14 between. Her houses, casing, tubs and gun shield carry their own
weeps and salt as ribbons on their walls (`wall_run`, `upper.on`), and anything laid on a skin takes the skin's own
weather under it (`under` in `kb_weather`), or its edge shows wherever her weather changes faster than her skin's
points are spaced. Lessons of her second review (2026-11-25): held weeps with five of seven lines at full strength,
as wide at the head as at the foot and at full strength a pixel under the scupper, read as ruled brown bars, paint
tags or doors (each column going from full to bare grey in one pixel, 45 levels darker than her grey). Now every
weep's strength falls off over the outer half of each side (lines at 0, 0.38, 0.72 and 1 of its width carrying 1,
0.85, 0.45 and 0); a held weep's head is as wide as what it runs from (`head`: 0.15 m under a 0.3 m scupper) and
spreads to its width over its first 30%, fading in over min(0.35 m, 0.3 of its length); every held and dry weep
wanders 3-5 cm; the weeps from the deck's edge begin 0.05-0.3 m under it, each its own, and fade in over 0.2 m (all at
one height they read as a row of ticks); the held ones are rust 0.7-0.92 with darkening 0.4-0.45, 19-28 levels darker
than her grey and r-b 25-31 in the low broadside. Her salt read as white glints and lens highlights, 45-65 levels over
her grey: a run on a wall now shows from its gutter or lip, palest at a fifth of its length, its strength falling off
to either side, and on her grey a unit of salt is about 120 levels close up, so her runs are 0.11-0.18 for 12-25
levels (measured 15-26); the runs on a house stand unevenly, 1.5-4 m apart with bays bare, each its own length
(0.45-1.9 m); gun A's shield has two faint unequal runs by its after corner, not one in the middle of its side; the
bloom under her deck's edge peaks at 0.3-0.42, since it lies on grey already faded up to 0.25 there (about 30 levels
close up, from 60); the runs down her hull from the deck's edge are 0.2-0.3 (15-20 levels). Gun A's
shield has riveted angles on every edge and the roof's joint, a butt across each side, hoods over its sight ports, a
lip round its roof, lifting eyes, grab handles and a canvas blast bag round the gun; a radial davit's arm curves out
over its boat (`foot.y + (boat.y - foot.y)(1 - cos a)` carries the side's sign), and its heads carry a span wire, not a
spar. Whether her 8 cm mortar was carried is the historian's to confirm.

### Using them in a battle

How a battle would use them: train turrets by setting each turret's turn to (bearing to target - rest bearing)
inside its limits, lift guns by range, then play `fire.<turret>` on each salvo. Damage lights fires at `fire.N`
sockets (more fires as she is hurt). A loss is one of the endings, chosen by what sank her: gunfire `sink.bow`
or `sink.stern`, torpedoes `capsize.*`, a magazine `break`. No wake on a sinking ship. Where she goes under the
sea boils white (heaviest where the last of her went down, lighter along her side where the sea is climbing it),
and a dark sheen of oil wells up there and spreads.

## Aircraft

All are built by the game's own sculptor (`game/build_plane.py`, copied from the `unreal` branch) and
then taken apart. Her shape, colours, camouflage blend and markings are exactly the game's. For a battle the
sculptor is run at a finer grain (`FINER` in `planes.py`: 40 points round the fuselage, a ring every 15 cm, 16
points along the chord), so that her skin is smooth with the camera a wing's length away, and `fitout.py` then
adds what is seen at that distance:

- her crew under the glass (head, helmet, goggles, mask, shoulders, life jacket), seats, a fighter's sight;
  a bomber's gunners in their turrets and the men in a glass nose. A gunner sits wholly inside his turret, his head
  clear under the dome between his guns, and has both hands on them (the owner, 2026-11-19: "he should be in the
  turrett with 2 hands on the 50 call guns inside"): `fitout.arms` gives every gunner upper arms in his own part
  and forearms and gloved hands in his guns' part, so that his hands stay on the grips as the guns lift or swing
  (turrets, waist guns, a twin tail position, the ball turret);
- exhaust stubs or pipes with their stain down the cowling, gun ports (doped red patches on British wings),
  muzzles, cowling fasteners, wingtip and tail lamps;
- her plating, over all her skin (`fitout.rivets`, the fine model only; the owner's benchmark of 2026-11-19, below): rows
  of rivets along her frames (every 42 to 56 cm) and fourteen stringers, along the ribs and spars of her wings, tail
  and fin, and in rings round each nacelle; and the joints of her panels, a thin dark strip beside every other frame
  and rib, along four stringers and along two spars. A rivet is a flush dot of paint (12 mm across on a bomber, 9 on
  a fighter; six-sided above, four-sided underneath), a joint 6 to 7 mm wide; paints `rivet`, `rivet_under`, `seam`,
  `seam_under`. A rivet is a faint shade under the coat it lies in, about a third as strong as a joint (the art
  director, 2026-11-19: seen close "real rivets read as a faint dotted line", and the first ones, half as big again
  and dark, read as studs); the plain model has none, so they are gone beyond close range. They cost a fighter
  about 10,000 triangles and a heavy bomber about 30,000;
- a bomb bay behind two doors with the bombs on their racks (`BAYS` in `planes.py`: the bombers, and the
  torpedo bombers that carry their torpedo inside);
- the black rubber along the leading edges of the `B17`, her two open waist windows with a gunner standing at each
  gun (`WAIST` in `planes.py` cuts them out of her skin);
- her tail gunner in a closed position: three small framed panes in each side and a glazed panel over his guns
  (`PANES` in `planes.py` turns those faces of her skin to glass; `fitout.tail_gunner` frames them and lines the
  compartment dark);
- her ball turret as a steel ball in the belly's paint (`BALL` in `fitout.py`): the game's glass dome is left out,
  the ball lifts with its two guns (it is in part `turret.N.guns`) and has one round window between them with the
  gunner curled up behind it, and the yoke it hangs in trains (part `turret.N`).

The aerial wire from the mast to the fin is left off every machine (the owner, 2026-11-18); the mast stays.

`Me262` is a battle's own (the game has no jet): its numbers are `EXTRA_PLANES` in `planes.py`, in the game's form
with one new key, `jets` (the pods under the wings). Three small patches (`JETS`) let the game's sculptor leave the
airscrew off and skin the pods; `fitout.jets` adds the intake lips and bullets, the tailpipes and the cannon ports.
She has no `prop.N` parts and no flaps; her sockets add `jet.N` (each tailpipe). Her file says `year` 1944 and
`tech` "jets": by the art director's unit table Germany flies her only once jet fighters are researched (the rules'
tech `jets`), and whether a battle mixes her in among the Fw 190s is the air battle builder's call.

A trimotor (the SM.79, the Ju 52) has `engines` on her wings and `nose_engine`: True as well: her nose airscrew,
spinner, cowling and exhausts are seated as a single-engined machine's are, from the same keys (`spinner`, `screw`,
`blades`, `engine`, `lip`, `nose_back`, `stubs`). Her airscrews are numbered from port: `prop.1` and `engine.1` her
port wing's, then her nose's, then her starboard wing's. Like every machine with wing engines she has no flap parts.

**The benchmark** (the owner, 2026-11-19, of a B-17G model he had found: "use this 3d model is our bench mark for all
airplanes"; "here is more inspiration of the level of detail im looking for"). His pictures are a reference for shape
and finish only: no mesh or texture of theirs is used, and their nose art, names, codes and serials are real
aircraft's and are not copied. The first to meet it is the `B17`, now a battle's own too (`EXTRA_PLANES["B17"]`
replaces the game's numbers): she is laid out again against a three-view drawing of the real B-17G (Wikimedia
Commons, "Boeing B-17G Flying Fortress 3-view line drawing", Kaboldy, CC BY-SA 3.0; measured, not traced), in her
olive drab over grey, with a soft fade in the olive. What her numbers add to the game's form:

- `cabin`: her raised cockpit and the deck behind it are one body with a roof, glass only where its windows are (the
  windscreen, the side windows, a window in the roof over each pilot, the radio room's glazed hatch): `cabin_paint`
  and `cabin_frames` in `planes.py`, patched into the sculptor by `CABIN`. It is a flat-paned greenhouse, not a
  bubble (the owner, 2026-11-19: "see how the cock pit isn't round"): `fitout.cabin_body` makes it a box with eased
  corners (`square`, coming round again over `ease` behind `back`), so that the side windows are flat panes in a
  row and the roof is nearly flat; `screen` is the post between the windscreen's two flat panes (its foot's x and z,
  its head's x and z, then how far each pane sweeps back per metre out) and `pane` the straight-edged glass in each
  (how far out its foot and its top reach, how high its top's outer end, how far its top stands under the roof);
  the rest of each flat is plated over. `skirt` (from this height, down to this one) and `fillet` fill the hollow
  between the cabin's sides and her round fuselage, as a fairing fills a wing root, and her rivet rows run on
  down it;
- `frames_paint`: the bars of her windows and turrets in her skin's paint, not the game's pale frames;
- a fourth value in a row of `glass_bands`: how far up her side that window sits; and a point on a window's edge
  now takes her coat, so no pane has a pale halo;
- `TAIL_CUT` in `planes.py`: where her tail parts from her fuselage (ahead of her long fin fillet, which is in two
  pieces there).

She has the chin turret and its fairing, a cheek gun each side of her nose, the astrodome, the upper and ball
turrets, the waist, radio room and tail guns (her gunner's cabin stands behind her rudder), and her main wheels
show half out of the inner nacelles, as the real machine's do. 91,000 triangles. Her turrets and guns are numbered
afresh: read them from her file and from `gun-arcs.json`, not from memory.

The `Stuka` is the second (the owner, 2026-11-19, of a picture of a Ju 87: "here is a stuka but i want it in the all
black"): `EXTRA_PLANES["Stuka"]`, laid out against a three-view of the Ju 87B-2 (Wikimedia Commons, "Junkers Ju 87B-2
Stuka.svg", Kaboldy, CC BY-SA 3.0; measured, not traced). She is black all over with a soft second tone, her rivets
a shade lighter so that the black never reads as a hole, plain crosses on her sides and wings and nothing on her
fin. Her cranked wing, trousered legs and spats, the siren on each leg, the radiator bath under her nose, the dive
brake under each wing, the struts under her tailplane and the bomb on its crutch are in her numbers; her gunner
faces aft with his gun (`flexgun.1`). 44,000 triangles. Three more keys of `cabin` make her long greenhouse:

- `roof`: all of the cabin above its sill is glass (a greenhouse with no plated roof);
- `hoops`: where a frame arches over it from sill to sill;
- `spine`: a bar along its top.

**The four single-seat fighters** come next (the owner, 2026-11-19: "all 4", the B-17's standard for the `Mustang`,
`Spitfire`, `Bf109` and `Zero`): `fighters.FIGHTERS`, added to `EXTRA_PLANES`, each laid out against a three-view of
the real machine (the P-51D, the Spitfire Mk I's lines, the Bf 109 E, the A6M2; each drawing is named beside her
numbers in `fighters.py`; measured, not traced). They keep the game's own colours and marks as built. Wheels are up
in flight, so a tailwheel that retracted (the Mustang's, the Zero's) is left off; the Spitfire's and the Bf 109's
stay. 27,000 to 32,000 triangles, plain 4,700 to 6,000. What their numbers add:

- `canopy`: a function of her fuselage that gives her glass as framed pieces (a windscreen, a hood, the glazing
  behind it), each a loft through half sections from the foot of its rail up and over to her middle line; where the
  points are few the panes are flat. `hoops` are frames across a piece, `rails` along it, `bars` and `struts` any
  other; `bar` is their half width, `cap` glazes a piece's after end round and `bare` names sections its rails stop
  short of. Every windscreen has a flat front pane between straight posts. `bubble` lays down a blown hood, widest at
  its rail (the Mustang, the Spitfire); `box` flat panes in square frames under a flat roof (the Bf 109); `green` a
  greenhouse of many frames with flat sides and a roof rounded in flat panes (the Zero). The rail a hood slides on
  is painted her coat.
- `opening`: her cockpit is open under the glass, from this x to that and from this many degrees round her side up
  over her top; `planes.py` cuts her skin away there and `fitout.open_cockpit` lines it: her skin again from inside,
  dark; the panel with its dials; the coaming and the gunsight, kept under the windscreen's glass; a floor; a padded
  rim. The pilot sits wholly inside, his right hand on the stick and his left on the throttle.
- `glare` (the game's own key, the dull panel ahead of her windscreen) lies on the round of her nose on a machine
  with a `canopy`, not as a flat strip standing off it (the Mustang's olive drab).
- a row of `scoops` may take a fourth item, `"one"`: that scoop is on her one side only (the Spitfire's radiator
  under her starboard wing, her oil cooler under her port one); `mast` takes a fourth value, how far its top stands
  aft of its foot (less than nothing: the Zero's, raked forward).

**The `Me262`** is laid out again to the same standard (the owner, 2026-11-19, of pictures of one: "here is the ME 262
for insipiration", and of the teeth painted on its nose: "dont do the shark nose"). Her numbers stand before
`EXTRA_PLANES` in `planes.py`, measured from a three-view (Wikimedia Commons, "Messerschmitt Me 262 Schwalbe 3d
drawing.svg", Voytek S, CC BY-SA 3.0; measured, not traced). Her nose is plain: four cannon ports and nothing
painted on it. Plain crosses on her sides and wings, nothing on her fin, no aerial wire. 43,000 triangles. What her
numbers add:

- `taper`: (how much of her width is left at her spine, the height the narrowing begins at, stations of how much of
  the taper she has along her). Her fuselage is a rounded triangle, wide low down and narrow at the spine, not an
  oval: `fitout.hull_body` gives the game's `Body` with the same calls (`at`, `out`, `w`, `h`, `z`) and three more
  (`round_of` a point, `side_at` a height, `top_at` a distance out). Her stations' half widths are still her widest.
  A marking on a sloping side lies on the slope (its `facing` in her file then has a rise).
- her `canopy` is three pieces in the fighters' form (the flat windscreen between its posts, the hinged hood, the
  long fixed glass behind it that runs down to a point on her spine) over an `opening`; the rail's foot stands down
  her side from the cockpit's rim and clear of it, so the rim's padding does not show outside the glass.
- `graded` (her coat by where a point is): splinter wedges of two greys over her wings, her tailplane and along her
  spine, in zones of straight lines (`_ME262_ZONES`: each line flips the colour, and lines next to each other lean
  opposite ways); her sloping sides, her fin and her pods' flanks in the paler grey with broad soft clouds of the
  darker, thicker toward her spine; pale blue-grey beneath.
- `grain`: how far apart her wing's and tailplane's rings stand, when the usual is too coarse (`{"wing": 0.12,
  "tail": 0.11}`; with it the rings along the chord stand closer too, `CHORDS_CLOSE`). A coat is laid point by
  point, so a paint line narrower than the mesh comes out in steps: her lines are 12 cm of sprayed edge on a 12 cm
  mesh, and run straight. Any machine may take the key.
- `lines`: (how wide her scribed lines are against the usual, how far their colour is toward her paler upper
  colour). The art director, 2026-11-19, of her first lines, black and even on pale grey: "she reads like a
  blueprint". The joints her fuselage was built in (`hull_lines`) keep the usual width.
- her soot (in `weather`, as every machine's): each pipe has scorched the tail of its pod, a soft stain runs back
  under her rear fuselage, both in streaks, and each cannon port draws a faint stain back along her nose. An entry
  of `f.stains` may end with how strong it is and how broad against an exhaust's. A jet's soot lies over her rivets
  too.

**The `Val`** (the D3A1, Japan's carrier dive bomber) is laid out again to the same standard, the first of the
carrier machines. Her numbers stand in `planes.py` where her old ones did, measured from a three-view (Wikimedia
Commons, "Aichi D3A1 Val - 3 vistas.svg", MMK-Draw, CC BY-SA 4.0; measured, not traced; nothing of the drawing is
kept but its measures). 43,000 triangles. What is hers:

- a round cowling a little broader than the fuselage behind it, the oil cooler's bath under it, the bare boss of
  her airscrew (she had no spinner); a deep fuselage with a level deck; the elliptical wing, flat out to her legs
  and rising beyond them, its trailing edge run into her side in a fillet; the long low fillet ahead of her fin (the
  first sections of `fin`, each a little higher and beginning further aft); a tailplane as rounded as her wing.
- her greenhouse (`_val_canopy`, in the fighters' `canopy` form): a windscreen with a flat pane between two posts
  and the tube of her bomb sight through it; the pilot's hood, the fixed middle with her mast, and the gunner's hood,
  each a step lower than the one before, as they slid one under the other; a glazed end that falls to his gun. One
  `opening` runs under all of it, from the pilot's panel to behind the gunner. The glazed end is kept as wide as the
  cockpit's rim until the opening ends, or the rim's padding shows outside the glass.
- her legs are fixed: each a trouser and a long spat (`extras` bodies in her coat), the tyre showing under it.
- `brakes` (`fitout.dive_brakes`; any machine may take the key): the slat under each wing that held her speed in
  the dive, (from, to out along her wing; where along its chord its middle lies; half its breadth; how far it hangs
  below her skin), on brackets.
- her pilot has his hands on stick and throttle; her gunner faces aft with both hands on his gun's grips
  (`fitout.rear_gunner`, the fighters thread's: every seat that faces aft with a free gun behind it).
- her pale grey, black cowling and plain red discs are as they were. No names, numbers or unit marks; no aerial wire.

**The `Kate`** (the B5N2, Japan's carrier torpedo bomber) follows her, measured the same way (Wikimedia Commons,
"Nakajima Kate.svg", Kaboldy, CC BY-SA 3.0; measured, not traced; nothing of the drawing is kept but its
measures). 50,000 triangles. What is hers:

- a round cowling broader than the fuselage behind it and the bare boss of her airscrew; a fuselage as deep below
  her airscrew's line as above it; a long straight-tapered wing, flat out to 2.3 m and rising beyond, its trailing
  edge run into her side in a fillet; a tall fin with a straight raked leading edge; a small tailplane on her
  airscrew's line.
- her greenhouse (`_kate_canopy`, built of the Val's sections with side panes that lean in further: `lean` of
  `_val_section`): a windscreen, five hoods each a step lower and narrower than the one before, and a glazed end
  that falls to the gunner's gun. One `opening` under all of it. Pilot, observer and gunner; the gunner faces aft
  with both hands on his gun (its pivot 0.63 m aft of his seat).
- her wheels are up. Her torpedo (`_kate_torpedo`) hangs nose down by two and a half degrees, as hers did, on two
  braces; the heavy bomb she carried instead is in `bombs` (the game shows one of the two).
- pale grey, black cowling, plain red discs, as the Val, so that one carrier's air group reads as one (the art
  director). No names, numbers or unit marks; no aerial wire.

**The `He111`** (the He 111H, Germany's medium bomber) is the first twin-engined machine laid out again, measured
the same way (Wikimedia Commons, "Heinkel He 111 H-1 3-view line drawing.svg", Kaboldy, CC BY-SA 3.0; measured, not
traced). Her numbers in `EXTRA_PLANES` stand in place of the game's own, as the B-17's do. 69,000 triangles. What
is hers:

- a fuselage that is an oval taller than it is wide, and a nose that is a bullet of glass with no step: glass all
  round ahead of her pilot's feet, and from there back to her cabin's last frame down to a sill beside him
  (`glazed_sill`: degrees round her above her middle line, on one of her skin's own rows so that the edge is clean;
  she is metal below it). The frames: a round pane at her tip, ten ribs back to the first hoop, then hoops over
  her cabin from sill to sill and frames along it (`cabin_ribs`).
- her pilot sits to port in the glass, on a seat on its frame, with both hands on the wheel at the head of his
  control column (`nose_wheel`); the man at her nose gun kneels ahead of him with both hands on its grips
  (`nose_gunner`; `fitout.hold_gun`, which serves any man with a free gun in front of him, whichever way he faces).
- her engines hang low, each in a nacelle of her own lines (`nacelle`: stations in the same frame as the game's
  nacelle for an engine in line, so that her airscrews, exhaust stubs and rivets fall where they should), deepest
  where its wheel's doors are, with its radiator bath under it (`scoops`).
- a wing whose middle is straight and thick between her fuselage and her engines, its trailing edge cut forward
  there and run into her side in a long fillet; outer panels that taper and rise; a broad oval tailplane and fin.
- the gunner on her back sits facing aft under a glazed hood that is round in front and open behind him
  (`_he111_canopy`; `opening_plain`: an open position with no instrument panel), both hands on his gun. The bath
  under her has four round windows a side and a gun out of each end; the men who lay in it are not modelled, since
  nothing of them was seen from outside.
- her coat is a splinter of two dark greens close together (343A2E, 404A36: the art director, "one very dark green, with
  the splinter showing only up close or in raking light"), parted by straight lines (`splinter`, as the Me 262's wedges: bands
  across her fuselage, wedges out along each wing and tailplane, one line across her fin) over pale blue, which
  begins low on her sides (`under_from`). Crosses on her wings and fuselage only, and a plain fin (the art
  director). No names, code letters or unit marks; no aerial wire.

**The `Lancaster`** (the B.I, Britain's heavy bomber) is laid out again the same way (Wikimedia Commons, "Avro
Lancaster 3-view line drawings.png", Emoscopes, GFDL and CC BY 3.0; measured, not traced). Her numbers in
`EXTRA_PLANES` stand in place of the game's own. 67,638 triangles; the same parts, sockets and clips as before, so
nothing that flies her changes. What is hers:

- a fuselage that is a deep slab, flat along its top from her cabin to her tail, its underside sweeping up behind
  the bay; the bomb aimer's blister under her nose turret, an astrodome behind her cabin, the turret on her back in
  its long fairing, and a tray under her tail turret.
- her cabin is a long greenhouse of flat panes (`_lanc_canopy`): a raked windscreen, a fore part as wide as she is
  whose side panes lean in to a frame at their shoulder, and an after part that narrows on a rising sill. Her skin
  is open under it from her sills up (`opening`, low on her side: the greenhouse's own metal foot stands on the edge,
  and under the after part runs up where her skin would), with her instrument panel across under the windscreen
  (`opening_cabin`). That foot twists as it climbs, and showed dark patches: a rail's dark inner face was cut
  into triangles across the other two corners from the painted face it backs, so its ridge stood through the
  other's hollow. `fighters.finish` now cuts both across the same corners, for every canopy. Her pilot sits to port
  with both hands on his wheel (`pilot_wheel`; `fitout.wheel`, which the He 111's pilot shares), the flight engineer
  beside him and the navigator behind.
- four Merlins, each in a deep nacelle of its own lines with its radiator's mouth under the spinner (`nacelles`: a
  nacelle for each engine by how far out it is; `scoops`). The inner pair are lower and further forward and run back
  past the trailing edge, where her wheels go; the outer pair end under the wing.
- a wing whose middle is straight to just outside her inner engines, with outer panels that taper and rise; a
  broad tailplane set high on her, and a tall oval fin at each tip, as much of it below the tailplane as above.
- her gunners sit inside their turrets with both hands on their guns, as the B-17's do. Her tail turret has four
  guns: a handle each side joins the upper gun's grip to the lower's, and he has a hand on each
  (`fitout.gunners`).
- her night colours: dark green and dark earth above, black from high on her sides down, black fins. The green
  and the earth are a little darker than the game's day pair and closer together (434A33 and 685A42, about 22 luma
  steps apart: the art director, so that the brown stays brown but sits down into the night scheme and does not
  read as tan). By the art director's ruling there is no rivet at all on her black (`rivets_under`: False), where the
  joints between panels carry the wear instead. Plain roundels and a fin flash; no names, code letters or serials;
  no aerial wire (the drawing shows them; the mast stands without one).

The tools that read a three-view are not in the repository (they hold nothing but arithmetic on a picture): cut
each view out and turn it to stand the usual way, rub out strokes too thin to be her outline (wires, a torpedo
drawn in), find the paper by filling in from the edge, set the scales from her real length and span, and set the
height of her airscrew's line by the middle of her cowling, not by the first ink at her nose. Where a gun stands out
of her nose, her nose is set by hand, and one scale serves the whole sheet (the He 111: her span). A small
or awkward sheet (the Lancaster's is 960 pixels wide) is enlarged four times and its faint strokes darkened first, so
that the outlines close; a plan drawn at an angle is turned upright by the line through her wing tips; a side view
drawn standing on her wheels is levelled by the slope of her back; and aerial wires, which are as heavy as her
outline, are rubbed out along their own lines, found by reading the strokes at a few columns.

**The carrier planes and the big bombers** (the owner, 2026-11-18) are a battle's own too, twelve more entries in
`EXTRA_PLANES`. Paints and first years are the art director's rulings of that day; the file's `year` is the first
year a nation flies her (none: from the start), `tech` the rules' technology she needs, `tag` the model tag the
design director gave her.

| file | what she is | year, tech | crew | she carries |
| --- | --- | --- | --- | --- |
| `Hellcat` | US Navy carrier fighter, three blues over white | 1943 | 1 | a belly tank |
| `CarrierFighter` | carrier fighter for any other nation (`nation_paint`) | | 1 | |
| `Kate` | Japan's carrier torpedo bomber, pale grey | 1937 | 3 | a torpedo, or one heavy bomb for bombing from high up |
| `Avenger` | US Navy torpedo bomber, blue-grey over light grey | 1942 | 3 | a torpedo or bombs, in her bay |
| `TorpedoBomber` | carrier torpedo bomber for any other nation | | 3 | a torpedo or bombs, in her bay |
| `Val` | Japan's carrier dive bomber, fixed undercarriage | 1940 | 2 | a bomb on its crutch |
| `Dauntless` | US Navy dive bomber, holed dive flaps | 1941 | 2 | a bomb on its crutch |
| `DiveBomber` | carrier dive bomber for any other nation | | 2 | a bomb on its crutch |
| `Nell` | Japan's land-based bomber of the early war: two engines, two fins | | 7 | a torpedo or one heavy bomb, under her |
| `Betty` | Japan's land-based bomber: two engines, a glass cone in her tail | 1941 | 7 | a torpedo or bombs, in her bay |
| `Amerikabomber` | Germany's very long range heavy: four engines, two fins | `verylongrange`, tag `amerikabomber` | 8 | bombs |
| `B29` | America's very long range heavy: four engines, bare metal | `verylongrange`, tag `b29` | 11 | bombs |

What they add to the form:

- **A torpedo is a second load.** Part `torpedo` (a slide, like `bombs`), socket `torpedo`, clip `torpedo_away` (a
  bay's doors open first). A machine that can carry either says so in her file (`loads`: `["torpedo", "bombs"]`), and
  she carries one or the other, never both: play `load.torpedo` or `load.bombs` first (each scales the other load
  away) and leave it applied. Extras painted `torpedo` are her torpedo; `BAY_TORPEDO` puts one in a bay. The new
  `Torpedo` model is for the game to drop and run: clips `drop` and `run` (its wooden air fins, part `box`, are
  scaled away in the water; part `screws` turns), sockets `nose` and `wake`.
- **A coat graded down her sides** (`graded` in the numbers, patched in by `GRADED`): the Hellcat's sea blue on top,
  a paler blue down her sides and on her fin, white beneath.
- **Dive flaps full of holes** (`HOLED` in `fitout.py`): the Dauntless.
- **Blisters.** A dome off her middle line is fixed to her and never a turret; a gun in it is a `flexgun.N`. On the
  machines in `BLISTER_CREW` a man is seen at each one (the Betty's and the Nell's waist gunners; the B-29's three
  gunners, who sight through theirs for turrets they do not sit in).
- **Turrets with nobody in them** (`REMOTE` in `planes.py`): the B-29's four are low steel domes, parts `turret.N`
  and `turret.N.guns` like any other.
- **A nose of glass with no step** (`windows_back`): the windows over the pilots, behind the part that is glass all
  round, are framed like the nose. Both pilots and the bomb aimer are seen in it (`NOSE_CREW`).
  The bars of such a nose are her skin's own finish and thin (`nose_frames_paint`, `nose_bar` their thickness beside
  an ordinary canopy's), never pale: pale, thick bars make a white birdcage of her. The B-29's is a smooth dome of a
  few large panes (`nose_cap`: where the ribs begin, so no knot of bars at the tip); the German heavy's is a finer
  lattice. The two differ, as they did.
- **Each own model has her own shape.** A carrier plane that shares a body with the plain ones reads as the same
  plane in other paint. The Hellcat is deep and portly with a chin intake (`scoops`), a short hood with metal
  behind and square-cut tips; the Avenger a deep barrel with a belly that steps up to her lower gun and a squared
  fin; the Val has the rounded, elliptical wing. The plain three stay plain and borrow none of these.
- **Later coats of paint** (`SCHEMES` in `planes.py`; the file's `schemes`). The same machine in other colours as
  the war goes on, from the art director's unit table (`carrier_paint`). Each entry has `from` (the month it comes
  in, `YYYY-MM`), `name`, `colours` (only the paints it changes, by paint name: lay them over the file's `colours`
  by `paint_names`) and, where it changes, `number_ink`. Paint her in the last one whose month has come.

  | file | to begin with | later |
  | --- | --- | --- |
  | `Hellcat` | three blues over white | overall sea blue from 1944-07 |
  | `Dauntless`, `Avenger` | blue-grey over light grey | three blues over white from 1943-02, overall sea blue from 1944-07 |
  | `Zero`, `Kate`, `Val` | pale grey | dark green over grey from 1942-07 |

  The Dauntless and the Avenger are one colour on top to begin with, but their skins are laid out for the three
  blues: the band down their sides and their fins are `upper2`. `airlook.py ... scheme=1944-07` shows a machine in
  a later coat.

  Overall sea blue was the war's one gloss coat, so that entry alone says `finish: "gloss"`: give it a modest sheen
  (the pictures use roughness 0.36, shine 0.4; `GLOSS` in `airshow.py`), never a mirror. Every other coat is matt.
- **The American star by month** (`MARK_MONTHS` in `planes.py`; the file's `mark_months`). The marking changes with
  the calendar on every American aircraft, whatever her paint: `USA-RED` (the star with a red centre) to begin
  with, `USA` (the plain white star) from 1942-06, `USA-BAR` (the star with white bars and a blue surround) from
  1943-09. A file whose `marks` are American carries `mark_months`: a list of `{from, tag}`, the first with no
  `from`. Swap the tag of each of her marks for the last one whose month has come. The red surround of the summer
  of 1943 is left out. `marks.py` draws all three.
- **Japan's navy disc by month** (the same `mark_months`). The five navy types (Zero, Kate, Val, Nell, Betty) wear
  the plain red disc, `JAP-PLAIN`. From 1942-10 to 1943-12 the disc on the FUSELAGE alone has a thin white ring
  round it, `JAP-RING` (the ring a tenth of the disc's width, outside it, in the markings' matt off-white); from
  1944-01 it is plain again. The wings' discs stay plain throughout. So an entry of `mark_months` may carry `on`,
  and then it holds only for the marks whose `place` is that word. Every aircraft's mark says its `place`: `side`
  (her fuselage), `wing`, `fin` or `code` (her number). An entry with no `on` holds for all her marks.
- **Cowl gills** (behind a radial engine; a mesh of their own in the sculptor, `gills`). In the file the ring of
  small flaps behind the cowl is faces of the fuselage in the cowl's paint (`nose`), or, where her cowl is painted
  like the rest of her (`nose` the same colour as `upper`), in `upper` above and `under` below. So a later coat
  laid on by paint name colours them with her. A thin dark line (`line`) marks the gap between each pair, so that
  they are seen without a pale collar round her neck.
- **The Val's spats** (`SPATS` in `planes.py`): the outer face of each spat is in her upper paint and the inner
  face in her under paint, following the line down her side, so that a green Val has green spats, not white socks.
- **The yellow tips of a turning airscrew** (`blur_tip`; the file's `clear.blur_tip` is 0.035) are three soft rings
  laid over each other, widest and faintest outermost, so that the tip ring is as blurred as the blades and about
  a third as strong as it was: a faint warm haze at the rim, not a gold wire.
- **Japan's navy airscrews** (`NAVY_AIRSCREW`, `NAVY_BANDS`, `navy_airscrew` in `planes.py`; the Zero, Kate, Val,
  Nell and Betty, flying and ranged on a deck). They wore no yellow tips. The front of each blade is bare metal
  (`blade`), its back red-brown (`blade_back`), with two thin red bands across it near the tip (`blade_band`, cut
  into the blade at 0.80 to 0.835 and 0.885 to 0.92 of its length), and the spinner is bare metal. Her turning disc
  is pale metal (`blur`) with a faint red ring (`blur_tip`) where the bands lie, as clear as the yellow one is.
- **Matt paint, and less light from below** (`SKIN` and `BACK_LIGHT` in `airshow.py`, the pictures only). The war's
  paints were matt: roughness 0.6, shine 0.25. And the sunlit cloud and haze under her light her belly with half
  their brightness, or a white belly is as bright as the sky behind it and a pale wing seen from just below is lost
  against it (a wing with dihedral shows her under paint to a camera level with her).
- **Bare metal** (`bare` in the numbers; the file says `finish: "bare metal"`): draw her painted skin (`upper`,
  `upper2`, `under`, `nose`) as metal. The pictures use metallic 0.85, roughness 0.4.
- The B-29 has two bomb bays. The model opens the forward one; the rear one's doors are scribed in her belly
  (`SHUT_BAYS`).

**Her record, painted on her** (the owner, 2026-11-18: an ace's kills by his cockpit, a bomber's missions as rows of
small yellow bombs, a star over a mission she led). Each aircraft file carries a `tally`: lists of slots, each slot a
place on her port side and the way her skin faces there (`x, y, z, nx, ny, nz`, the game's axes, like a `marks`
entry), with the mark's `radius` (half its height) and how many stand in a row. The game paints as many marks as her
record in the campaign has earned, first slot first; the rules keep the record (kills by the loser's nation, missions
flown, which of them she led). Past the last slot nothing more is painted.

| list | where | mark |
| --- | --- | --- |
| `kills` | under the port cockpit sill, running aft from the windscreen (on a bomber: beneath her bombs) | `KILL-<nation>`: the plain marking of the nation that lost the machine, in small |
| `rudder` | the port face of the rudder (part `rudder`, so it turns with it); fighters Germany flies | `KILL-BAR`: a white bar a kill |
| `missions` | the port side under the cockpit, rows of twenty (sixteen on a medium bomber, twelve on a two-seater) | `BOMB`: a small yellow bomb standing on its nose |
| `lead` | slot k stands over mission k | `LEAD`: a small yellow star, painted if she led that mission |

Who wears what is the art director's ruling (`habit` in the file; a generic machine says "by nation"): Germany's
fighters wear `rudder` bars; the Soviet Union's wear a small red star a kill in the `kills` slots (`KILL-STAR`);
every other nation's fighters wear the victims' marks there. Bombers of Britain and America wear `missions`, `lead`
and their gunners' `kills`; other nations' bombers wear nothing (their slots are in the file all the same). A victim's
mark is never a party emblem: Germany's is the plain cross, Japan's the red disc, Italy's a small green, white and
red flag, France's her roundel, any other nation's the marking the game draws on its own aircraft. No names, nose art
or badges, and nothing copied from a real machine. A mark is about a hand high, matt and a little worn: it is read
only at the nearest camera. For the pictures `marks.record()` draws them: `airlook.py B17 <out> nose,record
record='{"kills": [["GER", 6]], "missions": 32, "lead": [12, 19]}'`; `Plane(..., record=...)` in a clip.

Paints added after the game's own: `torn` (the inside of a torn-off end), `blur` (the disc of a turning airscrew),
and the fit-out's (`inside`, `leather`, `skin`, `suit`, `vest`, `goggles`, `exhaust`, `gunmetal`, `patch`, `lens`,
`boot`, `rivet`, `rivet_under`, `seam`, `seam_under`, `blur_tip`, three lamps). **Draw `glass`, `blur` and `blur_tip` clear**: the file
gives how clear under `clear` (`glass` 0.3, `blur` 0.07, `blur_tip` 0.035), and then her crew are seen through the
hood. The disc of a turning airscrew (`prop.N.blur`) is a faint disc that leaves the spinner clear, the smear of
each blade over it, and a thin yellow ring near the rim where the blades have yellow tips (British and American
machines; a Japanese navy machine has a faint red ring where her blades' red bands lie); drawn as one even grey disc
it reads as a plastic plate.

Parts: `plane` (root: the fuselage), `wing.port`, `wing.starboard` (each wing outboard of the fuselage with its
engines and guns), `tail` (rear fuselage, tailplane, fins), `prop.N` (blades, numbered from the port side),
`prop.N.blur`, `bombs` where something hangs under her or in her bay, and `torpedo` where she can carry one. Both ends of every break are closed.
Moving surfaces, each a `turn` part with limits: `aileron.port/starboard`, `flap.port/starboard` (machines with
no engines on the wing), `elevator.port/starboard`, `rudder` (or `rudder.port/starboard`), `bay.port/starboard`
(bomb doors, plus opens). Plus on an aileron, flap or elevator is trailing edge down; plus on a rudder is
trailing edge to starboard. Guns: `turret.N` (plus trains it clockwise seen from above) with its child
`turret.N.guns` (plus lifts them), and `flexgun.N` (a gun on a free mounting, keyed by rotation).

Sockets: `engine.N`, `jet.N` (a jet's tailpipe), `gun.N` and `gun.nose` (fixed guns), `turret.N` (gunners' muzzles, riding their guns),
`bombs`, `torpedo`, `hatch`, `hatch.belly`, `wingtip.*`, `tank.*`, `stub.*`, `break.wing.*`, `break.tail`, `fuel`, `trail`.

Clips: `fly` (loop: discs turning, a little life, the controls working), `idle`, `stopped`,
`bank.port/starboard` (ailerons over, elevators up), `peel_off` (fighters), `flaps.down`, `fire`, `fire.turrets`,
`watch` (loop: gunners sweeping the sky), `bombs_away` (the doors open first, then the bombs go), `torpedo_away`,
`load.torpedo` and `load.bombs` (which of two loads she is seen with), `doors.close`,
`hit`, `smoking`, and the three ways down: `fall_burn`, `fall_spin` (the port wing shot off), `fall_explode`
(wings and tail fly off); `bail_out` (one `chute` event for each of the crew who get out: spawn a `Parachute`
there and play its `open`, then `drift`).

**The game flies the machine.** Clips only tip, roll and break her about her own middle. In a fall the game
carries the wreck down: for `fall_burn` along her nose, gaining speed; for `fall_spin` and `fall_explode` as a
falling body that loses its way (see `Plane.fly_on` and `Plane.fall` in `airshow.py` for paths that look right).
A piece that has broken away is still a child of the fuselage in the file; its track already allows for the
fuselage's own turning, so it flutters away rightly if the tracks are simply played.

`Parachute`: parts `chute` (root, the harness point), `canopy` (scaled from a streamer to full), `airman`
(swings). Clips `open`, `drift` (loop), `collapse`. `Bomb`: clip `fall`. `Torpedo`: clips `drop`, `run`.

### Battle damage: bullet holes and flak holes

the owner, 2026-11-18: "if a plane gets hit show the bullet holes or flak holes". Every aircraft has a damage model of
its own, `<Name>Damage` (`damage.py`; `air/<Name>Damage.json` and `.glb`), that lies on her skin. An aircraft that
has not been hit has none, so nothing changes for a game that does not use it.

- It has every part of the aircraft (same names, parents, pivots; no faces of their own) and every clip of hers
  (without her events). Put it where she is and play on it whatever she plays: it follows her, wing off and all.
- Its faces are in parts `damage.1`, `damage.2`, ...: one hit each, hanging on the part of her it struck. A hit is
  "bullets" (a raking row of five to eight holes, unevenly spaced, each a dark hole with bare metal on one stretch
  of its rim only) or "flak" (a ragged tear 30 to 55 cm across, three to six petals of torn metal bent into it, most
  of them dark and one or two catching the light, a halo of soot round it, and a scatter of splinter holes). A
  fighter has eight or nine hits, a heavy bomber fourteen; 1,400 to 2,900 triangles. Holes are larger than life
  (8 to 10 cm) so that a battle camera sees them.
- Three clips show them, with seconds standing for hits: `damage.bullets` held at k shows her first k bullet hits,
  `damage.flak` her first k flak hits (lay one over the other), `damage` the first k of all kinds. At rest all show.
- The file's `damage` lists each hit: `part`, `kind`, `on` (her part), `at`, `facing`, `holes`.
- The faces stand 3.5 to 16 mm off her skin, as her panel lines do. Six flat paints: `hole`, `torn` (bare metal in
  the light), `lip` (bare metal showing faintly through her paint), `bent` (torn metal in the dark of the hole),
  `soot`, `soot_thin`. Three are see-through, and the file says how much under `clear` (lip 0.4, soot 0.35,
  soot_thin 0.17), as an aircraft's file does for her glass. The art director's rule: a whole bright ring round a
  hole reads as a washer on olive drab, and even bright petals round a tear as a paper flower.
- In the clips: `Plane.hurt(bullets, flak, out=(2,))` (`airshow.py`); `out` names the engines that are out (below).
- Made again with `python export.py <out> damage json glb` (six seconds an aircraft).

### An engine out: a feathered airscrew and a scorched nacelle

The air battles, 2026-11-18, for the owner's "if a bomber loses and engine it goes slower and falls out of formation".
Each aircraft with two airscrews or more (`damage.MANY_ENGINED`) has a second layer of the same kind,
`<Name>EngineOut` (`damage.overlay(name, what="engines")`; `air/<Name>EngineOut.json` and `.glb`): lay it on her and
play on it whatever she plays.

- `feather.N`: engine N's airscrew with its blades turned edge on to the wind, and still (her own blades, each turned
  about its own length until it is thinnest seen from dead ahead). On the aircraft herself scale `prop.N` and
  `prop.N.blur` away. A windmilling airscrew needs no model: her own blades, without the disc, turning slowly.
- `scorch.N`: soot laid back over nacelle N and the wing behind it, in the see-through paints `soot` and `soot_thin`
  (`clear`), so that nothing has to change the aircraft's own soot at run time. Her upper side only.
- At rest every part shows. Clips `feather.N` and `scorch.N` touch one part each: held at 0 it is hidden, at 1 shown.
  Hold them always, at 0 for a sound engine; or scale the parts yourself. The file's `engines` lists them.
- Why not in `<Name>Damage`: poses laid over each other multiply their scales (point 6 above), so a part must be
  touched by one clip only. (`damage.bullets` and `damage.flak` are safe for the same reason.)
- Made again with `python export.py <out> engines json glb`. 800 to 1,600 triangles.

### Firing arcs, and a small nation's flag

- A turret's limits are in its file (`turret.N` trains, `turret.N.guns` lifts). By default a turret in her nose or
  tail trains 95 degrees each way and its guns lift from -45 to 60; one under her belly -85 to 10; any other -10
  to 80. A ruling for one aircraft goes in `planes.TURRET_LIMITS` and replaces the default. The Lancaster's are the
  historian's (2026-11-18): nose 95 each way, -45 to 60; mid-upper all round, 0 to 70; tail 95 each way, -60 to 60.
  The files hold no cut-out for her own fins and wings: not firing through them is the game's.
- A hand-held gun (`flexgun.N`, `kind: free`) has no limits in its file. `gunarcs.py <air folder> <out.json>
  <out.md>` reads every one off the exported files and gives each a placeholder arc by where it is and which way it
  points at rest (waist, nose cheek, nose, tail, rear cockpit, under the fuselage): `air/gun-arcs.json`. They are the
  modeller's estimates, not sourced figures.
- The five plain machines a small nation flies (Fighter, Bomber, CarrierFighter, TorpedoBomber, DiveBomber) carry a
  mark of place `fin` and tag `*FIN` on the part `rudder`, both sides (`planes.rudder_flag`): the art director, for
  the owner's "have the country logo show on the tanks and planes just like the major nations". Its `quad` is the flag's
  four corners on the rudder's side in x and z (leading-bottom, trailing-bottom, trailing-top, leading-top); `at` and
  `radius` are its middle and half its height. The game paints there the stripes the unit table gives the country
  (`fin`: dir h, bands top to bottom; dir v, from the leading edge back), as it paints the country's `insignia` where
  a mark's tag is `*`. Their second upper colour (`upper2`, the unit table's `paint2`) covers 36 to 44 percent of the
  upper surfaces in soft-edged blotches; the under surface is its own paint.
- To see one as a country flies her: `python airlook.py Fighter <out> quarter 1280x720x16
  owner=<unit-table.json>#ARG` (her coat, her marking, her rudder flag, from the art director's unit table).
  `high` shows the marks on her wings. Neighbouring layers of one colour in a country's `insignia` are laid at one
  height (Sweden's three crowns are 24 pieces; each layer stands a few millimetres prouder than the last).

## Making them again, and the pictures

```
pip install bpy==5.3.0 numpy pillow            # Blender as a Python module (Python 3.13); needs ffmpeg for clips
python export.py <out> all                     # every model: .json, .glb, .fbx, and index-sea-air.json
python look.py Freighter <out> close,aft       # quick stills while building (small craft: small,smallaft)
python show.py Battleship_UK turn <out>        # ship clips: turn, broadside, sink, capsize
python airshow.py shot_down <out>              # aircraft clips: flypast (plane=Me262 for another machine), shot_down, ways_down, b17_head_on, b17_escort, b17_flak
python airshow.py b17_flak <out> frames=none   # no pictures: only the clip's sound log, <out>/air-b17_flak-sound.json (seconds)
python soundtrack.py <log.json> <sound pack's wav folder> <mix.json> <out.wav> [<video.mp4> <out.mp4>]   # mix a clip's sound, and lay it under the picture
python airlook.py Spitfire <out> front,hood     # aircraft close up (front, hood, glass, rear, over, under, side, profile, quarter, high, tail, tailside, waist, belly, ball, record, rudder, nose, ace; clip=bombs_away@1.6; clip=load.bombs@0; record=JSON; hurt=14,6,2: bullet hits, flak hits, engines out; free with eye=x,y,z look=x,y,z: a close-up of anything, in her own metres)
python sheet.py <out.png> bow+beam <names> 2   # a line-up sheet of ships, each from the bow and on the broadside;  python airshow.py sheet <out.png>
python export.py <out> parks                   # the three deck ranges alone (they are also in `ships` and `all`)
python show.py Carrier_USA turn <out> month=1942-06   # a carrier in a month: her range and its paint are that month's
python shipcheck.py loose all                  # every piece of every ship that touches nothing else of her, and points in no face
python shipcheck.py boxes Battleship_JAP       # her largest plain boxes and bars, to see that none is out of scale
```

Run both checks after a change to `ships.py` or `shipyard.py`. A picture shows one corner of a ship; these look at
all of her. `boxes` is the one that finds a fitting built far too large (the aerial over the Japanese towers was once
a solid sheet 20 m wide, because a loop had reused the name of the tower's size: never name a loop's counter after a
size that is wanted after the loop).

Rendering is Cycles on the CPU (EEVEE cannot start without a display). A 960x540 frame at 12 samples takes 10 to
25 seconds on four cores. `stage.py` holds the sea (swell, whitecaps, haze, a painted wake), the sky, a cloud
deck, and the effects (soft puffs: smoke, spray, flame, splashes, a magazine blast). `marks.py` draws national
markings for the pictures only; the game paints its own from the model's `marks`.

The wake (`paint_wake` and `Sea.wake` in `stage.py`) is a picture painted once to the ship's measures: red the white
water, green the churned green under it, blue the crests of her bow wave. Two lessons (the art director, 2026-11-18,
of a carrier's clip). The crests are laid on the sea as painted and never multiplied by the streaks that go by with
the water: cut across by those, each arm of the bow wave became "a row of bright white dashes of equal size and
spacing, like road paint". An arm is a faint crest that comes and goes in lengths of every size, wanders, swells and
thins, soft at its ends. And the foam astern is one pale streak without a break, whitest at the stern, that widens
and fades in uneven patches: a hard cut to white-or-nothing made it a fan of white stripes.

Flame and the light of a flash (`flames`, `light`, `gun`, `burst`, `fire`, `blast` in `stage.py`). Flame is ragged
tongues thrown out from the place that burns, deep orange, gone in a frame or two, breaking at once into smoke: a
gun's flash drawn as smooth glowing balls in a row read as a rocket's exhaust, and a magazine drawn as big soft balls
read as a balloon. The light a flash throws is weak and short: only what stands within a few lengths of the gun is
lit, to about half as bright again as the day, for a frame or two, one light for a turret's salvo, and it hardly
shines in the water. At a hundred times that the whole ship went near-white and a glittering road of light ran down
the sea, like a low sun.

Flame's colour is measured, not judged by eye (the art director, 2026-11-18: the bridge fire, the magazine and the
gun flash had all passed by eye and measured peach, about 230,177,140, where deep orange is 195 to 230 / 110 to 125 /
40 to 55). Two causes. The tone curve (AgX) bleaches a bright flame toward white whatever its hue: a flat patch
thrown at 2.5, 0.77, 0.08 comes out 248,191,151 and one at 0.95, 0.18, 0.03 comes out 225,118,58, so a tongue is
thrown at about that (its colour is a seventh of it, the stuff's strength being 7), redder and dimmer at its tip,
with a small paler heart. And a tongue that dies by going thin all over lets the pale sky through, which is peach
again: it dies by being eaten away and stays solid where it is left. `flamemeasure`-style check: take the warm pixels
of a frame (red well over blue) and read their middle.

A magazine's blast (`blast`, big) throws smoke that is coloured by how high it is thrown: fire light only reaches a
cloud's foot, so it is warm in its lower third while the fire burns, grey-brown in the middle and charcoal at the
top, and the warm foot cools in a second. Tan to its top it read as a dust cloud beside the black fire smoke. The
smoke born at the deck comes in over a third to half a second, so it does not cover the fire from the first frame.
Low at the deck is a small yellow heart (thrown at about 1.3, 0.75, 0, which the tone curve gives as 225,187,104:
blue stays low, so it is yellow and never peach), with dice and names of its own (`name="heart"`); the tongues'
tips are a dark red-brown. The blast's old dice are thrown in the order they always were, so the frames after the
blast has cleared match the ones rendered before the change (frame 62 of the sinking: mean difference 0.5 of 255).

A tongue of flame's shape (`_flame_mat`). As a plain stretched ball a tongue was a lens-shaped oval with a pale line
down its middle, and a ball of them read as orange leaves, a flower, a tulip. A tongue now keeps only the middle of
its ball as it nears the tip, so it is fat near the root and drawn out thin; broad notches and its own streaks tear
its edge; its tip is soft, because the ball's face turns slowly there; and its yellower root follows how far along
it is and its streaks, never how it faces the camera (that drew the line). Tongues are long and thin (a width of a
fifth to a third of the length) and are rooted through the middle of a ball of flame, so its heart is not a hole.
A heart is a few short yellow tongues, never a round glowing ball; the throws the old balls made are still made, so
the dice after them are as they were. An engine fire's tongues are set back into the place that burns, or their
blunt root ends show as a row of round heads. `flametest`-style check: three balls of flame against the sky at two
moments, looked at twice size, before any clip.

Smoke seen later and from near by (`trail` in `airshow.py`, `_place` in `stage.py`). A trail's puffs of one age
all live as long as each other and drift little, or those that die early leave the rest standing as a chain of
separate ovals; and a puff thins away as the camera comes up to it, or its rim shows like a flat glass plate. Bullet
strikes are a spit of small orange tongues and a dark scrap, never a round glowing bead.

White water at a sinking (`froth`, `boil`, `steam`, `slick` in `stage.py`; `sink` in `show.py`). Three lessons.
Foam laid about the middle of her deck is under her and none of it shows: it is laid outside the line of her side,
at the places where the sea has climbed more than half way to her deck's edge (`_goes_under` finds them from her
pose). From a camera low over the sea a flat patch is a sliver a few pixels deep, so white water needs height:
spouts against her side, and where the last of her went down domes of air bursting up several metres. And the
heaviest of it belongs in the middle, where the broken ends went down, with the oil welling up there and spreading
outward over the seconds; each half's own line is lighter. The oil is seen edge on from that camera too, so it starts
as soon as she breaks, spreads fast at first and reaches well clear of her side (85 m in the battleship's clip), and
it lies under the foam, never over it.

Foam on the sea (`foam` and the kind "foam" in `stage.py`; a splash's foot and the froth where a ship goes under).
One broad flat patch, however ragged its stuff, reads as a white plate laid on the sea. Churned water is a patch at
the heart and a scatter of smaller ones about it, each drawn out into a streak, each with its own life, drifting a
little apart; the stuff has holes and lace all through it and thins to nothing at its rim, pale green where it is
thick and white where thin (faint: pushed harder it reads as paint), and as a patch dies its holes open rather than
the whole growing paler. Kept off pure white (about 0.84, 0.9, 0.88 in the sun). The oil slick keeps the plain
"flat" stuff: dark and matt but for a tenth of dull shine, and how far a patch reaches differs all the way round it,
so its rim is bays and tongues (a round rim showed from the battle camera as a smooth curve).

A shell's splash (`splash` and the kinds "jet" and "ring" in `stage.py`). It goes up fast and narrow. Built of soft
puffs thrown up under gravity alone, its first half second was "a soft white cotton-wool mound swelling at the
waterline, like steam from a kettle" (the art director, 2026-11-18). A column is jets of solid water, each a ball
drawn out tall and stood upright, thrown to its own height against a strong drag, so it is at four fifths of its
height in two frames: a dense core that narrows upward, thin streaks close in along its sides, a feathered head of
thin jets each at its own height and lean, drops falling out of it, and a dark ragged ring of disturbed water
spreading at its foot. The soft puffs come in slowly after it and are only the mist at its base and the curtain that
falls; `settle=(a, b)` brings that curtain down, spread and gone, between two ages of the splash (left alone it
hangs four seconds, and in the sinking it stood "as a white rope by her bow" in front of the blast). Three things
that went wrong on the way: jets out of the top that stand parallel read as a fork; thin jets
that are fat and splayed read as petals; and stuff that tears only at its very rim reads as a wax candle (it tears in
from the outer quarter now, and most toward its upper end).

Mending a clip by frames. A clip need not be rendered again for one fault: `show.py` and `airshow.py` take
`frames=43,44,45`, `stage.film` skips a frame that is already on disk and still steps every effect through it, and
`kit.encode` joins the folder. Render the mended frames from a copy of the code the clip was made with, changed only
where the mend is. For a thing added (the splash's column), give it dice of its own and names of its own (`rng` and
`name` of `puff`): the other puffs then keep their throws and their names, and a puff's name decides its pattern, so
the first frame after the mend comes out as it was. Check that by subtracting the two. For a thing moved (a bomber
stepped clear of another's smoke), find the frames it is in by projecting it into the camera. Several renders may share
one folder with frame lists that do not overlap; after the join, look at every frame's sea (one worker once read the
wake's picture while another was writing it and gave a frame a white sea; the picture is now moved into place whole).

Two lessons of the close fly-past, kept in `airshow.py`. The camera goes nearly all the way round the machine, so
somewhere it looks up-sun, and there the sun's glare off the wings washed the camouflage out to cream: the sun now
stands so that the glare falls in the gap the camera never visits (`SUN`), and a painted skin shines a little less
(`SKIN`). A machine that only comes late in the war carries its `year` in its file, and its sheet label says
"from 1944"; one that needs a technology and has no year says "by research".

Battle scenes in the air (`b17_head_on`, `b17_escort`, `b17_flak` in `airshow.py`). Each is a few seconds of a
fight round a box of B-17s, built from the same parts: `bombers()` (the box, each with her drone and her gunners),
`Flight` (a fighter's path through keyed points, banking into its turns), `guns()`, `gunners()`, `strikes()`, `trail()`,
`fireball()`, `flak()`. Three rules were learnt making them:

- **No machine closes faster than it could fly.** The box flies at 95 m/s. A fighter creeping up astern closes at 40
  to 50 m/s, an escort coming down at about 100, a head-on pass at about 245. Keys set by eye came out over 900 km/h.
- **Tracers** (the owner, 2026-11-18: "1 out of every 5 bullets with yellow"). `TRACER` and `guns()`: every fifth round
  of each gun is a yellow streak, the four between are not drawn, and the guns' belts are out of step. A streak is
  16 m long (a film shutter's worth), a solid core with a faint glow (`_tracer_mat`), and never thinner than a few
  pixels (`puff(least=)`; beyond 300 m it is let dwindle, or a sky of far tracers is confetti). Its yellow is
  measured: radiance about 1.05, 0.93, 0 shows 213, 199, 104; the flames' 1.4, 0.85, 0 is amber, and anything
  brighter is cream. The camera must be set for a frame before `A.at(t)`, because the least thickness is worked out
  from it. Every round gives a short yellow tongue at the muzzle (a round bright ball there was a cream bead).
- **Flak** is one dense black ball of big puffs one on another, lumps round it and two or three stubby arms, left
  standing in the air while the box flies on. Three dozen small puffs thrown wide were a bunch of dots.

A ring round every puff (`_face` in `stage.py`). The layer weight's "facing" forgets the sign of the smoothed normal,
so at a puff's outline, where that normal tips away from the camera, it rose again: a faint dark ring round every puff
of smoke (black flak against the sky stood as frogspawn) and a crisp brushed edge on every tongue of flame. `_face()`
works it out from where the sight line passes the ball's middle, in the ball's own space; for a tongue, from the
normal with its sign kept. Use it in any new effect's stuff. (In Blender 5.3 the vector transform node's first socket
is not its vector: sockets are taken by name. Linked to the wrong one it fails without a word.)

A clip's sound (`Air.cue`, `Air.hear`, `Air.sound_file`; `soundtrack.py`). A scene says what is heard as it says what
is seen: the name of a recording in the project's approved sound pack, when, and what it rides on. `airshow.py` writes
that beside the frames as a log of names and numbers (where the camera was and where each sound was on every frame).
`soundtrack.py` mixes it by the sound director's rules (`mix.json`): the microphone stands between the camera and what
it looks at; every sound falls away and dulls with distance by its family's law; a blast farther than 150 m is heard
after it is seen; engine loops bend with speed toward or away; a fighter going by within 300 m plays its own fly-past
recording, set so its loudest moment falls when it is nearest; guns are their burst recording laid end to end while
they fire, six at once; a machine going down dips the rest; a limiter keeps the whole under -1 dB. This repository
holds no sound: the mixer reads the pack where it lies, and a name the pack does not hold is silent, never made up.

## The finer ships

A second set of the same ships, fitted out for a close camera (100,000 to 220,000 faces near), made and finished apart
from the set above, which stays as it is:

```
python fineships.py <out> Cruiser_JAP,Freighter --was=<folder of the game's files>   # build, check, finish
python fineships.py <out> Cruiser_JAP --raw --was=<...>                              # the near shape alone, in seconds
python shipfine.py <out> <any ship.json>                                             # finish a file made elsewhere
python loosecheck.py <file> 0.09 8      # pieces that touch nothing
python clashcheck.py <file>             # guns at rest that lie through something
```

`shipfit.py` holds the fittings every navy shares (gun houses, light guns with their crews, tubes, boats, bridges'
parts, radars, funnels, men); `fineships.py` the destroyers, `finebig.py` the cruisers and battleships, `finemerch.py`
the merchantmen, `finecarrier.py` the plain carrier, `finesubs.py` three submarines. A finished file has `near`, `mid`
and `far`, each with `shade` and no `clips` or `blend` (see the head of `shipfine.py`).

- `--was` must say "as the battle knows her": the battle finds guns, tubes, screws, lifts and sockets by name and place.
- Nobody stands at the merchantmen's guns or the submarines' deck guns: the battle puts its own crews there, from places
  written in its own code.
- A face that names one corner twice crashes Blender's renderer; `fineships.raw` drops them.
- `far` here is a smaller mesh than the plain set's `far` (6,000 to 9,000 faces for a big ship); `mid` stands between it and `near`.

## Not done yet

- Sound: events are keyed to the sound director's names where a real recording exists (`ship_gun_heavy`,
  `ship_gun_medium`, `ship_guns`, `shell_impact_near`, `magazine_explosion`, `fire_loop`, `fire_small_loop` (an
  aircraft's engine burning), `depth_charge`, and under way two loops together by her size: `ship_wash_loop` or, for
  destroyers, surfaced submarines and landing craft, `destroyer_wash_loop`, over `ship_engine_loop` or, for merchants
  and the liner, `ship_steam_engine_loop`; `plane_guns`, `gunner_burst`, `ricochet_01`, `plane_down`, `plane_explode`,
  `fighter_engine_loop`, `aero_engine_idle_loop`, `b17_drone_loop`, `b24_drone_loop`, `bomber_medium_loop`,
  `stuka_drone_loop`, `jet_engine_loop`; list in `/mnt/project-files/sound/battle-pack/sound-list.json`). The owner approved the
  pack on 2026-11-18 (ruling 144 is met), so the game may now play these: MP3s with `mp3-list.json` for the browser game,
  `wav/` for the 3D game, credits owed in the pack's README. Every keyed name with a recording is in the pack (checked against the 59 ship
  and aircraft files). A model file carries names only; no sound file is added by these tools. Names with no recording
  yet, which stay silent: `bomb_release`,
  `bomb_doors`, `aircraft_break_up`, `parachute_open`, `ship_sinking`, `torpedo_launch`,
  `torpedo_run_loop`,
  `depth_charge_roll`, `depth_charge_thrower`, `dive_alarm`, `surfacing`, `lift_motor`, `craft_grounds`,
  `ramp_drop`, `ramp_winch`.
- Two exports of the same code write ten aircraft (those with gunners: the heavy and medium bombers, the Stuka, the
  Val, the Avenger) with the same points in another order over part of the mesh. Each file is whole and right in
  itself; do not match one file's points to another's by their numbers. The cause is not found yet.
- Effects are named in events but not built for the game; the pictures use Blender-only effects from `stage.py`.
- Aircraft that fly have no undercarriage that lowers (the machines of a deck range stand on fixed legs of their
  own). No wings that fold and no arrester hook that drops, so a range is spread wings and all.
- A deck range is fighters only. The torpedo and dive bombers of an air group are not ranged yet.
- Camouflage patches are blended from point to point of the skin, so their edges are as soft as the skin's grain is
  coarse. The art director would like the 1940 British and German schemes tight-edged (a hand's width); that needs
  the skin cut along the patch edges, or the patches drawn in the game's shader. Soft is right for the Soviet
  greens and the Me 262's clouds. Short of that, `grain` in a machine's numbers halves the wing's mesh and a
  `graded` coat of straight lines then holds an edge a hand's width and a half broad (the Me 262's splinter).
- One plain mesh (`far`) per model; no third level of detail.
- The men and tanks in the landing craft are stand-ins; the land team's soldiers and tanks should stand there.
- No beach in the pictures' stage, so there is no clip of a landing yet.
