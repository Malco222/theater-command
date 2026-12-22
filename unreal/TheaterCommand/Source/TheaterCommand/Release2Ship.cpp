#include "Release2Ship.h"

#include "TheaterCommand.h"
#include "CoreGlobals.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"

namespace
{
	using Release2Ship::EKind;
	using Release2Ship::FFeature;

	/** Where his own choices on OPTIONS are kept (the Battle rules card keeps its own, in [TheaterCommand.LandRules]). */
	const TCHAR* const ShipSection = TEXT("TheaterCommand.Release2");

	// The list, in OPTIONS' order. bShips true: ON in the build Brian plays. false: OFF, and Note says why.
	// (To hold a feature back after the Mac pass or the art director: its bShips to false and the reason in Note. Nothing
	// else changes: its row leaves OPTIONS, its words stay out, its own switch reads as before the list.)
	const FFeature ShipList[] = {
		// ---- The ground battle's looks (the ground, and the grass, trees and sky; the soldiers' detail) ----
		{ TEXT("wind"), EKind::Launch, TEXT("Battle looks: wind in the grass and trees"), TEXT("Grass, corn and trees sway in the day's gusts, with a light sheen. Off: the field stands still."), TEXT("-TheaterLandWind"), true, TEXT("AD PASS 23 Nov 15:00Z; the Mac's stills and 45 fps in the final pass"), false },
		{ TEXT("cloudshadows"), EKind::Launch, TEXT("Battle looks: cloud shadows"), TEXT("The shadows of the day's clouds drift across the fields. Off: the light lies even."), TEXT("-TheaterLandCloudShadows"), true, TEXT("AD PASS 23 Nov 15:00Z; Mac in the final pass"), false },
		{ TEXT("sunshafts"), EKind::Launch, TEXT("Battle looks: shafts of a low sun"), TEXT("A low sun throws shafts of light through smoke and trees. Off: none."), TEXT("-TheaterLandSunShafts"), true, TEXT("AD PASS 23 Nov 15:00Z; Mac in the final pass"), false },
		{ TEXT("darkread"), EKind::Launch, TEXT("Battle camera: the dark reading"), TEXT("The camera reads how dark the picture is and steps back from a black shot. Off: it never reads the picture."), TEXT("-TheaterLandDarkRead"), false, TEXT("pass 2 (1.5.2 final 8571f14d6, Brian 20:48Z \"ship 1.5.2 as tested\"): 1.5.2 ships the dark reading OFF unless -TheaterLandDarkRead; the Mac's m2 B3 Normandy reading: 55/44/44 fps on against 55/45/46 off over 541 reads, 0 dark shots by day; -TheaterLandNoDarkRead still keeps it off; ON only when the camera thread's cheaper reading (read only in low light) passes the Mac within 1 fps"), false },
		{ TEXT("detailmen"), EKind::Launch, TEXT("Battle looks: soldiers in full detail"), TEXT("Every soldier is drawn to the detail of the tanks beside him: his face, his kit, his own army's uniform. Off: the plainer soldiers."), TEXT("-TheaterLandDetailMen"), true, TEXT("AD PASS (German rifleman, 24 Nov 17:01Z); Mac 45 fps in the final pass"), false },
		{ TEXT("marks"), EKind::Launch, TEXT("Battle looks: tank markings"), TEXT("Tanks carry their army's national markings and numbers. Off: plain hulls."), TEXT("-TheaterLandMarks"), true, TEXT("AD PASS 24 Nov 05:29Z; Mac in the final pass"), false },
		{ TEXT("smoothtanks"), EKind::Launch, TEXT("Battle looks: tanks drive smoothly"), TEXT("Tanks roll along smooth curves instead of turning in jerks. Off: as they drove before."), TEXT("-TheaterLandSmoothTanks"), true, TEXT("built 85a482e0; Mac look in the final pass"), false },
		{ TEXT("falling"), EKind::Launch, TEXT("Battle looks: rain you can see"), TEXT("When the campaign's weather brings rain to a battle, you see it falling round you under a grey sky, the air thickens and the light dulls, wet ground darkens, shines and holds water in its ruts, and you hear the rain. Off: nothing falls, the day as drawn."), TEXT("-TheaterLandFalling"), false, TEXT("built 25 Nov (look bible G10); AD round 2 PASS TO THE MAC 12:21Z; waits the Mac's shots 1-5 (ratios, units at 300/600 m, corn from above, a pan) and 45 fps in a downpour"), false },
		{ TEXT("fallingsnow"), EKind::Launch, TEXT("Battle looks: snow you can see falling"), TEXT("When the campaign's weather brings snow down on a battle, you see the flakes drifting round you under a grey sky, and the far field fades into it. Works with rain you can see. Off: the snow lies, none falls."), TEXT("-TheaterLandFallingSnow"), false, TEXT("built 25 Nov with \"falling\" (G10); AD round 2 PASS TO THE MAC on a short lead; waits the Mac's shots 6-8 (the lid 15 under the snow, units at 300/600 m, flakes); may ship off, or capped by pick.snow.most, while rain ships"), false },
		{ TEXT("houses"), EKind::TrialWord, TEXT("Battle looks: farms and villages in full detail"), TEXT("Farmhouses, barns, byres, village houses, the izba and khata of the east and burnt-out houses, drawn in full. Off: the plainer houses."), TEXT("houses"), true, TEXT("AD PASS (Normandy, izba, khata, burnt house); Mac stills in the final pass"), false },
		{ TEXT("church"), EKind::TrialWord, TEXT("Battle looks: village churches"), TEXT("A village has its church, with its tower over the roofs. Off: none."), TEXT("church"), true, TEXT("AD PASS 22 Nov 23:42Z; Mac in the final pass"), false },
		{ TEXT("walltop"), EKind::TrialWord, TEXT("Battle looks: broken wall tops"), TEXT("Old stone walls in the south are broken along their tops, as in Italy. Off: level walls."), TEXT("walltop"), true, TEXT("AD PASS 22 Nov 23:42Z; Mac in the final pass"), false },
		{ TEXT("spruce"), EKind::TrialWord, TEXT("Battle looks: dark winter spruce"), TEXT("Spruce woods stand dark against the snow, as they look from above. Off: the plainer woods."), TEXT("spruce"), true, TEXT("the AD's gate 25 Nov 14:02Z: NOT YET, small mend, stays ON (snow-laden boughs as hard shards under about 15 m, B4 shot 3). Pass 2 carries the mend (nu6w43 f71c0a7e: each bough's snow soft-edged and frosted, near models only); waits B4 shot 3 again on the Mac and the AD"), false },
		{ TEXT("edge"), EKind::TrialWord, TEXT("Battle looks: wood edges that wander"), TEXT("The edge of a wood runs along a wandering line, with saplings and scrub in front of it. Off: straighter edges."), TEXT("edge"), true, TEXT("AD PASS 22 Nov 23:42Z; Mac in the final pass"), false },
		{ TEXT("kunai"), EKind::TrialWord, TEXT("Battle looks: kunai grass"), TEXT("The tall kunai grass of the Pacific islands, with its plumes. Off: plain grass."), TEXT("kunai"), false, TEXT("the AD's gate 25 Nov 14:02Z: OFF (B11 33 to 50 a second). Pass 1b's pair on Panama City: without 59/49/52 (worst 48), with 58/45/52 (worst 44), 4 apart at 40 s. The AD 15:01Z: thin first (a fifth fewer plants in the far half of its reach, the near 30 m as thick), then ON if the pair's gap at 40 s is 3 or less and its worst second 45 or better; if thinning buys nothing, ON as it stands"), false },
		{ TEXT("rice"), EKind::TrialWord, TEXT("Battle looks: rice country"), TEXT("Fields in rice country are paddies behind their low banks. Off: ordinary fields."), TEXT("rice"), false, TEXT("the AD's gate 25 Nov 14:02Z: OFF. No Mac field drew it and its frame rate was never measured. One rice ticket (China or Burma) with a still and its rates"), false },
		{ TEXT("plain"), EKind::TrialWord, TEXT("Battle looks: dry plains"), TEXT("Dry plains look like dry plains: thin grass, bare earth and scrub. Off: the greener ground."), TEXT("plain"), true, TEXT("AD PASS 23 Nov (some months' stills owed); Mac fps in the final pass"), false },
		{ TEXT("america"), EKind::TrialWord, TEXT("Battle looks: North American farmland"), TEXT("Fields in North America are laid out in its own big square farms. Off: the European pattern."), TEXT("america"), true, TEXT("AD PASS 23 Nov (some months' stills owed); Mac fps in the final pass"), false },
		{ TEXT("runs"), EKind::TrialWord, TEXT("Battle looks: men run in their own strides"), TEXT("Men in a squad run each in his own stride instead of in step. Off: in step."), TEXT("runs"), true, TEXT("AD and Mac in the final pass"), false },
		{ TEXT("deserthouses"), EKind::TrialWord, TEXT("Battle looks: desert towns' houses in full detail"), TEXT(""), TEXT("deserthouses"), false, TEXT("the AD's first review NOT YET (six mends, one more round); no Mac look yet"), false },
		{ TEXT("desertland"), EKind::TrialWord, TEXT("Battle looks: desert wadis and ridges"), TEXT(""), TEXT("desertland"), false, TEXT("pass 2 (nu6w43 12681e5a + round 2 972039b1 + tune 3ae03fbc, the AD's B5 ask: a wadi cut with a dark foot and a stony bed across every desert field, camel thorn thick on its banks, a low ridge 300 to 700 m out; the AD passed round 2 to the Mac 15:11Z); off, the desert is byte for byte as before; Mac B5 with -TheaterLandTrial=desertland, then the AD"), false },
		{ TEXT("islandsand"), EKind::TrialWord, TEXT("Battle looks: island sand and surf line"), TEXT(""), TEXT("islandsand"), false, TEXT("pass 2 (environments' patch on 12681e5a, LandTropic.cpp: warm sand on the islands, a darker, wider wet band at the water); off, the island is byte for byte as before; the AD passed it to the Mac 15:04Z with the shade tune (nu6w43 38258d63); Mac B11 island coast with -TheaterLandTrial=islandsand, then the AD's read"), false },
		{ TEXT("birchbark"), EKind::TrialWord, TEXT("Battle looks: birch bark"), TEXT(""), TEXT("birchbark"), false, TEXT("pass 2 (nu6w43 007d52f7 + d8c40e53 tune: half as many marks again on the lowest 3 m, one in five an eyebrow where a branch was; near birches get off-white bark with short dark marks and a dark foot in place of black bands; near birch 4840 triangles against 4272, middle and far gain none); off, the birches are byte for byte as before; at the AD 15:25Z; Mac B2 and B7 (the gate field's birches) without and with -TheaterLandTrial=birchbark, fps at 20/40/60 s both ways"), false },
		{ TEXT("sheds"), EKind::TrialWord, TEXT("Battle looks: the steppe farm's long sheds"), TEXT(""), TEXT("sheds"), false, TEXT("pass 2 (nu6w43 925f4918 + ad268b23, then v3 7ba051e7 + f3e81f47 + a34ad90e: the steppe barn and cow shed in clay under grey thatch, the historian's, replacing the boards on the same word; the AD passed v3 on the cloud pictures 19:37Z; Brian's 17:13Z steppe screenshot); off, Normandy and Prokhorovka digests unchanged; on, Prokhorovka tiles 9c87d309be6e0e39, the village tile 7,864 -> 35,749 built triangles; Mac (run sheet P22): Prokhorovka, the village (pass 1's B view of the khata and the long shed's gable) without and with -TheaterLandTrial=sheds, fps at 20/40/60 s, one still each from the same eye; the shell-hit gable's stub 12 L or more over the inside; no sparkle between thatch panels on the long shed from 15 m"), false },
		{ TEXT("feet"), EKind::TrialWord, TEXT("Battle looks: clear footing round bushes and trunks"), TEXT(""), TEXT("feet"), false, TEXT("pass 2 (nu6w43 64ef4643; Brian 16:35Z, \"the grass is blowing through tree\"): every bush, hedge shrub, trunk and stack keeps a clear footing, no tall grass, flowers or ferns planted inside it; dial word feetwide widens it (=all turns both on); never dearer (Normandy's 120 m square 14,635 pieces off, 14,382 feet, 14,359 feet,feetwide); digests unchanged; the AD passed it on the cloud pictures 19:37Z; Mac (run sheet P31): 10 s at a Normandy hedge and 10 s at a tree trunk in the stiffest breeze, with -TheaterLandTrial=feet and with feet,feetwide; passes if no blade tip inside a bush's leaves or across a trunk, no bare ring wider than 0.3 m from 10 m, frame rate not lower; then ON"), false },
		{ TEXT("teamguns"), EKind::TrialWord, TEXT("Battle looks: machine gun and mortar teams"), TEXT(""), TEXT("teamguns"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): each support team's key man drawn at his machine gun on its mount or his mortar (f8974f4f, Brian 25 Nov); new engine code, at the pre-check; Mac first build, stills and a paired run with -TheaterLandNoTeamGuns, then the AD"), false },
		{ TEXT("gunners"), EKind::TrialWord, TEXT("Battle looks: the section's machine gunner"), TEXT(""), TEXT("gunners"), false, TEXT("pass 2 (ground uhhxrn 47da7978 + soldiers labtrr 854cb3d0): each section's gunner with his own gun, the German MG 42, his MG 34 before July 1942; a halted section gunner lies behind his gun (ground 2684c74a); at the pre-check; Mac stills, then the AD"), false },
		{ TEXT("glasses"), EKind::TrialWord, TEXT("Battle looks: tank commanders' field glasses"), TEXT(""), TEXT("glasses"), false, TEXT("pass 2 (ground uhhxrn 2684c74a; Brian 16:35Z, a Sherman commander holding a weapon where his glasses should be): the commander's field glasses drawn where his clip holds them (Binoculars.json, prop key binoculars), put away when the clip has none; -TheaterLandNoGlasses takes them out again; at the pre-check (LandBattle.cpp, not compiled in the cloud); Mac: Normandy, a Sherman with its commander up, close eye, without and with -TheaterLandTrial=glasses, one still each; then the AD"), false },
		{ TEXT("leave"), EKind::TrialWord, TEXT("Battle looks: men leave the field on their feet"), TEXT(""), TEXT("leave"), false, TEXT("pass 2 (ground uhhxrn 1e37cf3c; Brian 17:11Z, \"some soldiers freeze and then disappear\"): a man whose block falls back off the field walks or runs on and is hidden once out of the picture, not stopped dead and cut; a body left standing where the camera last saw it is drawn again; -TheaterLandNoLeave off whatever the word says; Mac: Normandy custom battle, All fall back at about 60 s, 20 s of the men at the edge from a soldier's height and from the general's, paired with -TheaterLandNoLeave, passes if no man stops mid-stride and none blinks out in the picture (log: men who left the place they were last drawn); the overfull lorry's last men seated in her bed ride on this word too (ground 04e8ea03); then ON"), false },
		{ TEXT("burntcoat"), EKind::TrialWord, TEXT("Battle looks: burnt wrecks in soot, rust and ash"), TEXT(""), TEXT("burntcoat"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): a burnt-out wreck in soot, rust and ash, each point its own (1e550bf4; pre-check PASS 15:41Z); Mac needs TC_REBUILD=M_LandSteel, then the AD"), false },
		{ TEXT("desertstop"), EKind::TrialWord, TEXT("Battle looks: desert sand stopped down"), TEXT(""), TEXT("desertstop"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): the desert's fields half a stop down for sand that washed pale on the Mac (faabad93, the AD's ask); before and after still"), false },
		{ TEXT("islandstop"), EKind::TrialWord, TEXT("Battle looks: island sand stopped down"), TEXT(""), TEXT("islandstop"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): an island's fields a third of a stop down (faabad93, the AD's ask); before and after still"), false },
		{ TEXT("eastgold"), EKind::TrialWord, TEXT("Battle looks: the east's gold summer"), TEXT(""), TEXT("eastgold"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): the east's summer graded as its own theatre, steppe haze and the T2 grade (environments c6121f54 + 8832b0f7 + 1a050591); Mac stills, then the AD"), false },
		{ TEXT("medwall"), EKind::TrialWord, TEXT("Battle looks: Italy's dry stone walls"), TEXT(""), TEXT("medwall"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): Italy's field walls as warm dry stone with thickets (environments d41f379d + 4fd7319e); Mac stills, then the AD"), false },
		{ TEXT("sprucedepth"), EKind::TrialWord, TEXT("Battle looks: deep spruce woods"), TEXT(""), TEXT("sprucedepth"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): a deep, ragged spruce wood, not a comb (environments f9f74678 + 2 mends); Mac stills, then the AD"), false },
		{ TEXT("farmgrass"), EKind::TrialWord, TEXT("Battle looks: eastern grassland in tussocks"), TEXT(""), TEXT("farmgrass"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): eastern grassland as sward and tussocks in clumps, judged with heads (environments aef04817); Mac stills, then the AD"), false },
		{ TEXT("wintergrass"), EKind::TrialWord, TEXT("Battle looks: dry stalks in the snow"), TEXT(""), TEXT("wintergrass"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): the farmland's dry stalks weathered and bent in the snow (environments 54973aec + a471fa57); Mac B4 stills, then the AD"), false },
		{ TEXT("fieldtone"), EKind::TrialWord, TEXT("Battle looks: each field its own tone"), TEXT(""), TEXT("fieldtone"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): no two pastures of one crop one green (environments 91eab2a6 + 526ab2fe); Mac stills, then the AD"), false },
		{ TEXT("heads"), EKind::TrialWord, TEXT("Battle looks: seed heads and meadow flowers"), TEXT(""), TEXT("heads"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): grass seed heads and meadow flowers (environments 63dd16d1); Mac stills, then the AD"), false },
		{ TEXT("city"), EKind::TrialWord, TEXT("Battle looks: ruined cities"), TEXT(""), TEXT("city"), false, TEXT("pass 2 (q82imy 1d615923, the AD's three ride-along mends on 38b6ab24): waits the Mac's stills at the capital-east field (avenue, core street, suburb, barricade) and 45 fps in the core, then the AD"), false },
		{ TEXT("scorch"), EKind::TrialWord, TEXT("Battle looks: scorched ground round burnt-out vehicles"), TEXT(""), TEXT("scorch"), false, TEXT("pass 2 (nu6w43 50c648ff): the crater sheet passes; waits the effects timing and a Mac A/B, then the AD"), false },
		{ TEXT("trigh"), EKind::TrialWord, TEXT("Battle looks: desert wheel tracks"), TEXT(""), TEXT("trigh"), false, TEXT("pass 2 (nu6w43 3e5946b2 + 3b0b72bb): waits the 3D pre-check's compile and its A/B shots (the desert at 31.5N 25.0E)"), false },
		{ TEXT("wetlook"), EKind::TrialWord, TEXT(""), TEXT(""), TEXT("wet"), true, TEXT("the look of the Battle rules card's Wet mud row (its switch); the AD's gate 25 Nov 14:02Z: NOT YET, small mend, stays ON (the wet row's note)"), false },
		{ TEXT("wornlook"), EKind::TrialWord, TEXT(""), TEXT(""), TEXT("worn"), true, TEXT("the look of the Battle rules card's Worn uniforms row (its switch)"), false },
		{ TEXT("capturedlook"), EKind::TrialWord, TEXT(""), TEXT(""), TEXT("captured"), true, TEXT("the look of the Battle rules card's Captured tanks row (its switch)"), false },
		// ---- The ground battle's fight (the effects) ----
		{ TEXT("bailout"), EKind::Launch, TEXT("Battle effects: crews bail out"), TEXT("The crew of a knocked-out tank climbs out and runs for cover before she brews up. Off: no one gets out."), TEXT("-TheaterLandBailOut"), true, TEXT("AD PASS 23 Nov 19:33Z; Mac in the final pass"), false },
		{ TEXT("bailsmoke"), EKind::Launch, TEXT("Battle effects: smoke covers a bail-out"), TEXT("With the enemy close, a tank's commander throws smoke to screen his crew getting out. Works with crews bail out. Off: no smoke."), TEXT("-TheaterLandBailSmoke"), true, TEXT("AD PASS 24 Nov 12:51Z; Mac (4+ screens) in the final pass"), false },
		{ TEXT("airsupport"), EKind::Launch, TEXT("Battle effects: aircraft over the field"), TEXT("Fighters and ground-attack aircraft of the battle's air war fly over the field. Off: an empty sky."), TEXT("-TheaterLandAirSupport"), true, TEXT("AD PASS 23 Nov 19:16Z; Mac in the final pass"), false },
		{ TEXT("airsound"), EKind::Launch, TEXT("Battle sound: the planes over the field"), TEXT(""), TEXT("-TheaterLandAirSound"), false, TEXT("pass 2 (sound 5qkrdl 6dd9526): the fighters on call over a ground battle heard (engines, pass-bys, dives, wing guns, the ground's MGs firing up, losses); works only beside airsupport; waits for Mac + Brian's ear (a land battle with air support with and without the word: the log says \"the fighters on call heard\")"), false },
		{ TEXT("chutes"), EKind::Launch, TEXT("Battle effects: pilots under parachutes"), TEXT("A pilot shot down over the field comes down under his canopy. Works with aircraft over the field. Off: none."), TEXT("-TheaterLandChutes"), true, TEXT("AD PASS 24 Nov 14:34Z; Mac (a still from above) in the final pass"), false },
		{ TEXT("gore"), EKind::Launch, TEXT("Battle effects: men thrown by blasts"), TEXT("Men near a shell burst or a tank's hit are thrown, and some are maimed. No blood. Off: men fall where they stand."), TEXT("-TheaterLandGore"), true, TEXT("AD PASS 23 Nov 18:34Z; Mac in the final pass"), false },
		{ TEXT("gunflash"), EKind::Launch, TEXT("Battle effects: each gun's own flash"), TEXT("Every kind of gun has its own muzzle flash and smoke. Off: one flash for all."), TEXT("-TheaterLandGunFlash"), true, TEXT("AD PASS; Mac in the final pass"), false },
		{ TEXT("craters"), EKind::Launch, TEXT("Battle effects: craters of every kind"), TEXT("Each shell hole has its own size, slant and scorch, by the gun and the ground. Off: one kind of hole."), TEXT("-TheaterLandCraterVariety"), true, TEXT("AD PASS; Mac in the final pass"), false },
		{ TEXT("filmfire"), EKind::Launch, TEXT("Battle effects: burning wrecks as on film"), TEXT("A burning vehicle burns as war film shows it: dark smoke, low flame, sparks. Off: the plainer fire."), TEXT("-TheaterLandFilmFire"), true, TEXT("AD PASS; Mac (8+ fires) in the final pass"), false },
		// ---- The ground battle's camera ----
		{ TEXT("focus"), EKind::Launch, TEXT("Battle camera: long-lens focus"), TEXT("Close shots that follow a man or a tank hold him sharp and soften what is behind, as a long lens does. Off: everything sharp."), TEXT("-TheaterLandFocusLive=1"), false, TEXT("OFF for Normandy's 45 (the AD's drop order, first in line): the Mac's B3 on 0531fa9b, fps at 20/40/60 s (worst second), ran 56/44/46 (34) as shipped and 56/46/49 (46) without focus, the only run at 45 or better at all three marks (without detailmen 55/46/44, without wind, cloud shadows and shafts 57/48/49). Its look passed the AD as no harm; back ON when it holds 45 in B3"), false },
		{ TEXT("whistle"), EKind::Launch, TEXT("Battle camera: the whistle start"), TEXT("An attack opens on its officer blowing his whistle as the first men step off. Off: it opens on the wide view."), TEXT("-TheaterLandWhistle"), true, TEXT("camera specials s1-s3 in the final pass"), false },
		{ TEXT("laststand"), EKind::Launch, TEXT("Battle camera: the last stand"), TEXT("A cut-off handful of men still firing get one held shot. Off: no such shot."), TEXT("-TheaterLandLastStand"), true, TEXT("camera specials s3 in the final pass"), false },
		{ TEXT("nickcard"), EKind::Launch, TEXT("Battle camera: the earned name's card"), TEXT(""), TEXT("-TheaterLandNickCard"), false, TEXT("nothing fills a campaign battle's earned names yet (camera-director/specials-r2/specials-campaign-names-on-sgfei1.diff)"), false },
		{ TEXT("spotter"), EKind::Launch, TEXT("Battle camera: spotter's rings"), TEXT(""), TEXT("-TheaterLandSpotter"), false, TEXT("mended (the camera thread zmn7zg, show-flags fault mended in 5d40c8f8, joined edf39bf6; its head 85979349 via ground f926f6a9): waits the Mac at 45 fps (Normandy B3, with and without the word, fps at 20/40/60 s) and the art and UI directors' stills; then ON"), false },
		{ TEXT("corner"), EKind::Launch, TEXT("Battle camera: film in a corner"), TEXT(""), TEXT("-TheaterLandCorner"), false, TEXT("mended (the camera thread zmn7zg, show-flags fault mended in 5d40c8f8, joined edf39bf6; its head 85979349 via ground f926f6a9): waits the Mac at 45 fps (Normandy B3, with and without the word, fps at 20/40/60 s) and the art and UI directors' stills; then ON"), false },
		{ TEXT("platoons"), EKind::Launch, TEXT("Battle looks: platoon-sized crowds"), TEXT(""), TEXT("-TheaterLandPlatoons"), false, TEXT("held for the Mac's frame rate (8-20 fps in Normandy until the crowd is drawn on the card)"), false },
		{ TEXT("bocage"), EKind::Launch, TEXT("Battle rules: bocage hedges"), TEXT(""), TEXT("-TheaterLandBocage"), false, TEXT("held while the tactics thread finishes it (ruling 242)"), false },
		{ TEXT("everylook"), EKind::Launch, TEXT("FIGHT IT YOURSELF everywhere"), TEXT(""), TEXT("-TheaterFightEveryLook"), false, TEXT("standing rule: FIGHT IT YOURSELF only on passed battlefields"), false },
		// ---- The ground's Battle rules card (each row's own switch is on the card) ----
		{ TEXT("mech"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("mech"), true, TEXT("Mac 45 fps + AD in the final pass (B7-B9)"), false },
		{ TEXT("spg"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("spg"), true, TEXT("Mac 45 fps + AD in the final pass"), false },
		{ TEXT("td"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("td"), true, TEXT("Mac 45 fps + AD in the final pass"), false },
		{ TEXT("cars"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("cars"), true, TEXT("Mac 45 fps + AD in the final pass"), false },
		{ TEXT("aa"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("aa"), true, TEXT("Mac 45 fps + AD in the final pass"), false },
		{ TEXT("light"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("light"), true, TEXT("models AD PASS 23 Nov; Mac 45 fps + AD in battle in the final pass"), false },
		{ TEXT("blast"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("blast"), true, TEXT("Mac off/on line + AD in the final pass"), false },
		{ TEXT("escort"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("escort"), true, TEXT("overrun passed the DD's measure 23 Nov; Mac off/on + AD in the final pass"), false },
		{ TEXT("worn"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("worn"), true, TEXT("look AD PASS 23 Nov; Mac 45 fps in the final pass"), false },
		{ TEXT("wet"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("wet"), true, TEXT("the AD's gate 25 Nov 14:02Z: NOT YET, small mend, stays ON: on snow every wheeled vehicle stands in a near-black patch twice its size (B4 shot 0, L 42 on snow L 158). Mend: no darker than L 100, feathered, 1.2 hull lengths at most"), false },
		{ TEXT("captured"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("captured"), true, TEXT("look AD PASS 23 Nov; Mac 45 fps in the final pass"), false },
		{ TEXT("wrecks"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("wrecks"), true, TEXT("AD PASS 24 Nov 21:01Z; Mac in the final pass"), false },
		{ TEXT("life"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("life"), false, TEXT("pass 2 (5wfo8w c25bad76, Brian 13:40Z: no squad all doing the same thing at once): each soldier his own part of his squad's drill, looks only; off is today's drill; Mac P11 Normandy same seed -TheaterLandNoSquadLife vs -TheaterLandRuleSquadLife, fps both ways + two 20 s clip pairs, then the AD"), false },
		{ TEXT("hatches"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("hatches"), false, TEXT("pass 2 (5wfo8w 0fc6ba25, Brian 15:11Z): each tank commander closes his hatch in his own time, green early, veterans late; looks only; off: a platoon shuts as one at 120 m; Mac P11b Prokhorovka same seed -TheaterLandNoHatches vs -TheaterLandRuleHatches, fps both ways + a 20 s clip pair on a platoon under fire, then the AD"), false },
		{ TEXT("exits"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("exits"), false, TEXT("pass 2 (5wfo8w 4ed05f8a, 76c4d51d; Brian 17:11Z, \"some soldiers freeze and then disappear\"): the drill half of that bug, ground's trial word leave is the 3D half and the two stack: routing men run on past the field's edge instead of halting on it, and the men of a block that has left the fight stay in the feed, marked lv, running or driving to their own edge until each is past it; looks only, a battle ends the same on or off (tests/land-exits 8 of 8); -TheaterLandRuleExits / -TheaterLandNoExits; Mac P36: Normandy custom battle, All fall back at about 60 s, one off/on pair with leave ON in both, 20 s of the men at the edge, fps both ways, then the AD; then ON. The same thread's seasoned, leaders, tankmind and tankmg rows are wired with nothing behind them yet: no ship row and no Mac pass until their builds land"), false },
		{ TEXT("pierce"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("pierce"), false, TEXT("pass 2 (5wfo8w 55645e1c, dab26f1d; Brian 15:58Z, \"cannon fire or bazookas should be the only think taking them out\"): only anti-tank weapons take a tank: a blow on a tank block is weighed by what the striker carries that can pierce armour, the rest falls on the men with her; a REAL rule, it changes results; DO NOT SHIP ON: the design director's paired measure (5,185 battles) passes 47 of 51 marks, the 4 failures all the shipping set with the tanks defending (attack wins 59.6% off, 48.8% on, bar 8 points); his card is with Brian (keep off, offer as a choice, or ship anyway); off identical (89 of 89 digests, tests/battle-land-pierce); joined with sniper teams (LAND.pierce.teams snp 0, design director 22:19Z) and ground's teams rule (split fire lands through tally); -TheaterLandRulePierce / -TheaterLandNoPierce; no Mac pass until Brian rules"), false },
		{ TEXT("teamwork"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("teamwork"), false, TEXT("pass 2 (pjgb8e 9a6ba447 + 2462d1da): \"Gun crews at work\" (the UI director's name 17:55Z), machine gun and mortar teams at work, each team's guns and crews as men with jobs, looks only; 63a3a2a7 adds three drawn drills (last-ditch final fire, ammunition runs with bearers, jams and misfires); Mac Normandy same seed -TheaterLandNoTeamwork vs -TheaterLandRuleTeamwork for fps, two 20 s clips (an MG team, a mortar team firing), then the AD"), false },
		{ TEXT("snipers"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("snipers"), false, TEXT("pass 2 (s0jerm ff412061 on 5wfo8w c25bad76; Brian 16:07Z \"yes\"): each army's foot gives its share of power to a few sniper pairs hidden in houses, woods and hedges, few kills, much nerve and tempo; NOT looks only, but the design director's full fairness gate passes on build A (pin cap 20 s, bite 0.6; rulings 16:30Z, 17:48Z, 18:55Z); off identical to c25bad76 on 60 land battles; needs Forest ambushes (hide) on, else no teams; the whole-save identity check (id2) running; the 3D pre-check CLEAR 19:38Z; -TheaterLandRuleSnipers / -TheaterLandNoSnipers; ON only once the 3D draws a hidden shot as hidden (the design director's guard 3): sound's reader of the shot's sn/hd is in (5qkrdl fd27106d via aed17ed4, LandPlay/LandSound), still owed the effects thread's no flash or tracer for a hidden shot and the soldiers' scoped rifle and binoculars (MenOut.sn); then a Mac battle with snipers on, fps both ways, and the AD's clip of a hidden shot"), false },
		{ TEXT("japan"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("japan"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): Japan's own Type 97 tank and 75 mm gun in campaign battles, looks only (13faf36a + mends); -TheaterLandRuleJapan; Mac stills, then the AD"), false },
		{ TEXT("island"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("island"), false, TEXT("pass 2 (ground uhhxrn f8974f4f merge): a campaign battle on an island drawn as that island (24ac6ac0); needs the Japan and Pacific thread's ticket.look/latLon; -TheaterLandRuleIsland; Mac still, then the AD"), false },
		{ TEXT("teams"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("teams"), false, TEXT("pass 2 (ground uhhxrn 77c69bb5; card label \"Teams with the infantry\" from 4252a1c7; the UI director's name 17:55Z \"Support teams in battle\"): every infantry force with its own machine gun and mortar teams in a campaign battle; NOT looks only (team blocks on the campaign's ticket), so it waits the design director's ruling, then the Mac and the AD; -TheaterLandRuleTeams / -TheaterLandNoTeams; since ground fee09458 (design director 21:54Z) it does nothing unless facing is on too (and, since ground 88c40891, stand), and with both on the campaign card prices the teams (teamfire.ts, its own key teamfire, never the brigades' teams flag; DD 22:11Z: one row, two readers; the campaign does not yet learn the row: ground writes that wiring)"), false },
		{ TEXT("facing"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("facing"), false, TEXT("pass 2 (ground uhhxrn fee09458, 40056789; the design director's ruling 21:54Z on the teams gate's trace; the UI director's name 22:14Z \"Units face the fire that hurts most\"): a block is held only by the enemy whose blows cost it most after its cover, and turns to meet one that costs it more; off, any blow on its front holds it (ruled a fault); NOT looks only, it moves every battle, so it has its own fairness gate (being fought) and stays off until that gate and the design director pass it, then the Mac; teams needs it; since ground 88c40891 (the design director 01:02Z) it does nothing unless stand is on too; the Mac clip P37 is ON HOLD (the AD wants it three ways on one seed: today, stand, stand with facing); -TheaterLandRuleFacing / -TheaterLandNoFacing"), false },
		{ TEXT("stand"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("stand"), false, TEXT("pass 2 (ground uhhxrn 88c40891, b151db06; the AD's number 00:50Z and the design director's ruling 01:02Z: the rocking mend on its own switch and gate; \"Units keep their stand\", ground's name until the UI director names it): a block on an attack order that has stood to fight its target stands while the target is within its hold and closes again only beyond it; off, it asks afresh every tick and rocks on the spot (ruled a fault); NOT looks only, it moves every battle, so its own fairness gate, then the Mac (P37 three ways) and the AD; facing needs it, teams needs both; -TheaterLandRuleStand / -TheaterLandNoStand"), false },
		{ TEXT("scars"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("scars"), false, TEXT("the AD's last word NOT YET (aged too far, mended, not judged again); an open drill fault (ground's)"), false },
		{ TEXT("ruts"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("mud"), false, TEXT("the AD's last word NOT YET; needs a field fought over in the mud to judge"), false },
		{ TEXT("bearers"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("bearers"), false, TEXT("standing rule: off (the get-up bug)"), false },
		{ TEXT("smoke"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("smoke"), false, TEXT("standing rule: off until the tactics mend"), false },
		{ TEXT("noseArt"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("noseArt"), true, TEXT("ON again with flyNoseArtSkin (air/planelooks, 11 Dec; Brian 11 Dec \"The B-17s didn't have nose art\"): the paintings are painted into a mesh on her own ink, no picture and no M_TallyMark. Was OFF after the Mac pass P48 (27 Nov): the log says the paintings are placed, but on the Mac every close still shows a grey chequered panel under the cheek windows, a picture that did not load (the AD, 03:30Z). Brian asked for it ON (26 Nov 21:04Z, 21:05Z); it goes ON again once a painting shows on the Mac. Air wave 1, 0byihx 805b71bc"), false },
		{ TEXT("b17Fine"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("b17Fine"), true, TEXT("ON: Brian 26 Nov 21:04Z \"why is the video showing the old b-17s again\", \"i want the new ones in the game\", 21:05Z \"make the new ones work\" (air 0byihx ccc39121, the finer B-17, AIR-SCENE item 60; the Mac's guard -TheaterAirB17FineNear stays 8; its timing runs 1 to 3 ride the B-17 top-up's test pass; -TheaterAirNoB17Fine turns it off for a run)"), false },
		{ TEXT("unitColours"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("unitColours"), false, TEXT("pass 2 (air 0byihx 30899121, earned colours): the Battle rules card's Earned colours row; waits the AD's read of the palette on the Mac"), false },
		{ TEXT("flyTroops"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyTroops"), false, TEXT("off: no raid on troops has a battle in the air until the air rules thread's side joins, so on it would show nothing"), false },
		{ TEXT("flyDefend"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyDefend"), false, TEXT("off: the month stop it needs is not built yet (the stand-in offer is -TheaterAirScrambleDemo)"), false },
		{ TEXT("flySteadyEye"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flySteadyEye"), true, TEXT("ON after the B-17 top-up's one Mac pass (P48) and the art director, the three air rows together; Play top-up (air 0byihx air-r2-camera 8b1ac8154 on 30899121; Brian 26 Nov 04:11Z, \"the bombing video camera is super choppy\"): the strategy camera over a raid goes with the aircraft it is on instead of jumping to its crowd's middle (Bremen at x1: 92.6 jumps over 20 px a real minute to 0.0), a scroll of the zoom eased; looks only; off = 30899121 to the byte (Tools/air_show/run.sh goldens); -TheaterAirSteadyEye / -TheaterAirNoSteadyEye; ON with flyBoxKeep together once the Mac (the air thread's watch sheet, joins/r2-air-camera-rows-NOTES.md) and the art director pass both"), false },
		{ TEXT("flyBoxKeep"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyBoxKeep"), true, TEXT("ON after the B-17 top-up's one Mac pass (P48) and the art director, the three air rows together; Play top-up (air 0byihx air-r2-camera 8b1ac8154 on 30899121; Brian 25 Nov 13:27Z, \"the bomber is shaking in the video too like the fighter\"): each bomber keeps her slot as her box loses others, only the gaps closed, eased on to her slot; looks only, the rules' counts untouched; off = 30899121 to the byte; -TheaterAirBoxKeep / -TheaterAirNoBoxKeep; ON with flySteadyEye together once the Mac and the art director pass both"), false },
		// ---- (The air rules helper's three rows, Brian's list of 11 December 2026: rules, not looks; each its own row in
		// Battle/LandLive.cpp, off there, ON here. Notes: /mnt/project-files/air-fix-1211/rules/NOTES.md.)
		{ TEXT("flyRealUnits"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyRealUnits"), true, TEXT("ON: Brian 11 Dec 2026, item 19, \"the fighter wings are too big with 100 fighters\" (air/rules): a campaign fighter group over 1.5 tactical groups comes up as its Gruppen/wings, named as its air force named them, each on its own field, flown as its squadrons (extra.squad, AirShow SlotOf); the same aircraft, the raid card holds (tests/air-rules-units); -TheaterAirRealUnits / -TheaterAirNoRealUnits; Mac: Bremen live raid, four Gruppen I./JG 1 to IV./JG 1 arrive one after another, Staffeln of about seven models echeloned"), false },
		{ TEXT("flyDayLuck"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyDayLuck"), true, TEXT("ON: Brian 11 Dec 2026, item 21, \"I don't want every outcome of every air battle to be exactly the same\" (air/rules): cloud over the target counts, controllers and the escort's rendezvous are drawn and told ('air:day' lines, after card); mean the card's; Bremen-like raid's bombers lost, 100 days: sd 4.2 off, 6.8 with the day, 5.7 with real units too; a raid already at the 60% loss cap loses 2-3 fewer bombers on average, the one tilt measured (tests/air-rules-day, NOTES); -TheaterAirDayLuck / -TheaterAirNoDayLuck; Mac: the dispatches read well, a late group holds on the ground and comes up late"), false },
		{ TEXT("flyAces"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyAces"), true, TEXT("ON: Brian 11 Dec 2026, item 22, aces and veteran crews (air/rules): aces from the group's record, named on the tag and painted on the lead aircraft (extra.ace), told as they score or fall; veteran crews' boxes shoot better and hold tighter (extra.vets); each side's whole the card's (tests/air-rules-aces); -TheaterAirAces / -TheaterAirNoAces; Mac: a raid with a seasoned group (needs a campaign with records), the tag and the kill marks"), false },
		{ TEXT("flyPropSpin"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyPropSpin"), true, TEXT("ON after the B-17 top-up's one Mac pass (P48) and the art director, the three air rows together; B-17 top-up (air 0byihx air-r2-props bb859f2b6 on ccc39121; Brian 26 Nov 04:00Z, \"the b-17 propellers didnt look like they were spinning\"): every aircraft's airscrews drawn turning at every distance, a haze far off (M_ScrewHaze, made by Tools/build_content.sh on the Mac), a smear close to; looks only; -TheaterAirPropSpin / -TheaterAirNoPropSpin; ON in the Mac's test build of this top-up with flySteadyEye and flyBoxKeep; ships ON only once that one Mac pass and the art director pass it"), false },
		// (Brian 11 Dec 2026, after a 3D bomber raid on his Play build e75e34e85; air/formation: the tight box ported and three rows of its own, all looks only)
		{ TEXT("flyTightBox"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyTightBox"), true, TEXT("ON: Brian 27 Nov 01:22:39Z \"why are all the bombers skattered like this? was this normal?\" and 11 Dec \"they should be stacked on top of each other and front and back ... rather than them being all side to side\": a day bomber box at the 8th Air Force's spacing, 50 ft wingtip to wingtip, each flight 75 ft over or under the next and a row behind (B-17 Pilot Training Manual; 303rd BG SOP); pilots/air-r2-tightbox-fix ported with mends (a straggler and the run hold, air/formation NOTES); looks only; needs flyBoxKeep; off = the box spread to the rules' width as before, to the byte; -TheaterAirTightBox / -TheaterAirNoTightBox"), false },
		{ TEXT("flyBoxClose"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyBoxClose"), true, TEXT("ON: Brian 11 Dec \"when bombers get shot down, the formation should tighten back up to remain that box coverage\": in the tight box a gap is filled from the rear, one at a time up her own lane, and the high flight's leader takes the lead's place (303rd BG SOP, Oct 1944); looks only; needs flyTightBox; off = gaps stay open, to the byte; -TheaterAirBoxClose / -TheaterAirNoBoxClose"), false },
		{ TEXT("flyStragFall"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyStragFall"), true, TEXT("ON: Brian 11 Dec \"if an engine goes out, they start slowing down and losing their spot in the formation, which makes it easier to be picked off\": one the battle keeps in her box with an engine out sags back and down in her place, feathered and smoking; one falling out of a tight box goes out to her side before she drops; fighters go for an engine-out bomber sooner; who falls out and who is lost stay the rules' (sim.ts straggle, nextDown); looks only; off = as before, to the byte; -TheaterAirStragFall / -TheaterAirNoStragFall"), false },
		{ TEXT("flyEscortOver"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyEscortOver"), true, TEXT("ON: Brian 11 Dec \"the fighters that were covering the bombers were way out ahead ... The fighters should be flying above the bombers\": escorts made at their stations over the box; a sweep (the rules' 1944 role, 7 km ahead) flies over and a little ahead of its box, weaving, and goes out to meet the enemy only as his fighters come near; the rules' roles untouched; looks only; off = as before, to the byte; -TheaterAirEscortOver / -TheaterAirNoEscortOver"), false },
		// (pass 2 of air-fix-1211, boxprops on air2/boxprops: Brian's Mac pictures of 11 December 2026, item 2; looks only)
		{ TEXT("flyBoxApart"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyBoxApart"), true, TEXT("ON: Brian 11 Dec 2026, item 2, \"two B-17s drawn inside each other\" on Bremen's bomb run: a falling bomber no faster than the height she has lost gives (v2 = v0^2 + 2gh) and eased out of the way of those still flying; stragglers kept 60 ft apart, never up; a bomber off her place (joining, moving up, a straggler, on her dive or torpedo run and away from it, going home) gives way 50 ft; a torpedo box turning for home goes round one way, its places given across it as its aircraft fly; the tight box's places untouched (B-17 Pilot Training Manual 1943, 50 ft clearance; 303rd BG SOP Oct 1944); gate 25 ft skin to skin, Tools/air_show/air_box_apart_test; looks only, the rules' losses untouched; off = as before, to the byte; -TheaterAirBoxApart / -TheaterAirNoBoxApart"), false },
		// (Brian 11 Dec 2026, of his Play build e75e34e85, items 9, 20 and 23: the bomb run, its countdown and the raids' pace;
		// branch air/bombs, AIR-SCENE.md items 83, 84 and 88, notes air-fix-1211/bombs/NOTES.md)
		{ TEXT("flyBombRun"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyBombRun"), true, TEXT("ON: Brian 11 Dec 2026, item 9 (\"When the bombers were over their target, I never saw them open the bomb bay doors or drop their bombs\"), his 27 Nov asks (\"the lead plane should always be the one to drop first\", \"then they close the bomb bay doors\"): the bomber at the head of the box drops first, the deputy in his place, the doors shut once the bay is clear; looks only, the rules' counts untouched; off = e75e34e85 to the byte (Tools/air_show/data/bomb-run-off-e75e34e85.txt); -TheaterAirBombRun / -TheaterAirNoBombRun; Mac: one day raid with flyBombEye on, the lead's doors and stick first"), false },
		{ TEXT("flyBombEye"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyBombEye"), true, TEXT("ON: Brian 11 Dec 2026, item 9 (\"it would be fun to be able to see the bombs hitting the ground as well too as they pass\"): once a battle the strategy camera goes to his first box's run (beside the lead as her doors open and her stick goes first), then holds where the bombs left and watches them fall and burst, then back; any click, drag or zoom gives the camera back; looks only; off = the strategy camera as it was; -TheaterAirBombEye / -TheaterAirNoBombEye; Mac: a Bremen or campaign day raid at x1, the clip of the run and the fall, fps through it"), false },
		{ TEXT("flyBombBreak"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyBombBreak"), true, TEXT("ON: Brian 11 Dec 2026, item 9 (the bursts were under a deck): a day level raid on land keeps the ships' hole in a deck over its target, so the bursts and their plumes are seen from bomber height; looks only; off = the sky as laid; -TheaterAirBombBreak / -TheaterAirNoBombBreak; Mac: a deck day (Epirus or Bremen at deck), the hole and its edges with the AD"), false },
		{ TEXT("flyRaidClock"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyRaidClock"), true, TEXT("ON: Brian 11 Dec 2026, item 20 (\"it should have a countdown how long until they're over their target and dropping their bombs\"): OVER THE TARGET IN 4:12, ON THE BOMB RUN: BOMBS AWAY IN 0:19, BOMBS AWAY, LEAVING THE TARGET AREA IN 1:05 under the clock, in the battle's own seconds at every pace; words only; off = no line; -TheaterAirRaidClock / -TheaterAirNoRaidClock; Mac: a still of the top bar on the run, the UI director's read"), false },
		{ TEXT("airRealPace"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("airRealPace"), true, TEXT("ON: Brian 11 Dec 2026, item 23 (\"make the current 1/2x speed the default 1x speed. the planes go to fast over the clouds and doesnt look realistic\"; 27 Nov 01:19:53Z the same): x1 runs what x1/2 ran, the other buttons scale from it, the run-up's x10 stays; the counted results the same at every pace (air_real_pace_test); -TheaterAirRealPace / -TheaterAirNoRealPace; Mac: every pace button, the engines' sound, a film step run and the timing eye at x1"), false },
		// (the fighter pilots, air-fix-1211 pilots on air/pilots: Brian 11 Dec 2026, items 16 to 18; release 2 ships ON, with a switch to turn each off)
		{ TEXT("flyHitRun"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyHitRun"), true, TEXT("ON (release 2 features ship on); Brian 11 Dec 2026, \"the fighters fly around aimlessly ... They seem to just go around in circles\": fighters at a bomber box fly hit-and-run passes from a perch out of its gunners' reach by the pass the battle names, a short burst, a break under or over, away and back round its flank; no circling on the box (the pass probe: full circles 0.17 to 0.03 a fighter-minute on Bremen); looks only, the rules' counts untouched; off = e75e34e85 to the byte (Tools/air_show/run.sh); -TheaterAirHitRun / -TheaterAirNoHitRun; the Mac's look and the art director to confirm (NOTES: air-fix-1211/pilots)"), false },
		{ TEXT("flyGoHome"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyGoHome"), true, TEXT("ON (release 2 features ship on); Brian 11 Dec 2026, \"When a fighter is out of ammo, or fuel they should leave the battle and go home\": a pair whose guns run dry by the battle's ammunition ledger flies home out of the fight together, out of sight, never circling it; looks only, the rules' counts untouched; off = e75e34e85 to the byte; -TheaterAirGoHome / -TheaterAirNoGoHome; the Mac's look to confirm"), false },
		{ TEXT("flyHomeWords"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyHomeWords"), true, TEXT("ON (release 2 features ship on); Brian 11 Dec 2026, \"there should be a notification that they're retreating back to refuel\": the dispatches say \"Part of II./JG 1 is out of ammunition and heading home to rearm and refuel\" (flyGoHome's pairs, a quarter of the group gone), and the battle's spent and bingo lines as \"is out of ammunition and heading home\", \"is short of fuel and turning for home\"; words only; off = the dispatches as before; -TheaterAirHomeWords / -TheaterAirNoHomeWords"), false },
		// (the battle in the air's shoot-downs, flak and guns: Brian 11 Dec 2026; looks only, each off = today to the byte)
		{ TEXT("flyFallLooks"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyFallLooks"), true, TEXT("ON; combatfx (air-fix-1211, branch air/combatfx); Brian 11 Dec 2026 after a raid of the 3D bombers, \"I don't want every air battle to be the same\": each fall's debris row drawn by the way down and look the rules decided, the explosion by its look and bigger with bombs aboard, a burning one blowing apart on the way down by its look too (the kit's ruled looks, never reached before); looks only; -TheaterAirFallLooks / -TheaterAirNoFallLooks; OFF with a note if the Mac or the art director fails it"), false },
		{ TEXT("flyFlakHits"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyFlakHits"), true, TEXT("ON; combatfx (air-fix-1211, branch air/combatfx); Brian 11 Dec 2026 after a raid of the 3D bombers, \"i never saw flak shoot down a plane or do any damage\": a loss the rules give to flak is drawn hit by its shell (a salvo about her, the hit burst off the part the rules name, splinters on her skin; one blown up hit square) and its dispatch says Flak:; looks and words only, the rules' counts untouched; -TheaterAirFlakHits / -TheaterAirNoFlakHits; the words to the UI director; OFF with a note if the Mac fails it"), false },
		{ TEXT("flyFlakLook"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyFlakLook"), true, TEXT("ON; combatfx (air-fix-1211, branch air/combatfx); Brian 11 Dec 2026 after a raid of the 3D bombers: light and medium flak burst as their own rows (pass 2's battle-fx-flak rows, 8e1ed40ea 1acb69d49 4d5deff70 2fa097147, ported as battle-fx-air-flak.json); looks only; -TheaterAirFlakLook / -TheaterAirNoFlakLook; OFF with a note if the Mac or the art director fails it"), false },
		{ TEXT("flyGunSmoke"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyGunSmoke"), true, TEXT("ON; combatfx (air-fix-1211, branch air/combatfx); Brian 11 Dec 2026 after a raid of the 3D bombers, \"the fire from the machine guns didn't look that real\": each air gun's smoke drawn as one thin grey line behind it within 400 m of the eye (battle-fx-air-guns.json, AirRow::SmokeSmear), every round of a heavy gun or cannon smoking there and every second of a rifle-calibre gun (about three times the puffs near the eye, the first thing shed when the kit's room fills), as before past 400 m; looks only; -TheaterAirGunSmoke / -TheaterAirNoGunSmoke; OFF with a note if the Mac or the art director fails it"), false },
		{ TEXT("flyGunCases"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyGunCases"), true, TEXT("ON; combatfx (air-fix-1211, branch air/combatfx); Brian 11 Dec 2026 after a raid of the 3D bombers, \"see the shell casings fall out of the machine guns on the fighters\": spent cases and links seen out to 90 m at 1.6 px, glinting; a bomber's hand-held guns throw none (battle-fx-air-cases.json, AirRowOf's <kind>/kept); looks only; -TheaterAirGunCases / -TheaterAirNoGunCases; OFF with a note if the Mac fails it"), false },
		// (pass 2 of item 27, the guns' fire: air-fix-1211 p2-gunfire, branch air2/gunfire; looks only, off = today to the byte)
		{ TEXT("flyTracerLook"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyTracerLook"), true, TEXT("ON; gunfire (air-fix-1211 pass 2, branch air2/gunfire); Brian 11 Dec 2026, \"the fire from the machine guns didn't look that real also\" (his Bremen still: fat soft salmon dashes; his Pearl Harbor still: two solid beams across the screen): each tracer a 1/60 s streak (about 15 m for a .50, was 30 m) 5.4 px wide round a 2.8 px hot core (was 9.6 and 3.2), a ship's light AA its own dots without the hose line that joined them into beams, US and British ships' tracers red-orange, a gun past 1.5 km firing small flying sparks instead of a standing dash every 0.2 s (battle-fx-air-tracers.json, Battle::FarGunSpark, at most 300 alight); one in five a tracer, the nations' colours and the width cap as before; looks only; -TheaterAirTracerLook / -TheaterAirNoTracerLook; OFF with a note if the Mac or the art director fails it"), false },
		// (Brian's raid of 10 December 2026 on his Play build, items 5 to 8 and 11: air/planelooks, 11 Dec; each its own row)
		{ TEXT("flyPropBlur"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyPropBlur"), true, TEXT("ON: Brian 11 Dec (his raid of 10 Dec), \"the propellers wouldn't spin\", four solid black discs: the far airscrews a faint grey disc, never the modeller's blur disc drawn solid (pass 2 air-r2-farblur 7f4fe46b8 + 516bd5018, blade marks 273a46d2, onto Play by air/planelooks); with flyPropSpin switched off on his card this still strips the far shapes; -TheaterAirNoPropBlur"), false },
		{ TEXT("flyPropSoft"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyPropSoft"), true, TEXT("ON: Brian 11 Dec, \"instead just round circles\": close to a see-through grey blur with faint blade arcs (never above 0.45 cover), no solid blur disc anywhere even where M_ScrewHaze or the screws are missing (air/planelooks); -TheaterAirNoPropSoft"), false },
		{ TEXT("flyNoseArtSkin"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyNoseArtSkin"), true, TEXT("ON with noseArt: Brian 11 Dec, \"The B-17s didn't have nose art\": each painting a vertex-coloured mesh on the bomber's own ink, no M_TallyMark and no runtime texture (the P48 chequer); air/planelooks; -TheaterAirNoNoseArtSkin"), false },
		{ TEXT("flyHitSkin"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyHitSkin"), true, TEXT("ON: Brian 11 Dec, \"None of the planes also showed bullet holes or damage when they got hit\": holes, torn metal and soot as mesh on her own ink (no M_HitMark), far shapes too, struck aircraft within 400 m held off the copies (16 at most); air/planelooks; -TheaterAirNoHitSkin"), false },
		{ TEXT("flyMarkFit"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyMarkFit"), true, TEXT("ON: Brian 11 Dec, \"the round logo on the british plane was bigger than the wing\": marks draped on the skin's curve (AirLooks::Drape); air/planelooks; -TheaterAirNoMarkFit"), false },
		{ TEXT("flyOilFilm"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyOilFilm"), true, TEXT("ON: Brian 11 Dec, damage when they got hit: fuel, oil and glycol spray from a hole (pass 2 d571f375d + 1a5636eac onto Play by air/planelooks); -TheaterAirNoOilFilm"), false },
		{ TEXT("flyVapour"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyVapour"), true, TEXT("ON: Brian 11 Dec, \"I also want the bombers at high altitude to have white vapor trails\" (pass 2 2764067ca + fe0997e89 + b0693b65b onto Play by air/planelooks, with a 150 m hold under the trail height); -TheaterAirNoVapour"), false },
		// (the camera helper, 11 December 2026, branch air/camera: Brian's items 13, 14, 15 and 25; five looks-only rows of
		// the Battle rules card, Battle/AirBattleCamera.cpp, each off = the scene before it to the byte, Tools/air_show/run.sh)
		{ TEXT("flyPaceEase"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyPaceEase"), true, TEXT("ON (air/camera, Brian 11 Dec item 14 \"The planes were skipping around\"): the clock eases between x10 and his pace over about a second instead of a twentyfold step in one frame as the formations meet and as the fight winds down (AirDesk::PaceEase; the smooth probe on the game's clock: the strategy camera's bombers 23.8 px off their place at most to 6.1 at 60 fps, 23.6 to 5.3 on the Mac's pacer); looks only; -TheaterAirPaceEase / -TheaterAirNoPaceEase; Mac: a live raid at the meeting, watch the bombers as the clock drops from x10"), false },
		{ TEXT("flyNoStall"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyNoStall"), true, TEXT("ON (air/camera, Brian 11 Dec item 14): a fighter whose target went down mid-pass no longer stands still in the air for a frame before it breaks (AirShow::Show::SetNoStall; Bremen's Fw 190 1.47 m off its eased place to 0.05, Oahu's P-40 1.22 to 0.05, Midway's Zero 1.28 to 0.05); looks only, the rules' counts untouched; -TheaterAirStallMend / -TheaterAirNoStallMend"), false },
		{ TEXT("flyFollowKeep"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyFollowKeep"), true, TEXT("ON (air/camera, Brian 11 Dec item 13 \"when I was trying to watch one squadron, it would jump to another one randomly\"): the squadron clicked, his or the enemy's, stays followed in both views until he clicks another or presses Esc, or it has none left up (then the nearest of its side and kind, said); a click takes a squadron only on its tag as drawn; looks only; -TheaterAirFollowKeep / -TheaterAirNoFollowKeep; Mac: follow a squadron through a fight, click the sky, watch it lose aircraft"), false },
		{ TEXT("flyClimbShot"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyClimbShot"), true, TEXT("ON (air/camera, Brian 11 Dec item 15 \"no fighters are ever shown\"): where the defence has fighters up and none are seen yet, the opening's third shot shows a squadron of them climbing toward the raid in their formation, staged, never counted; none up, no shot (Bremen, Oahu); looks only; -TheaterAirClimbShot / -TheaterAirNoClimbShot; Mac: a campaign raid on an RAF field (the Hampshire board), the opening's third shot"), false },
		{ TEXT("flyLockOn"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyLockOn"), true, TEXT("ON (air/camera, Brian 11 Dec item 25 \"if you click on a plane it locks on to it ... with a 360 view. if you click off it then you can move around again\"): click an aircraft, the camera flies with it on Battle/FreeEye's boom, drag round it, wheel to zoom, its label under it; shot down it stays 4 s on the fall then lets go; the sky or Esc lets go; looks only; -TheaterAirLockOn / -TheaterAirNoLockOn; Mac: lock on a bomber and a fighter, turn full round, zoom in to the clearance and out, follow one shot down"), false },
		// (release 2 pass 2 item 3, 15 December 2026, branch air2/props: Brian's "close airscrews look frozen"; looks only,
		// off = the scene before it to the byte, Tools/air_show/air_prop_film_test.cpp)
		{ TEXT("flyPropFilm"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyPropFilm"), true, TEXT("ON (air2/props, pass 2 item 3, Brian's bremen-b17-10-dead-engine still: the only blades seen were the stopped engine's, sharp and black, the running ones' soft discs lost on the bright overcast): close to, each airscrew a see-through veil as dark as its blades cover the ring through film's contrast (never over 0.36; never under sRGB 165 on the overcast), three soft sweeps turning in it, its tips' paint a ring, no edge; a feathered engine's still blades with their yellow tips; far copies untouched; looks only; -TheaterAirPropFilm / -TheaterAirNoPropFilm; Mac: the dead-engine shot, a meeting over the overcast, a bomb run over blue sky"), false },
		// (pass 3, 15 December 2026, branch air3/propcloud: the Mac's stills, the film veil lost over a bright cloud deck;
		// looks only, off = the scene before it to the byte, Tools/air_show/air_prop_cloud_test.cpp)
		{ TEXT("flyPropOverCloud"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyPropOverCloud"), true, TEXT("ON (air3/propcloud, pass 3: on the Mac over a white cloud deck the film veil was not seen at 1.0 or 1.4, the deck on the tone curve's shoulder): the near film disc and the far faint disc take a larger share of the light behind them in the blades' own grey (eased, never over 0.55), sweeps and tips' ring kept; looks only; -TheaterAirPropOverCloud / -TheaterAirNoPropOverCloud, -TheaterAirPropCloud=gain,most,floor,tipgain to tune; Mac: the dead-engine shot over the deck, the bomb run over blue sky, Midway over the sea"), false },
		// (release 2, 15 December 2026: Brian, "use blender of whatever you need to help improving the graphics to make it
		// look even more realistic"; looks only, each off = the scene before it to the byte)
		{ TEXT("flyPlaneShade"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyPlaneShade"), true, TEXT("ON: Brian 15 Dec 2026, more realistic graphics with Blender: the shadow in each aircraft's corners (wing roots, nacelle joins, cockpit, under the tail) baked into its file by Tools/plane_shade.py and laid on its paint; no cost a frame (colours only); -TheaterAirNoPlaneShade; to be judged on the Mac's stills"), false },
		{ TEXT("flyPlaneWorn"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyPlaneWorn"), true, TEXT("ON: Brian 15 Dec 2026, more realistic graphics: the aircraft on their own meshes in M_MapSurface's worn paint (patches about a tenth darker and paler, bare-metal specks where the file says worn), the far copies plain; -TheaterAirNoPlaneWorn, -TheaterAirPlaneWornLook=wear,blot,chipat to tune; to be judged on the Mac's stills"), false },
		// (release 2 pass 3, 15 December 2026, branch air3/planes, AIR-SCENE.md item 100: the modeller's finer He 111, Stuka,
		// Sturmovik and plain bomber; looks only, off = the scene before it to the byte, Tools/air_show/air_planes_fine_test.cpp)
		{ TEXT("flyPlanesFine"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyPlanesFine"), true, TEXT("ON (air3/planes, pass 3, Brian 15 Dec 2026 more realistic graphics): the He 111, Stuka, Sturmovik and the plain twin-engined bomber (every nation's stand-in) drawn from the modeller's finer files (He111Fine, StukaFine, SturmovikFine, BomberFine.json, mended by Tools/planes_fine.py: the Stuka's day coat and wing crosses, the Sturmovik's far rockets), in the air battles and the land battle's strikes; at most 8 of their close-up shapes a battle (-TheaterAirPlanesFineNear=N); looks only; -TheaterAirPlanesFine / -TheaterAirNoPlanesFine; Mac: an He 111 raid close to and in formation, a 1939 Soviet raid's stand-ins, a land battle's Stuka strike; to be judged on the Mac's stills"), false },
		// (release 2 pass 3, 15 December 2026, branch air3/metal: AIR-SCENE.md items 101 and 102; looks only, each off = the
		// scene before it to the byte; M_AirPaint needed on the Mac: TC_REBUILD=M_AirPaint Tools/build_content.sh)
		{ TEXT("flyB17Sheen"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyB17Sheen"), true, TEXT("ON (pass 2's design ported to today's worn and shaded paint): the finer B-17's own finish a point on M_AirPaint, satin wing tops, glinting glass, metal on fittings only, glare guard at a low sun; with the Finer B-17; -TheaterAirNoB17Sheen, -TheaterAirB17SheenInk=gain,floor,spec,metal,glare,graze,metalfrom; Mac: sunlit and shaded sides over the deck, a 60 m still, an orbit through the sun's mirror"), false },
		{ TEXT("flyMustangMetal"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyMustangMetal"), true, TEXT("ON (Brian 27 Nov: 'it should be shiny silver'): the Mustang from MustangBare.json, bare aluminium mirroring sky and deck, black bands satin; every month with one look, else from her April 1944 natural metal scheme; -TheaterAirNoMustangMetal, -TheaterAirMustangMetalInk=...; Mac: an escort beside the B-17s, a Mustang at 300 m"), false },
		{ TEXT("flySkyFill"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flySkyFill"), true, TEXT("ON (Brian's Mac pictures of 15 Dec: shaded sides 22 to 28 of 255): every aircraft ink on M_AirPaint with the light of the sky above and the deck, sea or ground below, the UnderLight's light moved into it (bellies as passed, sides lit); no new light, a few shader sums; -TheaterAirNoSkyFill, -TheaterAirSkyFill=strength,sky,below,sunhold,mirror; Mac: the same stills as pictures 1 to 3"), false },
		// (release 2, pass 3 of 15 December 2026, branch air3/shipflak: Brian, "when the torpedo or dive bombers are going after
		// a ship have tons of anti aircraft gun flak like real like"; looks only, off = the scene before it to the byte)
		{ TEXT("flyShipFlak"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyShipFlak"), true, TEXT("ON: Brian 15 Dec 2026, a wall of anti-aircraft fire while dive and torpedo bombers are on their runs at ships: the heavy rounds shown are what the bearing batteries fire (5-inch/38 about 15 a minute a barrel, half the barrels bearing, crews as manned), at most 12 a second and 240 bursts hanging (25 s each), the ships most attacked and nearest first and the rest thinned evenly; far bursts cheaper (battle-fx-air-shipflak.json heavy_far); light streams up to 96, several ships' meeting on each attacker; the splash wall ahead of torpedo planes a 5-inch column, at most 40 standing; spent rounds pocking the sea, 4 a second; far ships' tracers 1.8 px and red (US and British); looks only, the ships' own dice; -TheaterAirShipFlak / -TheaterAirNoShipFlak; Mac: Oahu as the dive bombers come down, Midway as the Dauntlesses dive, frame times against the off run"), false },
		// (release 2, 15 December 2026, branch radio/director: the crew radio; sound only, off = the battle before it to the
		// byte (no director built, nothing read or loaded), Tools/air_show/air_radio_test.cpp)
		{ TEXT("flyCrewRadio"), EKind::LandRule, TEXT(""), TEXT(""), TEXT("flyCrewRadio"), true, TEXT("ON (radio/director, Brian 15 Dec: hear the intercom and radio of the plane you are close to): the crew of the aircraft clicked, ridden or nearest within 150 m speaks one man at a time from Tools/crew_radio's recorded lines (Battle/AirRadio's director: fighters by the clock and height, the bomb run's calls, hits, losses and chutes counted, a fighter flight's calls), full within 60 m, nothing past 250 m (mix.json air.radio); sound only; -TheaterAirCrewRadio / -TheaterAirNoCrewRadio; Mac: needs Sounds/Radio rendered and Tools/build_sounds.py run, then Brian's ear on the Bremen bomb run, a B-17 lost with her chutes, a Mustang fight"), false },
		// ---- The campaign map ----
		{ TEXT("monthcard"), EKind::Launch, TEXT("Map: the month card"), TEXT("The month is shown on a leather and brass card with your flag across its head, in place of the desk calendar. Off: the calendar."), TEXT("-TheaterMonthCard"), true, TEXT("mock-up AD PASS 24 Nov 18:56Z; Mac stills in the final pass"), true },
		{ TEXT("towncard"), EKind::Launch, TEXT("Map: the town card"), TEXT("A province's panel opens on its town's street, with its figures as a card. Off: the plain panel."), TEXT("-TheaterTownCard"), true, TEXT("design AD PASS 24 Nov 17:53Z; Mac stills in the final pass"), true },
		{ TEXT("unitboard"), EKind::Launch, TEXT("Map: unit cards"), TEXT("A town's TROOPS tab opens a board of cards at the foot of the screen: what stands and forms there, and a card for each kind of corps you can raise. An army's divisions are cards in rows under their corps. Off: the ORDER list and the single row of tiles."), TEXT("-TheaterUnitBoard"), true, TEXT("Brian 8 Dec 2026 22:04Z, of the mockups: \"Build it as drawn\" (thread: make unit building easier); Mac stills in that thread; OFF with a note if the Mac fails it"), true },
		{ TEXT("boards"), EKind::Variable, TEXT("Map: troops, build and money boards"), TEXT("TROOPS, BUILD and MONEY on the top bar. A town's BUILD tab opens a board of its buildings and works, each with what it earns a month and the month your savings reach its price; the ledger becomes the MONEY board, with the quickest ways to earn more. Off: ARSENAL, LEDGER and the BUILD list."), TEXT("tc.UI.Boards"), true, TEXT("Brian 8 Dec 2026 22:23Z, of the mockups: \"Build the three boards\" (thread: simplify money and building menus); Mac stills in that thread; OFF with a note if the Mac fails it"), false },
		{ TEXT("seawaits"), EKind::Launch, TEXT("Map: the month at sea waits for you"), TEXT("In a month that opens with the enemy's moves near you, the month's scene at sea waits behind THE MONTH AT SEA, WATCH. Off: it plays straight after the moves."), TEXT("-TheaterSeaWaits"), false, TEXT("pass 2 (UI director 22e207df, Brian's card 25 Nov 15:12Z: the sea scene waits behind a button after the moves near you; also tc.UI.SeaWaits); off is today's scene exactly; pre-check PASS 15:35Z; Mac P17 stills, then the AD and the UI director"), true },
		{ TEXT("far"), EKind::Option, TEXT("Map: the whole world"), TEXT(""), TEXT("wholeworld"), false, TEXT("OFF (the front door's mends, 15 Dec 2026): the one switch for which map a player who has chosen nothing gets (FCampaignMapData's WholeWorldByDefault asks Ships(Option, wholeworld)); ON, a first start and every start with nothing kept in Saved/Campaign/chart.json lays the whole world, with Asia, the Pacific and Japan; the player's own OPTIONS row \"The map: the whole world\" wins either way, and -TheaterR2Off or -TheaterR2Without=far hold it back; no launch words and no row of its own; waits the Mac's look at the whole world and the speed pass on it (a month's end and the map's frame rate); 1125r a4f8ca42: true reach (88342311) comes on with the whole world (a besieged port fed only by ships that truly reach it)"), true },
		{ TEXT("monthaside"), EKind::Variable, TEXT("Map: the table moves while the world plays its month"), TEXT("When you end a month, the other countries play theirs while the table goes on moving, instead of holding still until they are done. Off: it holds still. The same month either way."), TEXT("tc.Speed.MonthAside"), true, TEXT("map-speed lane; Mac month ends in the final pass"), false },
		{ TEXT("wakes"), EKind::Option, TEXT(""), TEXT(""), TEXT("wakes"), true, TEXT("Mac look + AD in the final pass (OPTIONS row Fading wakes)"), false },
		{ TEXT("agentflags"), EKind::Variable, TEXT("Map: a country flag over each spy"), TEXT("Every spy on the map carries a small flag of the country he works for over his hat, or over his sign from high up: yours in a brass frame, an enemy spy your hunters uncovered in his country's colour. Click the flag to pick your spy up, as you would the figure. Off: no flags."), TEXT("tc.Map.AgentFlags"), true, TEXT("Brian 8 Dec 2026 22:36Z: \"i want a country icon over a spy so you can see them better and know which country they are from\" (thread: show spies' country flags); Mac stills in that thread; OFF with a note if the Mac fails it"), false },
		// (Brian 9 Dec 2026 17:59Z, of three spy ideas: "yes to these". spycraft.ts; each its own Options row, any month of a grand campaign.)
		{ TEXT("spydrop"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("spydroprule"), true, TEXT("Brian 9 Dec 2026 17:59Z yes to Night drop (\"parachute a spy in by plane. He arrives the same month instead of a month later, but he's more likely to be caught\"). spycraft.ts dropAgent: foreign ground within the bombers' reach of an own airfield, 300 at the interface's scale, +15% caught in the first month; GO BY chips on the agent card. ON with its Options row spydroprule; OFF with a note if the Mac fails it"), false },
		{ TEXT("spycover"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("spycoverrule"), true, TEXT("Brian 9 Dec 2026 17:59Z yes to Cover stories (\"A diplomat is safe, a journalist moves freely, and a businessman can read the enemy's books\"). spycraft.ts: diplomat x0.5 at peace and expelled rather than lost, watch and books only; journalist at work the same month in a country at peace, x1.25; businessman reads the books in any town with industry, x1.25 at war. COVER chips on the agent card. ON with its Options row spycoverrule; OFF with a note if the Mac fails it"), false },
		{ TEXT("spyradio"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("spyradiorule"), true, TEXT("Brian 9 Dec 2026 17:59Z yes to Radio hunters (\"a spy reports often ... or rarely, which is safer. The enemy can build radio-detection vans\"). spycraft.ts: rarely x0.6 and last month's news; vans x1.6 often / x1.25 rarely in their country, hunters at home x1.5; a computer country at war builds its vans once it meets his agents. REPORTS chips on the agent card, vans in the secret service. ON with its Options row spyradiorule; OFF with a note if the Mac fails it"), false },
		// (Brian 9 Dec 2026 20:49Z "yes to add", confirmed 23:02Z, of three more spy ideas. spyops.ts; each its own Options row, any month of a grand campaign.)
		{ TEXT("dummyarmies"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("dummyrule"), true, TEXT("Brian 9 Dec 2026 yes to Dummy armies (\"rubber tanks and fake radio chatter make one province look like a big army is gathering there, so enemy spies and the computer send defenders the wrong way\"). spyops.ts: on his front ground, 600 at the interface's scale, 3 months, 3 corps of his typical strength in the enemy staffs' danger (ai.ts defend), seen through 12% a month or 50% under an enemy watcher; two at a time. Secret service page. ON with its Options row dummyrule; OFF with a note if the Mac fails it"), false },
		{ TEXT("armresistance"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("armsrule"), true, TEXT("Brian 9 Dec 2026 yes to Arm the resistance (\"a spy in occupied ground can get rifles dropped to the partisans, so they ambush more enemy supply columns. Each drop raises the spy's risk of being caught\"). spyops.ts: 400, bomber reach, 6 months, partisans +0.3 there and +0.12 beside it on the occupier's roads (columns.ts), agent +8% caught that month and next. Secret service page. ON with its Options row armsrule; OFF with a note if the Mac fails it"), false },
		{ TEXT("prisonerswaps"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("swaprule"), true, TEXT("Brian 9 Dec 2026 yes to Prisoner swaps (\"when one of your spies is caught, you can trade back an enemy spy you caught, and yours comes home with all their experience\"). spyops.ts: caught = held, arrested = held; one for one by country; at war 8% a month shot, at peace home after 12 months, freed when the holder falls or turns ally. Secret service page. ON with its Options row swaprule; OFF with a note if the Mac fails it"), false },
		// (Brian 9 Dec 2026 23:04Z: a spy report where some sightings are real and some fake; 10 Dec 13:00Z picked ghosts on the map and in the odds.)
		{ TEXT("falsereports"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("liesrule"), true, TEXT("Brian 9 Dec 2026 23:04Z (\"Some of it is real and some is fake. Depending on your spy's skills as well as the counter spy's putting fake info out there\"); 10 Dec 13:00Z card: ghosts on the map and in the odds. spyreport.ts: a country at war plants false armies on his agents (its counter-intelligence v the agent's rank); the INTELLIGENCE REPORT grades each sighting SURE/LIKELY/POSSIBLE/DOUBTFUL by source only; unchecked plants stand as pale REPORTED ghosts beside real enemy troops and count in his attack odds until an air photograph, a second agent or a battle checks them; a fooled agent is trusted less for 3 months. ON with its Options row liesrule; OFF with a note if the Mac fails it"), false },
		// (Brian 11 Dec 2026 04:55Z, of the picture of a German army looked at beside Berlin's card: "very overwhelming and cluttered"; the sketch sent after it.)
		{ TEXT("calmlook"), EKind::Variable, TEXT("Map: a calm look at enemy armies"), TEXT("Click another country's army on ground not yours and the province's card folds to a small tab at the foot of the screen; a click on the tab opens it. Every corps your agents only reported is one card with who reported it and how sure, and one line says what is seen and what more is reported. Off: the card stays open, each reported corps has its own card, and the figures count them."), TEXT("tc.UI.CalmLook"), true, TEXT("Brian 11 Dec 2026 04:55Z of the look tray (\"the user interface in #2 picture is very overwhelming and cluttered\"); sketch sent the same hour: town card folds to a tab, one card for all reported corps, one short count line. ON with its Options row; OFF with a note if the Mac fails it"), false },
		// (Brian 16 Dec 2026, on his MacBook Air's trackpad: "not easy to move around the map".)
		{ TEXT("trackpad"), EKind::Variable, TEXT("Map: moves with your fingers"), TEXT("On a trackpad two fingers sliding drag the map under them, a pinch zooms where the pointer is, a twist turns the view, and Option with the slide tilts and turns it (OPTIONS can make the slide zoom instead). A mouse's wheel zooms where the pointer is, and a double click on open ground glides the view there. Off: a two-finger slide zooms in steps, the wheel zooms on the screen's middle, and a double click centres the province."), TEXT("tc.Map.Trackpad"), true, TEXT("Brian 16 Dec 2026 (\"not easy to move around the map\", playing on a MacBook Air's trackpad): the slide pans the table as the left button's drag does (no longer a wheel notch at each of its steps), pinch and twist as in the land battle, the wheel and the pinch held on the table under the pointer, a double click on open ground glides there; a Slate input pre-processor, panels with lists keep their wheel. ON with its Options row; OFF with a note if the Mac fails it (Tools/map_feel/trackpad.steps.txt)"), false },
		// (Brian 16 Dec 2026: "i want the overall campaign game play to be world class and easy, intuitive, and fun. right now its very choppy, clunky, and hard to navigate".)
		{ TEXT("smoothmonth"), EKind::Variable, TEXT("Map: a smooth end to the month"), TEXT("Press Enter and evening falls while the world moves, the eye glides calmly to at most three moves near you in about eight seconds, and the month opens with one plate: the date, READY FOR ORDERS and your new units; armies without orders are a reminder on END THE MONTH (Enter again ends the month) and the month at sea waits behind its button. Off: the hurried tour of every move near you, a question card for armies without orders, the month's line and then the READY plate, and the sea film starting by itself."), TEXT("tc.UI.SmoothMonth"), true, TEXT("Brian 16 Dec 2026 (\"right now its very choppy, clunky, and hard to navigate\"; the campaign audit's month flow, 6 to 8 beats in up to 45 s): dusk at the press, the tour near him at most 3 calm stops in about 8 s (TOUR THE MAP keeps the whole month), the sea scene always behind THE MONTH AT SEA, the idle-armies question a nudge on the pill, one READY plate with the date; ON with its Options row; OFF with a note if the Mac's pictures (Tools/map_feel/month.steps.txt, NOTES-month.md) or the UI director fail it"), false },
		// ---- (release 2, tc.Map.TownStanding; Brian, 16 December 2026: "its hard to see the size or value of a city")
		{ TEXT("townstanding"), EKind::Variable, TEXT("Map: each town's standing"), TEXT("Every town's name carries a small metal tag with one number from 1 to 9 for what the town is worth: what it pays a month and its victory points, with a notch along the tag's foot for each factory and the metal for its size, from iron for a village to gilt for the capital. From high up the towns of 5 and more keep their tags where their names are hidden, and the pointer's tip says the standing and what it comes from. Off: each town shows its name alone."), TEXT("tc.Map.TownStanding"), true, TEXT("Brian 16 Dec 2026 (\"also its hard to see the size or value of a city, should we do a number which represents size\"; yes to a 1 to 9 worth tag with notches for its factories; the campaign audit's section 6): a stamped tag at each plate's left end, the numeral from worth and victory points against fixed steps (Campaign/TownStanding.h, no rules change), bare tags of 5 and more from far off (at most 40), the tip's line; ON with its Options row; OFF with a note if the Mac's pictures (Tools/map_feel/standing.steps.txt, NOTES-standing.md) or the UI director fail it"), false },
		// ---- (end release 2)
		// (Brian 16 Dec 2026, of his MacBook Air's 1441 by 878 window: "not easy to move around the map and the UI bars are big and hard to see the map some times".)
		{ TEXT("onepanel"), EKind::Variable, TEXT("Map: one panel at a time"), TEXT("Open a town's TROOPS or BUILD board and the town's card folds to a small tab at the foot of the screen; the board sits low and wide along the bottom, its shelves scrolling, and the map slides so the town stands clear above it. A click on the tab opens the card again, and SHOW TROOPS or SHOW BUILD on a board's head puts the other board in its place. The MONEY board sits low along the bottom too, and a click on the map above it puts it away. Open the chief of staff's tips and the province's card folds to its tab while they stand. Off: the card and the board stand side by side, and MONEY in the middle of the screen."), TEXT("tc.UI.OnePanel"), true, TEXT("screen pieces (hud/work on f46c4c029): one panel at a time, the calm look's tab for the town's card, the boards low and wide, the eye framing the town clear above them; ON with its Options row; OFF with a note if the Mac's pictures (Tools/map_feel/screen.steps.txt) fail it"), false },
		// (Brian 16 Dec 2026, of the army tray's grey figures on black: "make the units look more like how they do in the game during a battle".)
		{ TEXT("battleportraits"), EKind::Variable, TEXT("Map: soldiers on cards as in battle"), TEXT("The pictures of foot soldiers on an army's cards, beside them and on the TROOPS board are the battle's own men: their army's body, uniform, helmet and rifle, standing on a patch of meadow under a pale sky. Off: the small painted figure on black."), TEXT("tc.UI.BattlePortraits"), true, TEXT("Brian 16 Dec 2026 (\"make the units look more like how they do in the game during a battle\", his picture of the army tray): the studio stands the land battle's own man (Battle/LandMen's crowd and the soldier files: Soldier, Rider and Pioneer cards), read aside and put in as it comes; ON with its Options row; OFF with a note if the Mac's pictures (Tools/map_feel/portraits.steps.txt) or the AD fail it"), false },
		// (Brian 16 Dec 2026: "i still dont find an easy place to build units? also how do you build tanks and planes?", and "can cities with factories start building multiple factories so 2+ units can be made at a time?")
		{ TEXT("cardwhy"), EKind::Variable, TEXT("Map: locked cards say why"), TEXT("A card you cannot order yet says what is missing in one plain line, with a button that takes you to the fix (the town that can raise it, a factory works to build, research), and a card you can order has \u00D71 \u00D72 \u00D73, to order two or three at once that form side by side. Off: the reason is in the card's tip, and one is ordered at a time."), TEXT("tc.UI.CardWhy"), true, TEXT("Brian 16 Dec 2026 (\"i still dont find an easy place to build units? also how do you build tanks and planes?\"; \"2+ units can be made at a time?\"): locked TROOPS board and arsenal cards say why on their face from the view and data/campaign/arsenal.json (no rules change), a GO button to the fix (RAISE IT IN, BUILD A FACTORY WORKS IN, OPEN RESEARCH, BUY ABROAD), x1 x2 x3 through the existing orders; ON with its Options row; OFF with a note if the Mac's pictures (Tools/map_feel/cards.steps.txt) fail it"), false },
		// (Brian 16 Dec 2026: "i still dont find an easy place to build units? also how do you build tanks and planes?"; shown one BUILD door for troops, planes, ships and buildings, "yes to all".)
		{ TEXT("builddoor"), EKind::Variable, TEXT("Map: one BUILD door"), TEXT("One BUILD door on the top bar, and the key 1, open one board for everything you can build: buildings in every town, and every corps, wing and ship, each saying where it forms. The arsenal is a link on its head. Off: TROOPS for corps, planes and ships, and BUILD for the capital's buildings."), TEXT("tc.UI.BuildDoor"), true, TEXT("Brian 16 Dec 2026 (\"i still dont find an easy place to build units? also how do you build tanks and planes?\"; the plan's one BUILD door in place of TROOPS and BUILD, \"yes to all\"): THE HOME FRONT board (tc.UI.HomeFront, built, never seen on the Mac) behind one BUILD door, the arsenal a link on its head (ALL FORCES) and the fallback where the rules give no board; locked RAISE cards with the cards-why line, GO and x1 x2 x3 (with cardwhy); no rules change; ON with its Options row; OFF with a note if the Mac's pictures (Tools/map_feel/builddoor.steps.txt, NOTES-builddoor.md) fail it"), false },
		{ TEXT("nightraid"), EKind::Variable, TEXT("Map: towns under a night raid"), TEXT(""), TEXT("tc.Look.NightRaid"), false, TEXT("pass 2 (city glance f688ee1e): ON after the Mac's stills and the AD"), false },
		{ TEXT("flakring"), EKind::Variable, TEXT("Map: flak rings round towns"), TEXT(""), TEXT("tc.Look.FlakRing"), false, TEXT("held: the Mac's A11/A12 wait city glance's flak ring mend"), false },
		{ TEXT("shipway"), EKind::Variable, TEXT("Map: fleets sail a ship's course"), TEXT(""), TEXT("tc.Map.ShipWay"), false, TEXT("pass 2 (city glance 1125o 6e7b71cb): fleets sail a ship's course on the campaign map; also -TheaterShipWay; Mac clip, then the AD"), false },
		{ TEXT("shipride"), EKind::Variable, TEXT("Map: ships heel and ride the swell"), TEXT(""), TEXT("tc.Map.ShipRide"), false, TEXT("pass 2 (city glance 1125o 6e7b71cb): her ships heel and ride the swell; also -TheaterShipRide; Mac clip, then the AD"), false },
		{ TEXT("ease"), EKind::Variable, TEXT("Map: screens ease in and out"), TEXT(""), TEXT("tc.UI.Ease"), false, TEXT("pass 2 (city glance 1125o 6e7b71cb): screens ease in and out, Esc one screen back; also -TheaterEase; Mac stills, then the UI director"), false },
		{ TEXT("nextall"), EKind::Variable, TEXT("Map: Tab round the month's list"), TEXT(""), TEXT("tc.UI.NextAll"), false, TEXT("pass 2 (city glance 1125o 6e7b71cb): Tab goes round the month's list once every army has orders; also -TheaterNextAll; Mac steps, then the UI director"), false },
		{ TEXT("armyweight"), EKind::Variable, TEXT("Map: armies with weight"), TEXT(""), TEXT("tc.Map.ArmyWeight"), false, TEXT("pass 2 (city glance 1125q 364d4bc5; art director 80a55823, 3D pre-check CLEAR 16:43Z): a piece on the campaign map is carried, hangs, lands and rocks; also -TheaterArmyWeight; Mac clip, then the AD"), false },
		{ TEXT("shipsmoke"), EKind::Variable, TEXT("Map: funnel smoke"), TEXT(""), TEXT("tc.Map.ShipSmoke"), false, TEXT("pass 2 (city glance 1125q 364d4bc5; art director e23f13fd, 3D pre-check CLEAR 17:33Z): ships under way trail funnel smoke on the campaign map (measures tc.Map.ShipSmokeMuch, tc.Map.ShipSmokeLong); also -TheaterShipSmoke; Mac clip, then the AD; 1125r a4f8ca42 adds the art director's funnel ribbon (5c1be70c) and dun smoke (c30701f2, ShipSmoke.h)"), false },
		{ TEXT("surf"), EKind::Variable, TEXT("Map: surf on the coasts"), TEXT(""), TEXT("tc.Map.Surf"), false, TEXT("pass 2 (city glance 1125r a4f8ca42; art director ae777dc9, 3D pre-check CLEAR 19:18Z): breakers along the campaign map's coasts; also -TheaterSurf, strength tc.Map.SurfMuch 0 to 2; NEW for a map row: Tools/build_content.sh once on the Mac with the editor closed makes M_SeaSurf, committed as the other materials are, M_Sea.uasset unchanged; without it the switch does nothing and the log says so; frame rate on and off (481 nodes for 307 on every sea pixel); Mac film steps in joins/lvu9ek-surf-onto-c30701f2-NOTES.md; then the AD"), false },
		{ TEXT("fleetheading"), EKind::Variable, TEXT("Map: fleets keep the heading they came in on"), TEXT("Fleets at sea keep pointing the way they sailed in, with their wake behind them. Only the flag turns to face you."), TEXT("tc.Map.FleetHeading"), true, TEXT("pass 2 (art director lvu9ek 726a543d on f75f144e; Brian's 03:50Z bug, the wakes all point one way): a fleet at sea keeps the heading she arrived on, her wake astern, only her flag and plate turn to the eye; also -TheaterFleetHeading; ON: the Mac's P42 (at rest and speed 13:12Z, the Channel arrival p42b 17:30Z, rates at rest no worse) and the art director's PASS of all three parts 17:30Z; its switch stays in Options"), false },
		{ TEXT("onelook"), EKind::Variable, TEXT("Map: one look for the whole war"), TEXT("Paint and national markings stay the same all war. A country's planes and tanks keep one look from the first month to the last."), TEXT("tc.Map.OneLook"), true, TEXT("pass 2 (art director lvu9ek 7ff7eceec on 726a543d; Brian 03:55Z \"have the paint be on it regardless of the year\", his standing rule 03:56Z): the dominions' own roundels all war, the Mustang in olive drab, the Fw 190 in the Bf 109's greens, the code-built German tanks grey; on the Play head also no aircraft scheme by the month (the air thread's dated paints); also -TheaterOneLook; ON: the Mac's P43 (the look, 0 errors, \"2 coats and 1 marks\") and P43b (London 0.34 rested, OFF 57.3 low 50.5, ON 57.6 low 50.5) and the art director's PASS of both 17:36Z and 17:59Z; its switch stays in Options; off still brings the dated marks back"), false },
		{ TEXT("teamsrule"), EKind::CampaignRule, TEXT("Rules: machine gun and mortar brigades"), TEXT(""), TEXT("teamsrule"), false, TEXT("pass 2 (\"Machine gun and mortar brigades\", the UI director's name 17:57Z; city glance 1125q 364d4bc5; balance sweep 4c6e8b5b, 3D pre-check CLEAR 17:29Z): buildable machine-gun and mortar brigades; its own Options row \"Support teams\" stays; ON only after the design director's ruling on its sweep, the 96 gate, a Mac pass and the AD"), false },
		{ TEXT("townqueuerule"), EKind::CampaignRule, TEXT("Rules: building queues for towns"), TEXT(""), TEXT("townqueuerule"), false, TEXT("pass 2 (city glance 1125q 364d4bc5; UI director 3f175773, pre-check PASS 17:33Z): a queue for a town and building from the map; its own Options row \"Building queues\" stays; Mac stills 61a-61d (run sheet P23), then the AD"), false },
		{ TEXT("citydefencesrule"), EKind::CampaignRule, TEXT("Rules: city defences"), TEXT(""), TEXT("citydefencesrule"), false, TEXT("pass 2 (joiner 1125s c0fa5070, city defences 95044c04; 3D pre-check CLEAR): searchlights beside the anti-aircraft guns, the guns by night by what they see, a garrison's town works; its own Options row \"City defences\" stays; OFF until the Mac's raid card and town stills, the UI director's words and the AD"), false },
		// ---- The sea battle's looks (storms and night at sea; Brian 25 Nov 04:20Z) ----
		{ TEXT("seaspray"), EKind::Launch, TEXT("Sea looks: spray over the bows"), TEXT("From a strong breeze up, a ship heading into the sea throws sheets of spray over her bow. Off: no spray."), TEXT("-TheaterSeaSpray=1"), false, TEXT("pass 2 (d2zd89 eb5f13eb; compile PASS 16:03Z): waits for its Mac stills and the AD (S6)"), false },
		{ TEXT("seaice"), EKind::Launch, TEXT("Sea looks: ice on hulls"), TEXT("In Arctic and winter seas, ships carry ice on their hulls and upperworks. Off: bare hulls."), TEXT("-TheaterSeaIce=1"), false, TEXT("pass 2 (d2zd89 eb5f13eb; compile PASS 16:03Z): waits for its Mac stills and the AD (S6)"), false },
		{ TEXT("seanight"), EKind::Launch, TEXT("Sea looks: searchlights and star shells"), TEXT("In a night action, ships sweep the sea with searchlights and fire star shells that light it. Off: none."), TEXT("-TheaterSeaNightFight=1"), false, TEXT("pass 2 (d2zd89 eb5f13eb; compile PASS 16:03Z): Mac (TC_REBUILD=M_SkyDome,M_NightSky) and the AD (S7)"), false },
		{ TEXT("seaclouds"), EKind::Launch, TEXT("Sea looks: storm clouds and far rain"), TEXT("The day's clouds fill the sea battle's sky, their shade drifts over the sea and the ships, and rain hangs in the distance. Off: the plain sky."), TEXT("-TheaterSeaClouds=dome -TheaterSeaCloudShade=1 -TheaterSeaRain=1"), false, TEXT("pass 2 (d2zd89 eb5f13eb; compile PASS 16:03Z): Mac (frame cost, no seam; a 0.5 day and a deck,0.7 day for the AD, HANDOFF-R2 check 5) and the AD (S6)"), false },
		// ---- The whole picture (every scene: Look/WholeLook.h; Brian, 25 Nov 03:58Z "better overall graphics") ----
		{ TEXT("crisp"), EKind::Variable, TEXT("Picture: crisp"), TEXT("The picture is sharpened, and in battle the ground stays clear where it lies at a slant. Off: the softer picture."), TEXT("tc.Look.Crisp"), false, TEXT("the AD 25 Nov 19:29Z on the look reel (5ddffbaa, 31 runs): harmless on the map (R4c); in battle not judged, the reel held no matching pair; off until one full-size pair of one battle scene, off and on, and the reel 2 timing (R7); graphics thread wmdk4s"), false },
		{ TEXT("depth"), EKind::Variable, TEXT("Battle looks: shade where things meet, near and far"), TEXT("Hedges, woods, tanks and houses sit in the field with the soft shade under and between them, as far as the battle is seen. Off: the shade fades out 80 m from the camera."), TEXT("tc.Look.Depth"), false, TEXT("the AD 25 Nov 19:29Z on the look reel (5ddffbaa): passes on looks at 0.65; speed unproven (R1b missed at 120 s, the reel cannot say which look cost it); ON when the graphics thread's switching run holds 45 fps (Mac reel 2, R7, timed in battle with -TheaterLookTime=, wmdk4s 722e5934); graphics thread wmdk4s"), false },
		{ TEXT("bounce"), EKind::Variable, TEXT("Battle looks: light given back by the ground"), TEXT("Every field gives back its own colour into the shade, as snow does: sand warms a tank's shaded side, grass gives a little green. From the next battle. Off: the shaded sides take a dark grey from below on every ground but snow."), TEXT("tc.Look.Bounce"), false, TEXT("the AD 25 Nov 19:29Z on the look reel (5ddffbaa): passes on looks, no frame cost, snow unchanged; one mend owed: a cap on its brightness so pale fields keep their shade (at full strength a steppe barn's shaded wall is 0.91 of its lit one); ON when the cap is in and the AD has two stills: the Prokhorovka village at the cap, a desert still with men or a vehicle near (from a recorded battle's named stills); the cap is in (wmdk4s 0f0a8567, held to 0.17), so it waits only the AD's capped pair (Mac reel 2, R10); graphics thread wmdk4s"), false },
		{ TEXT("wornpaint"), EKind::Variable, TEXT("Battle looks: worn paint"), TEXT("Tanks, guns and lorries carry weathered paint, patchy and flat, not one smooth even coat. From the next battle. Off: the even coat."), TEXT("tc.Look.Worn"), false, TEXT("the AD 25 Nov 19:29Z on the look reel (5ddffbaa): the men's boots and the running gear's ground colour pass; the paint patches do not show (a sunlit panel varies 9 of 255, 10 asked; the hull flatter than off); the mend is in (wmdk4s 0f0a8567: the patches' own depth, 0.78 to 1.22 of the paint; the Mac needs TC_REBUILD=M_LandWorn once), so it waits its mended pair (Mac reel 2, R9: stills 03 and 07 at full size); graphics thread wmdk4s"), false },
		// ---- The grand campaign's rules (each row's own switch is on OPTIONS, in a grand campaign; the war keeps it) ----
		{ TEXT("nicknames"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("nicknames"), true, TEXT("Mac stills in the final pass"), false },
		{ TEXT("marked"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("marked"), true, TEXT("AD PASS 24 Nov 18:55Z; Mac still 60f in the final pass"), false },
		{ TEXT("taskforces"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("taskforcerule"), true, TEXT("Mac look in the final pass"), false },
		{ TEXT("rearguards"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("rearguardrule"), true, TEXT("the AD 25 Nov 14:11Z: nothing is drawn on the map, so no art gate; ON. What it shows is words (the army card's HOLD AS REARGUARD row): the UI director reads the Mac's A14 stills"), false },
		{ TEXT("rearbridges"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("rearbridgesrule"), true, TEXT("ON with rearguards, its parent (rearBridgesOn needs rearguardOn); Mac look (hand check 3)"), false },
		{ TEXT("shadowing"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("shadowrule"), true, TEXT("Mac look in the final pass (hand check 3)"), false },
		{ TEXT("voyagelog"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("voyagelogrule"), true, TEXT("Mac look in the final pass (hand checks 2, 3)"), false },
		{ TEXT("seamines"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("seaminesrule"), true, TEXT("the AD 25 Nov 14:11Z: nothing is drawn on the map, so no art gate; ON. What it shows is words (a fleet's page: SEAS TO MINE, LAY MINES): the UI director reads the Mac's A14 stills"), false },
		{ TEXT("heavyseas"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("heavyseasrule"), true, TEXT("the AD 25 Nov 14:11Z: nothing is drawn on the map, so no art gate; ON. What it shows is words (a fleet's card: the gale line): the UI director reads the Mac's A14 stills"), false },
		{ TEXT("shadowrelay"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("shadowrelayrule"), true, TEXT("Mac look in the final pass"), false },
		{ TEXT("fleetwhy"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("fleetwhyrule"), true, TEXT("Mac look in the final pass"), false },
		{ TEXT("settledtowns"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("settledtownsrule"), true, TEXT("Mac look in the final pass"), false },
		// (Brian 9 December 2026 18:14Z, "yes to 1 and 2": three ideas for a town's buildings, ON, each with its own Options row.)
		{ TEXT("secondyard"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("secondyardrule"), true, TEXT("Brian's yes 9 Dec 18:14Z: a city or capital buys a second builders' yard once (1,500) and puts up two town buildings at a time, never two levels of one line; the computer never buys one (its builders are counted country-wide); its Options row \"Second builders' yards\""), false },
		{ TEXT("towntitles"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("towntitlesrule"), true, TEXT("Brian's yes 9 Dec 18:14Z: a line at its third level names the town (market town, college town...) and does a fifth more there, every country alike; badge on the BUILD board; its Options row \"Town titles\""), false },
		{ TEXT("bombedbuildings"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("bombedbuildingsrule"), true, TEXT("Brian's yes 9 Dec 18:14Z: a heavy raid may bring one town building down a level into rubble (never farms), rebuilt at half price and half time, the computer rebuilding first; needs damaged cities; its Options row \"Bombed buildings\""), false },
		// (Brian 9 December 2026, "yes to add" (his thumbs-up 23:02Z): three more ideas for a town, ON, each with its own Options row.)
		{ TEXT("townsgrow"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("townsgrowrule"), true, TEXT("Brian's yes 9 Dec: a home town with every plot built at level 2 on average opens a new plot after 9 months, up to 2 more, every country alike; its Options row \"Towns that grow\""), false },
		{ TEXT("governors"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("governorsrule"), true, TEXT("Brian's yes 9 Dec: a builder, merchant or hard-liner governs a town (500 once; 1 + 1 per 8 home towns), the computer naming one a month; its Options row \"Town governors\""), false },
		{ TEXT("shelters"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("sheltersrule"), true, TEXT("Brian's yes 9 Dec: a town's shelters (600 once) halve the chance a raid brings a building down; needs bombed buildings; the computer digs them where it was bombed; its Options row \"Air-raid shelters\""), false },
		// (Brian 10 December 2026 13:27Z, "yes to all": three more ideas for a town, ON, each with its own Options row.)
		{ TEXT("railtowns"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("railtownsrule"), true, TEXT("Brian's yes 10 Dec: a town on a working railway builds town buildings 10% cheaper (a junction of 4+ lines 20% and a month sooner); a cut line slows them (x1.5 new, slip a month a month, 2 at most); its Options row \"Rail towns\""), false },
		{ TEXT("evacworks"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("evacworksrule"), true, TEXT("Brian's yes 10 Dec: a threatened home town sends a factory a month by train to the safest town its lines reach, 3 months without output; the computer only when outnumbered 1.5 to 1; its Options row \"Evacuate the works\""), false },
		{ TEXT("builderssoldiers"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("builderssoldiersrule"), true, TEXT("Brian's yes 10 Dec: 2+ corps ordered at one town in a month slip its town buildings a month, every country alike; its Options row \"Builders or soldiers\""), false },
		{ TEXT("pressedtanks"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("pressedtanksrule"), false, TEXT("Brian's yes 27 Nov 05:23Z. OFF until its gates: it changes every country's armour, so the DD's fairness gate and a balance sweep (SP/gtr2 on the Play rules) first; then the Mac still of a battle with captured blocks (AD). Switch-off identity proven: 150 monthly saves, 3 seeds x seated/unseated, byte-same"), false },
		{ TEXT("crewroll"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("crewrollrule"), true, TEXT("Brian's yes 27 Nov 05:23Z. Nothing is drawn on the map and nothing in the war changes (reading the page leaves the save as it was), so no art gate; ON. What it shows is words (a group's THE CREWS page): the UI director reads the Mac's stills"), false },
		{ TEXT("diary"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("diaryrule"), true, TEXT("Brian's yes 27 Nov 13:40Z. Words only: one news line a month and a page (THE WAR DIARY, from the month's report); no rule reads it, and its words are picked by a hash, never the war's dice. Nothing drawn on the map, so no art gate; ON. The UI director reads the Mac's stills"), false },
		{ TEXT("heldline"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("heldlinerule"), false, TEXT("Brian's yes 27 Nov 13:40Z. OFF until its gate: it lifts the morale of every army's corps that earn it, so the DD's fairness gate first (rare: 2 medals in 24 months of one computer war, 0 in another). Its ribbon rides the card's existing honours row: the UI director reads it in the stills"), false },
		{ TEXT("dumpfires"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("dumpfiresrule"), false, TEXT("Brian's yes 27 Nov 13:40Z. OFF until its gates: it takes a move from every army's corps near a badly bombed dump, so the DD's fairness gate first; then the AD's look of the map's smoke over a dump (it rides the bombed towns' smoke). Works only with the forward dumps on (a new war's first month)"), false },
		{ TEXT("truereach"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("truereachrule"), false, TEXT("OFF (the design director 27 Nov 21:37Z, three ideas 21:38Z): its stores clock (keptStoresRun) charges a road-fed port months it never ate, so Tobruk under Italy opens its siege at 1 and 2 where the truth is 0, a ghost inside the rule; back ON when the mend lands as its own commit and test, the whole suite passes on that head and the gate is re-read on the mended rule. Was: the design director's gate PASSED 27 Nov 15:53Z (480 wars, 96 seeds): new wars only, and an ally's ships feed a port only where they truly reach (Malta harder to hold); ON"), false },
		{ TEXT("wornout"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("wornoutrule"), false, TEXT("Brian's yes 27 Nov 17:10Z. OFF until its gate: it takes up to 5% off every army's corps kept in the line (the DD cut the cap to 0.05 at 17:41Z), so the DD's joint fairness gate with field hospitals first (after held the line and dumps). Words only on the cards: the UI director reads the stills. Switch-off identity proven: 150 monthly saves byte-same"), false },
		{ TEXT("fieldhospitals"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("hospitalsrule"), false, TEXT("Brian's yes 27 Nov 17:10Z. OFF until its gate: battle wounded rejoin every army's corps in supply, free, so the DD's joint fairness gate with worn out first; the historian owes the wounded share. Switch-off identity proven: 150 monthly saves byte-same"), false },
		{ TEXT("intercepts"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("interceptsrule"), true, TEXT("ON (Play line, 27 Nov): the Mac P61 on safe 2dbccf045 (ON and OFF PASS, the step-005 news cards) and the UI director's yes 20:25Z (the mended line letter for letter, whole and readable under the Italian flag in ELSEWHERE IN THE WAR; the rest of the card the same on and off). Was: Brian's yes 27 Nov 17:10Z. Words only (the DD 17:41Z): one news line when an enemy staff names a main effort against the player, by fact, never a draw; no rule reads it. ON after the Mac check (the UI director reads the stills). Switch-off identity proven: 150 monthly saves byte-same; on against off, the whole save less the news line"), false },
		{ TEXT("bargains"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("bargainsrule"), true, TEXT("Brian's yes 22 Nov (a neutral's war sales); ON for Brian's ask of 8 Dec 2026 as Sweden (\"couldnt build any units\": Sweden at peace earned about 554 a month and the cheapest unit was 1,800; with the sales about 909). A neutral sells goods (Sweden's iron ore) to a country at war for points a month; the map's bargain layer (BargainLayer) already draws it. Brian 8 Dec 22:08Z \"yes to both\": on, and onto his Play icon; Options row bargainsrule turns it off in any month"), false },
		{ TEXT("splitsale"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("splitsalerule"), true, TEXT("Brian 8 Dec 2026 23:03Z \"do all 3\" (Split the sale: \"when both sides bid for your ore, you can sell half to each. You earn less, but neither side gets angry with you\"). bargains.ts chooseSplit and computerSplits, data/campaign/smallpowers.json split; needs the bargains row. ON with its Options row splitsalerule"), false },
		{ TEXT("borderwatch"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("borderwatchrule"), true, TEXT("Brian 8 Dec 2026 23:03Z \"do all 3\" (Armed watch: \"a neutral country pays each month to guard its border, which makes it harder for an angry great power to invade\"). watch.ts: a fifth of income a month; no surprise; a claim needs twice the force at the border (claims at stops 4 and 5 only). ON with its Options row borderwatchrule"), false },
		{ TEXT("surplus"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("surplusrule"), true, TEXT("Brian 8 Dec 2026 23:03Z \"do all 3\" (Surplus arms: \"a small country can buy a great power's older fighters or tanks cheaply, and they arrive a few months later\"). surplus.ts: 0.6 of the price, fighters in 3 months, tanks in 4, at 0.8 strength; the player's own order only. ON with its Options row surplusrule"), false },
		{ TEXT("vetcadres"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("vetcadresrule"), true, TEXT("Brian 9 Dec 2026 17:59Z, yes to the unit cards' ideas (Veteran cadres: \"build a new corps around men taken from a worn one. It starts with some experience, and the old corps gets weaker\"). unitcards.ts: a seasoned corps (0.4+) gives 10% of its men and 0.03 of its experience, once in 6 months; the new corps starts halfway to the giver's experience. The player's own order only. ON with its Options row vetcadresrule"), false },
		{ TEXT("rushorders"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("rushrule"), true, TEXT("Brian 9 Dec 2026 17:59Z, yes to the unit cards' ideas (Rush order: \"pay extra to cut the months a corps takes to form\"). unitcards.ts: a quarter of a new corps' price a month, up to half its months, never below one; 0.02 less experience a month cut. The player's own order only. ON with its Options row rushrule"), false },
		{ TEXT("refill"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("refillrule"), true, TEXT("Brian 9 Dec 2026 17:59Z, yes to the unit cards' ideas (Refill from the card: \"click a worn division's card to send it replacements\"). unitcards.ts: every man it is short of at twice the drafts' price, reaching it whole as the next month opens if its supply line is open (else paid back); it then asks the drafts for nothing more that month. The player's own order only. ON with its Options row refillrule"), false },
		{ TEXT("retrain"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("retrainrule"), true, TEXT("Brian 9 Dec 2026 20:49Z \"yes to add\", confirmed 23:02Z (Retrain a corps: \"turn a seasoned infantry corps into a tank corps at home. It keeps its name and most of its experience\"). unitcards.ts: a corps quiet at home, in supply, with the industry for the arm; 0.6 of a new corps' price for its divisions, half the arm's forming months, 0.85 of its experience; no orders meanwhile, cut short (money lost) if driven from home or cut off. The player's own order only. ON with its Options row retrainrule"), false },
		{ TEXT("owncorps"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("owncorpsrule"), true, TEXT("Brian 9 Dec 2026 20:49Z \"yes to add\", confirmed 23:02Z (Build your own corps: \"choose its divisions one card at a time\"). unitcards.ts: a new corps of 1 to 4 divisions of its arm (divisions carry the corps' arm, so a corps is one arm), each at its share of the price, a month longer per division over the arm's own. The player's own order only. ON with its Options row owncorpsrule"), false },
		{ TEXT("battletraits"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("traitsrule"), true, TEXT("Brian 9 Dec 2026 20:49Z \"yes to add\", confirmed 23:02Z (Battle traits: \"a corps that reaches Veteran picks one specialty, like night fighting or street fighting\"). unitcards.ts: at 0.6 experience one of street fighting, river crossing, winter fighting, rough ground: +15% where it applies, lost below 0.4. Every army's veterans (battle rules are every nation's): the computer's pick by where they stand. ON with its Options row traitsrule"), false },
		{ TEXT("oldhabits"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("habitsrule"), true, TEXT("Brian 10 Dec 2026 13:26Z \"yes to all\" (Old habits: \"a corps newly retrained into another arm fights its first battle the old way, unless a general of that arm leads it\"). unitcards.ts: 0.88 attacking and holding until its first battle (or 6 months); none under a leader of fast troops for tanks and lorried infantry, or any general for men on foot. Every army's battles (only the player retrains). ON with its Options row habitsrule"), false },
		{ TEXT("handdown"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("handdownrule"), true, TEXT("Brian 10 Dec 2026 13:26Z \"yes to all\" (Hand-me-down guns: \"a retrained corps leaves its old guns in the town's depot, so the next corps of that arm raised there costs less\"). unitcards.ts: 30% off the next corps of the old arm raised in that province within 12 months, once; back to the depot if the order is taken back. The player's own only. ON with its Options row handdownrule"), false },
		{ TEXT("battlegroups"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("groupsrule"), true, TEXT("Brian 10 Dec 2026 13:26Z \"yes to all\" (Battle groups: \"lend one division to a corps of another arm, such as tanks to infantry, so they fight stronger together where both arms help\"). unitcards.ts: tanks with men on foot in one province; the division counts in combined arms, shares the battle group's losses and drafts, comes back where both stand; kept by the battle group if its own corps is lost. The player's own order only. ON with its Options row groupsrule"), false },
		{ TEXT("staffprepares"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("preparesrule"), true, TEXT("Brian 15 Dec 2026 13:54Z \"do all 3\" (the coordinator's third helper: \"The computer opponent on Fable 5.2. It would make the enemy plan like a general, using everything you've added since November\"). staffcards.ts, piece 1 'he prepares his attacks': computer staffs give four unit card orders for their own countries by the player's rules and prices, each only while that order's own switch is on: replacements at once to the worn corps of the blow (capital guard, main effort, the plan's attacks), a tank corps in contact takes an infantry division from the corps beside it, rush orders while the enemy is within two provinces of the capital, new corps raised round veterans out of contact. Never for the player's country. Cloud: off = the whole save identical to Play f46c4c029 in three 36-month wars; one-sided wars, the side using it holds more ground on average. ON with its Options row preparesrule"), false },
		{ TEXT("columns"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("columns"), true, TEXT("ON again 26 Nov 18:44Z: held off 18:20Z (the design director: lost lorries and wagons charged to the treasury outside the money card, no floor) and back on when the DD passed the price-once mend (1feead72e: the charge was a second price and is gone; identity 4 of 4, the card-and-result check, no treasury below nothing, the orders re-read on the far map and Europe); was: Mac stills + 45 fps on the map in the final pass (a new war's first month only)"), false },
		{ TEXT("lorryshift"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("logistics:lorryShift"), true, TEXT("ON again 26 Nov 18:44Z: held off 18:20Z (the design director: lost lorries and wagons charged to the treasury outside the money card, no floor) and back on when the DD passed the price-once mend (1feead72e: the charge was a second price and is gone; identity 4 of 4, the card-and-result check, no treasury below nothing, the orders re-read on the far map and Europe); was: Mac stills in the final pass (a new war's first month only)"), false },
		{ TEXT("wagons"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("logistics:wagons"), true, TEXT("ON again 26 Nov 18:44Z: held off 18:20Z (the design director: lost lorries and wagons charged to the treasury outside the money card, no floor) and back on when the DD passed the price-once mend (1feead72e: the charge was a second price and is gone; identity 4 of 4, the card-and-result check, no treasury below nothing, the orders re-read on the far map and Europe); was: Mac stills in the final pass (a new war's first month only)"), false },
		{ TEXT("dumps"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("logistics:dumps"), true, TEXT("ON again 26 Nov 18:44Z: held off 18:20Z (the design director: lost lorries and wagons charged to the treasury outside the money card, no floor) and back on when the DD passed the price-once mend (1feead72e: the charge was a second price and is gone; identity 4 of 4, the card-and-result check, no treasury below nothing, the orders re-read on the far map and Europe); was: Mac stills in the final pass (a new war's first month only)"), false },
		{ TEXT("seekonce"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("seekoncerule"), true, TEXT("pass 2 (navy moves): its gate PASSED; Mac look in pass 2"), false },
		{ TEXT("beatreach"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("beatreachrule"), false, TEXT("pass 2 (navy etbb99 4d58da41): a fleet whose base moves patrols a sea in its new harbour's reach; its own Options row \"A moved fleet's beat in reach\"; the design director PASSED it 26 Nov 02:14Z on both charts; nothing new is drawn, so no art gate; OFF until the Mac's look (a fleet's page after a withdrawal) and the UI director's words"), false },
		{ TEXT("ownwater"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("ownwaterrule"), false, TEXT("pass 2 (navy L1Pd via city glance 1125n): ships keep clear of their own side's torpedoes, in fleet actions fought live only; off until the Mac's destroyer clip and the AD; on a pass R2_SHIP gains ownwaterrule: setOwnWater(s, true); 1125r a4f8ca42 adds its countdown and words (310a1434)"), false },
		{ TEXT("atom"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("atomrule"), false, TEXT("pass 2: its gate PASSED; waits the Mac's stills and the AD and UI director's read"), false },
		{ TEXT("airnames"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("airnames"), false, TEXT("pass 2 (air lanes): the air thread adds it after its Mac look"), false },
		{ TEXT("carrierstrike"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("carrierstrikerule"), false, TEXT("pass 2 (air lanes): off until its Mac look"), false },
		{ TEXT("roused"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("rousedrule"), true, TEXT("America's patience (roused.ts; Brian's choice 15 Dec 2026 14:09Z, events on the map decide when America enters, not December 1941): ON after the many-wars test of 15 Dec (48 computer wars at stops 3 to 5 on both maps, pacific-japan/playable-1215/america-roused/NOTES.md); new wars, and a war under way starts from what its map has already used up; stops 1 and 2 keep December 1941"), false },
		{ TEXT("wingbydate"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("wingbydaterule"), false, TEXT("pass 2 (air lanes): off until its Mac look"), false },
	};

	/** -TheaterR2Off holds the whole list back for this run; -TheaterR2Without=Key,Key the named features. */
	bool HeldForRun(const TCHAR* Key)
	{
		const TCHAR* Line = FCommandLine::Get();
		if (FParse::Param(Line, TEXT("TheaterR2Off")))
		{
			return true;
		}
		FString Without;
		if (!FParse::Value(Line, TEXT("TheaterR2Without="), Without, false))
		{
			return false;
		}
		TArray<FString> Named;
		Without.ParseIntoArray(Named, TEXT(","), true);
		for (const FString& One : Named)
		{
			if (One.TrimStartAndEnd().Equals(Key, ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}

	/** Each word of a feature's launch words ("-TheaterLandEpic -TheaterLandWind"). */
	TArray<FString> WordsOf(const TCHAR* Words)
	{
		TArray<FString> Each;
		FString(Words).ParseIntoArrayWS(Each);
		return Each;
	}

	/** The word's name as it starts a token: "-TheaterLandEpic", or "-TheaterLandOldWrecks=" for a word with a value. */
	FString StemOf(const FString& Word)
	{
		int32 Equals = INDEX_NONE;
		return Word.FindChar(TEXT('='), Equals) ? Word.Left(Equals + 1) : Word;
	}

	/** Where in Line a token starting with Stem begins (a bare word must end there; one with "=" runs on), or INDEX_NONE. */
	int32 FindToken(const FString& Line, const FString& Stem, int32 From = 0)
	{
		const bool bValued = Stem.EndsWith(TEXT("="));
		for (int32 At = Line.Find(Stem, ESearchCase::IgnoreCase, ESearchDir::FromStart, From); At != INDEX_NONE;
			At = Line.Find(Stem, ESearchCase::IgnoreCase, ESearchDir::FromStart, At + 1))
		{
			const bool bStarts = At == 0 || FChar::IsWhitespace(Line[At - 1]);
			const int32 After = At + Stem.Len();
			const bool bEnds = bValued || After >= Line.Len() || FChar::IsWhitespace(Line[After]);
			if (bStarts && bEnds)
			{
				return At;
			}
		}
		return INDEX_NONE;
	}

	/** Puts a feature's words on the command line, each one not there already. */
	void PutWords(const TCHAR* Words)
	{
		for (const FString& Word : WordsOf(Words))
		{
			if (FindToken(FCommandLine::Get(), StemOf(Word)) == INDEX_NONE)
			{
				FCommandLine::Append(*(TEXT(" ") + Word));
			}
		}
	}

	/** Takes a feature's words off the command line (every token of each, whatever value it was given). */
	void TakeWords(const TCHAR* Words)
	{
		FString Line = FCommandLine::Get();
		for (const FString& Word : WordsOf(Words))
		{
			const FString Stem = StemOf(Word);
			for (int32 At = FindToken(Line, Stem); At != INDEX_NONE; At = FindToken(Line, Stem, At))
			{
				int32 End = At + Stem.Len();
				while (End < Line.Len() && !FChar::IsWhitespace(Line[End]))
				{
					++End;
				}
				Line.RemoveAt(At, End - At);
			}
		}
		FCommandLine::Set(*Line);
	}

	/** -TheaterLandTrial= as typed on the launch, before the list laid its own: then the list leaves it as typed. */
	bool bTrialTyped = false;

	const TCHAR* const TrialStem = TEXT("-TheaterLandTrial=");

	/** The list's own -TheaterLandTrial=: every trial word that is on, put back as one word ("houses,church,..."). */
	void LayTrial()
	{
		if (bTrialTyped)
		{
			return;
		}
		TakeWords(TrialStem);
		TArray<FString> Words;
		for (int32 Index = 0; Index < Release2Ship::Count(); ++Index)
		{
			if (Release2Ship::At(Index).Kind == EKind::TrialWord && Release2Ship::IsOn(Index))
			{
				Words.Add(Release2Ship::At(Index).Words);
			}
		}
		if (Words.Num() > 0)
		{
			FCommandLine::Append(*FString::Printf(TEXT(" %s%s"), TrialStem, *FString::Join(Words, TEXT(","))));
		}
	}

	void SetVariable(const TCHAR* Name, bool bOn)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(bOn ? 1 : 0, ECVF_SetByCode);
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("Release 2 ship list: no console variable called %s"), Name);
		}
	}
}

int32 Release2Ship::Count()
{
	return UE_ARRAY_COUNT(ShipList);
}

const Release2Ship::FFeature& Release2Ship::At(int32 Index)
{
	return ShipList[FMath::Clamp(Index, 0, Count() - 1)];
}

bool Release2Ship::IsOn(int32 Index)
{
	if (Index < 0 || Index >= Count())
	{
		return false;
	}
	const FFeature& Feature = ShipList[Index];
	if (!Feature.bShips || HeldForRun(Feature.Key))
	{
		return false;
	}
	bool bOn = true;
	if (GConfig && (Feature.Kind == EKind::Launch || Feature.Kind == EKind::TrialWord || Feature.Kind == EKind::Variable || Feature.Kind == EKind::Option))
	{
		GConfig->GetBool(ShipSection, Feature.Key, bOn, GGameUserSettingsIni);
	}
	return bOn;
}

void Release2Ship::Apply()
{
	if (IsRunningCommandlet())
	{
		return; // (the content and sound builds run the editor as a commandlet: the list is the game's, not theirs)
	}
	bTrialTyped = FindToken(FCommandLine::Get(), TrialStem) != INDEX_NONE;
	TArray<FString> On, Off;
	for (int32 Index = 0; Index < Count(); ++Index)
	{
		const FFeature& Feature = ShipList[Index];
		if (!IsOn(Index))
		{
			Off.Add(FString::Printf(TEXT("%s (%s)"), Feature.Key, !Feature.bShips ? Feature.Note : HeldForRun(Feature.Key) ? TEXT("held for this run") : TEXT("switched off on OPTIONS")));
			continue;
		}
		On.Add(Feature.Key);
		if (Feature.Kind == EKind::Launch)
		{
			PutWords(Feature.Words);
		}
		else if (Feature.Kind == EKind::Variable)
		{
			SetVariable(Feature.Words, true);
		}
	}
	LayTrial();
	UE_LOG(LogTheater, Display, TEXT("Release 2 ship list: %d of %d features on: %s"), On.Num(), Count(), *FString::Join(On, TEXT(", ")));
	UE_LOG(LogTheater, Display, TEXT("Release 2 ship list: the launch words now: %s"), FCommandLine::Get());
	if (Off.Num() > 0)
	{
		UE_LOG(LogTheater, Display, TEXT("Release 2 ship list: off: %s"), *FString::Join(Off, TEXT("; ")));
	}
}

void Release2Ship::Flip(int32 Index)
{
	if (Index < 0 || Index >= Count() || !GConfig)
	{
		return;
	}
	const FFeature& Feature = ShipList[Index];
	if (!Feature.bShips || (Feature.Kind != EKind::Launch && Feature.Kind != EKind::TrialWord && Feature.Kind != EKind::Variable))
	{
		return;
	}
	if (HeldForRun(Feature.Key))
	{
		// (a test run's -TheaterR2Off or -TheaterR2Without: the row reads OFF whatever he chose, so a press here would save
		// the opposite of what he sees; nothing is saved, and the feature stays held for this run)
		UE_LOG(LogTheater, Display, TEXT("Release 2 ship list: %s is held back for this run (-TheaterR2Off or -TheaterR2Without): nothing saved"), Feature.Label);
		return;
	}
	bool bWas = true;
	GConfig->GetBool(ShipSection, Feature.Key, bWas, GGameUserSettingsIni);
	GConfig->SetBool(ShipSection, Feature.Key, !bWas, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	const bool bNow = IsOn(Index); // (his choice, unless a test word holds the feature back for this run)
	if (Feature.Kind == EKind::Launch)
	{
		bNow ? PutWords(Feature.Words) : TakeWords(Feature.Words);
	}
	else if (Feature.Kind == EKind::TrialWord)
	{
		LayTrial();
	}
	else
	{
		SetVariable(Feature.Words, bNow);
	}
	UE_LOG(LogTheater, Display, TEXT("Release 2 ship list: %s switched %s on OPTIONS (saved)%s"), Feature.Label, !bWas ? TEXT("ON") : TEXT("OFF"),
		Feature.bOnceARun ? TEXT("; it counts from the next start") : TEXT(""));
}

bool Release2Ship::Ships(EKind Kind, const TCHAR* Words)
{
	for (int32 Index = 0; Index < Count(); ++Index)
	{
		if (ShipList[Index].Kind == Kind && FCString::Stricmp(ShipList[Index].Words, Words) == 0)
		{
			return IsOn(Index);
		}
	}
	return false;
}

void Release2Ship::Keep(EKind Kind, const TCHAR* Words, bool bOn)
{
	for (int32 Index = 0; Index < Count(); ++Index)
	{
		const FFeature& Feature = ShipList[Index];
		if (Feature.Kind != Kind || FCString::Stricmp(Feature.Words, Words) != 0)
		{
			continue;
		}
		if (!GConfig || HeldForRun(Feature.Key))
		{
			return; // (held back for this run: his press holds for this run only)
		}
		GConfig->SetBool(ShipSection, Feature.Key, bOn, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
		return;
	}
}

FString Release2Ship::WarSwitchesJson()
{
	TArray<FString> Ids;
	for (int32 Index = 0; Index < Count(); ++Index)
	{
		if (ShipList[Index].Kind == EKind::CampaignRule && IsOn(Index))
		{
			Ids.Add(FString::Printf(TEXT("\"%s\""), ShipList[Index].Words));
		}
	}
	return FString::Printf(TEXT("[%s]"), *FString::Join(Ids, TEXT(",")));
}

TArray<Release2Ship::FRow> Release2Ship::OptionRows()
{
	TArray<FRow> Rows;
	for (int32 Index = 0; Index < Count(); ++Index)
	{
		const FFeature& Feature = ShipList[Index];
		if (!Feature.bShips || (Feature.Kind != EKind::Launch && Feature.Kind != EKind::TrialWord && Feature.Kind != EKind::Variable) || !*Feature.Label)
		{
			continue;
		}
		FRow& Row = Rows.AddDefaulted_GetRef();
		Row.Id = FString::Printf(TEXT("r2:%s"), Feature.Key);
		Row.Label = Feature.Label;
		Row.Tip = FString::Printf(TEXT("%s%s"), Feature.Tip, Feature.bOnceARun ? TEXT(" A change counts from the next time the game starts.") : TEXT(""));
		Row.bOn = IsOn(Index);
	}
	return Rows;
}

bool Release2Ship::Press(const FString& Id)
{
	if (!Id.StartsWith(TEXT("r2:")))
	{
		return false;
	}
	const FString Key = Id.Mid(3);
	for (int32 Index = 0; Index < Count(); ++Index)
	{
		if (Key.Equals(ShipList[Index].Key, ESearchCase::IgnoreCase))
		{
			Flip(Index);
			return true;
		}
	}
	return false;
}
