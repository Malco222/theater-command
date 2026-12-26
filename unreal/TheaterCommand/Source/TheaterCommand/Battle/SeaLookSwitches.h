#pragma once

// The release 2 sea's switches and the "Sea look:" line (the release 2 ocean plan, step 0: measure first; nothing on
// screen changes). Every new piece of the fleet's sea comes behind a switch of its own, with today's look as the default,
// tier 0 being release 1.5's sea exactly; the switches land a step at a time. At a battle's end ASeaBattle::SayFrameTimes
// says one line with the tier and every switch in force, so a bench run (Tools/sea_bench.sh) is labelled by what was
// drawn, not by what was asked: a switch asked for before its step lands is said to be asked for and not built.
// The table is the plan's section 3; Tools/sea_waves/switches_scan.py holds it too and checks the two agree, that no
// name collides with another (or with one the game already reads), and that a switch is marked built exactly when the
// game reads it. Engine-free: Tools/sea_waves/measure_test.cpp builds it in the cloud.

#include <cstdio>
#include <string>
#include <vector>

namespace SeaLookSwitches
{
	struct Switch
	{
		/** On the command line, after its '-': "TheaterSeaSwell=" takes a value, "TheaterSeaProbe" is a flag. */
		const char* Name;
		/** Its value at tier 0 (release 1.5's sea). */
		const char* Today;
		/** What turns it on: a tier ("1", "2", "3"), "tier" (it is the tier), "own" (independent of the tier), "with
		 * Swell", "with Day", "with Shore", "with FreeEye", "with FineShips", "with Fire", "with Struck", "with Guns", "with
		 * DeckCrew", "with Grand" or "with Aboard" (only with that switch), "review" (review pictures only), "extra" (one at a time) or "none". */
		const char* OnAt;
		/** The plan's step that builds it. */
		const char* Step;
		/** Read by the scene in this tree. Until its step lands it is false: asked for, it changes nothing. */
		bool bBuilt;
	};

	inline constexpr Switch All[] = {
		{ "TheaterSeaLook=", "0", "tier", "15", false },
		{ "TheaterSeaMarksPool=", "0", "own", "1", true },
		{ "TheaterSeaFarEdge=", "15", "own", "1", false },
		{ "TheaterSeaSwell=", "0", "1", "8, 9", false },
		{ "TheaterSeaSwellScale=", "1", "with Swell", "9", false },
		{ "TheaterSeaRingCells=", "96", "with Swell", "2, 8", false },
		{ "TheaterSeaPatch=", "0", "1", "8, 9", false },
		{ "TheaterSeaPixelTrains=", "12", "1", "2, 7", false },
		{ "TheaterSeaFleetCaps=", "0", "1", "7", false },
		{ "TheaterSeaHullWaves=", "0", "1", "9a", false },
		{ "TheaterSeaClockCap=", "1.5", "with Swell", "9", false },
		{ "TheaterSeaWater=", "none", "1", "3, 8", false },
		{ "TheaterSeaProbe", "off", "review", "9", false },
		{ "TheaterSeaDay=", "seed", "2", "11", true },
		{ "TheaterSeaVisContrast=", "0.05", "with Day", "3", true },
		{ "TheaterSeaSkyCapture=", "0", "2", "11", false },
		{ "TheaterSeaStars=", "0", "with Day", "11", true },
		{ "TheaterSeaWakeLane=", "0", "2", "12", false },
		{ "TheaterSeaSpray=", "0", "2", "6, 12", true },
		{ "TheaterSeaIce=", "0", "2", "6", true },
		{ "TheaterSeaNightFight=", "0", "2", "11", true },
		{ "TheaterSeaClouds=", "0", "3", "13", true },
		{ "TheaterSeaCloudShade=", "0", "3", "13", true },
		{ "TheaterSeaRain=", "0", "3", "13", true },
		{ "TheaterSeaSkyStandIn=", "0", "3", "4, 13", true },
		{ "TheaterSeaWeather=", "none", "none", "13", true },
		{ "TheaterSeaCurve", "off", "extra", "14", false },
		{ "TheaterSeaWet", "off", "extra", "14", false },
		// (the gale, step 14(c): its numbers are made and tested, FleetWaves' gale (GaleCap, GaleFetchOf, StreakShareOf,
		// PaintLanesGale), FleetRideGale.h and SeaFace::MakeStreaks, but the game does not draw the fleet's sea yet, so
		// nothing reads the switch: it stays unbuilt until the scene asks FleetWaves::Make with GaleCap under it)
		{ "TheaterSeaGale", "off", "extra", "14", false },
		{ "TheaterSeaEyeRide", "off", "extra", "14", false },
		{ "TheaterSeaIntoSun", "off", "extra", "14", false },
		{ "TheaterSeaCoast", "off", "extra", "14", false },
		{ "TheaterSeaTurrets=", "0", "with FineShips", "16", true },
		{ "TheaterSeaStepDown=", "0", "1", "15", false },
		// (the shore guns plan, sea-scene/shore-guns/plan.md: a coast shelled from the sea, its own rounds R1 to R5. The scene's
		// own switch is read from R1: SeaFeed reads a recording's coast, its shore events and its beats' shots only under it,
		// and draws nothing yet; the rest are unbuilt until their round)
		{ "TheaterSeaShore=", "0", "own", "shore R1-R3", true },
		{ "TheaterSeaOwnGuns=", "0", "own", "shore R3", false },
		{ "TheaterSeaShoreFort=", "0", "with Shore", "shore R3", false },
		{ "TheaterSeaShoreTown=", "0", "with Shore", "shore R4", false },
		{ "TheaterSeaShoreTrees=", "0", "with Shore", "shore R4", false },
		{ "TheaterSeaShoreMarks=", "0", "with Shore", "shore R4", false },
		{ "TheaterSeaThunder=", "0", "own", "shore R5", false },
		{ "TheaterSeaSpotters=", "0", "with Shore", "shore R5", false },
		{ "TheaterSeaBlastFan=", "0", "own", "shore R5", false },
		// (the sea free eye, Battle/SEA-FREE-EYE.md: the camera he flies himself, on only in a full battle watched live;
		// its ride on a locked ship's heading and the Mac's scripted drive count only with -TheaterSeaFreeEye=1, which
		// SeaFreeEye::Take holds them to; all three read by OpenOn)
		{ "TheaterSeaFreeEye=", "0", "own", "FE1", true },
		{ "TheaterSeaFreeEyeRide=", "0", "with FreeEye", "FE1", true },
		{ "TheaterSeaFreeEyeDrive=", "off", "with FreeEye", "FE1", true },
		// (the dramatic moments, items 10 and 11, the sea's part: each off until the Mac's frame check and the art director
		// pass it. The side a hit lists her to, the side it struck (M10.1); a salvo's muzzle smoke the kit's naval rows,
		// where the kit has its sea lamps (M11.2); a ship leaving the line, the looks for a ship out of the fight (M10.7))
		{ "TheaterSeaTrueSide=", "0", "own", "M10.1", true },
		{ "TheaterSeaGunSmoke=", "0", "own", "M11.2", true },
		{ "TheaterSeaLimpLooks=", "0", "own", "M10.7", true },
		// (the real water, Battle/FleetSea.h: waves that rise, bow waves and wakes that are part of them, fires mirrored on them)
		{ "TheaterSeaRealWater=", "0", "own", "real water", true },
		// (and the flat sea's foam mended, Battle/SeaFoam.h, for as long as that sea is the one drawn: wakes and bow waves with
		// torn edges and holes the water shows through, and near whitecaps torn the same way)
		{ "TheaterSeaFoam=", "0", "own", "foam", true },
		// (and oil on that sea, Battle/SeaOil.h: the trails out of holed ships' sides, SeaShow's OilLeaks, and the slicks where
		// ships went down, drawn out in streaks down the wind)
		{ "TheaterSeaOil=", "0", "own", "oil", true },
		{ "TheaterSeaHull=", "0", "own", "hull sea", true },
		// (and the water that closes over one of them going down, Battle/SeaClosing.h: torn white along the line it cuts her in)
		{ "TheaterSeaSinkFoam=", "0", "own", "sinking", true },
		// (the dramatic splashes, Battle/SeaSplashRows.h: a shell's, bomb's, near miss's and hit's naval column; and a
		// torpedo's, which the air scene reads too, at Pearl Harbor and Midway. Each its own; off, no row and no draw differs)
		{ "TheaterSeaSplashes=", "0", "own", "splashes", true },
		{ "TheaterSeaTorpedoColumn=", "0", "own", "splashes", true },
		// (the finer ships of 22 December, Battle/ShipFineMesh: each ship drawn with the battle modeller's finished model where the
		// game has one for her, near, middle and far by how long she stands in the picture; how many at once in the nearest form,
		// for the Mac's frame check; and, above, the turrets of those ships trained on what they fire at, step 16)
		{ "TheaterSeaFineShips=", "0", "own", "fine ships", true },
		{ "TheaterSeaFineNear=", "2", "with FineShips", "fine ships", true },
		// (and their steel worn by the sea, Battle/ShipGritInk.inl: plates, rust, grime, salt, a deck's planks)
		{ "TheaterSeaShipGrit=", "0", "with FineShips", "ship grit", true },
		// (and what hits leave on it, Battle/ShipScarCore.h: torn holes, burnt paint and soot where each struck)
		{ "TheaterSeaShipScars=", "0", "with FineShips", "ship scars", true },
		// (and the plating under their clean paint, Battle/ShipPlateInk.inl: laps, rivets, welds, plates dished between the frames)
		{ "TheaterSeaShipPlates=", "0", "with FineShips", "ship plates", true },
		// (and the sea's light on it, Battle/ShipSeaInk.inl: the sun off the waves over their sides, and those wet along the waterline)
		{ "TheaterSeaShipSeaLight=", "0", "with FineShips", "ship sea light", true },
		// (what the owner saw in his sea battles on 23 December: the anti-aircraft tracers fat yellow blocks from a way off, now the
		// thin red streaks of the air battles, battle-fx-sea-tracers.json; and no flag on any ship, Battle/SeaFlags.h)
		{ "TheaterSeaTracers=", "0", "own", "tracers", true },
		{ "TheaterSeaFlags=", "0", "own", "flags", true },
		// (and "the fire in the water doesnt look real": burning oil and burning ships as moving pictures, FBattleEffects::SetFilm)
		{ "TheaterSeaFire=", "0", "own", "fire", true },
		// (the big guns' blast at sea, 24 December: its smoke is the filmed fires')
		{ "TheaterSeaBroadside=", "0", "with Fire", "broadside", true },
		// (and the columns of water, which stood like white claws on the Mac that day: moving pictures, in the filmed fires' material)
		{ "TheaterSeaSplashFilm=", "0", "with Fire", "splashes", true },
		// (the next day, "Make the water missed shots dramatic", "With water splashing out everywhere": they fling water out on
		// every side, and it comes down on a ship close by, Battle/SeaDeluge.h)
		{ "TheaterSeaFling=", "0", "with SplashFilm", "splashes", true },
		// (and the ships' funnel smoke of the filmed fires' rolling smoke, FBattleEffects::SetFilmFunnels)
		{ "TheaterSeaFunnelFilm=", "0", "with Fire", "fire", true },
		// (and a hit on a ship, which showed nothing from where the camera watches: a ball of fire that turns into its own smoke)
		{ "TheaterSeaStruck=", "0", "with Fire", "struck ships", true },
		// (and a magazine that goes up: the great blast, its cloud, and her hull torn in two)
		{ "TheaterSeaMagazine=", "0", "with Struck", "struck ships", true },
		// (25 December, "if a boat gets hit shouldnt it rock a bit or a lot?" and "i also think debris should come off": a blow
		// rolls and shakes the ship it strikes, Battle/ShipRock.h; and her deck, plates and splinters fly off her)
		{ "TheaterSeaRock=", "0", "own", "struck ships", true },
		{ "TheaterSeaWreckage=", "0", "own", "struck ships", true },
		// (the same day, "grand and epic", "realistic and cinimatic": the film camera's great shots, a low sun more often than
		// not, and a camera shaken by the guns when their sound arrives: Battle/SEA-GRAND.md)
		{ "TheaterSeaGrand=", "0", "own", "grand", true },
		// (and "how about the machine gun fire from the ships": her light guns fire out of the guns on her model, with burning gas,
		// gun smoke and brass seen from near, Battle/ShipGunPlaces.h)
		{ "TheaterSeaGuns=", "0", "with Fire", "light guns", true },
		// (and those guns turn to the aircraft they fire at, Battle/ShipGunMounts.h)
		{ "TheaterSeaGunsTurn=", "0", "with Guns", "light guns", true },
		// (and "make sure all cannons can move around and shoot in a realistic range of motion": the bigger guns along her sides turn
		// and fire at the ships and the aircraft on their own side, Battle/ShipSideGuns.h)
		{ "TheaterSeaSideGuns=", "0", "with GunsTurn", "light guns", true },
		// (and "What about soldiers on deck", "Should they be jumping off if going down?": a living crew on her, Battle/ShipCrew)
		{ "TheaterSeaDeckCrew=", "0", "with FineShips", "struck ships", true },
		// (and those men run to their posts when the gong rings, Battle/ShipCrewStations.h)
		{ "TheaterSeaCrewStations=", "0", "with DeckCrew", "struck ships", true },
		// (and "lets make the sailors look more detailed when up close": the film camera among those men, at a light gun that fires
		// and at the rail of a ship going down, Battle/SeaAboard.h; the film is -TheaterSeaGrand's)
		{ "TheaterSeaAboard=", "0", "with DeckCrew", "grand", true },
		// (and "keep going", 25 December: a ship filmed until the sea has closed over her, a magazine seen whole, long glasses and a
		// sweep along the flagship to begin with, Battle/SEA-GRAND.md, "To her very end")
		{ "TheaterSeaEpic=", "0", "with Grand", "grand", true },
		// (and that film's beginning in a battle the player commands: BEGIN rings the alarm and his flagship's men run to their
		// guns, Battle/SeaOpening.h)
		{ "TheaterSeaOpening=", "0", "with Aboard", "grand", true },
		// (and "Make the water missed shots dramatic", "Make the waves dynamic hitting the hull": a bow filmed as it goes into a sea,
		// and a deck as the water of a near miss comes down on its men, Battle/SeaPlunge.h and Battle/SeaSoak.h)
		{ "TheaterSeaDrench=", "0", "with Grand", "grand", true },
		// (a thought of our own, 26 December: each big ship's shells throw up water of their own colour, so that he can tell whose
		// fall beside the enemy, Battle/SeaDye.h)
		{ "TheaterSeaDye=", "0", "with Splashes", "splashes", true },
		// (the owner, 26 December: "views of submarines underwater attacking as well as depth charges": the water below as a film
		// shows it, and the eye under it for a boat's shot and a torpedo's hit, Battle/SeaUnderLook.h and Battle/SeaUnderTale.h)
		{ "TheaterSeaUnderFilm=", "0", "own", "under", true },
		// (the ship detail plan, round 1: the ships at sea, each for review pictures until the art director's Mac check; the
		// light, the file's shade on each point and the top light, which takes a value (off or 0, none; 1 or on, 0.10; or a
		// top light from 0.0 to 0.30: TakeReviewNumber); the skin, the rust ramp and the material's own wear; the shade,
		// occlusion, contact shadows and shadow quality; and the reel's two, R1.1's measured shots)
		{ "TheaterSeaShipLight=", "0", "review", "R1.3", true },
		{ "TheaterSeaShipSkin=", "0", "review", "R1.4", true },
		{ "TheaterSeaShipShade=", "0", "review", "R1.3", true },
		{ "TheaterSeaReel=", "off", "review", "R1.1", true },
		{ "TheaterSeaRideStrip=", "off", "review", "R1.1", true },
	};
	inline constexpr int Count = static_cast<int>(sizeof(All) / sizeof(All[0]));

	/** A switch found on the command line: its place in All, and its value (empty for a flag). */
	struct Asked
	{
		int Index = -1;
		std::string Value;
	};

	inline bool TakesValue(const Switch& One)
	{
		const std::string Name = One.Name;
		return !Name.empty() && Name.back() == '=';
	}

	/** The sea's look as the scene applied it, read once as it opens (ASeaBattle::OpenOn) and said at its end by the "Sea
	 * look:" line from this, not from the command line again: the tier in force (0 until step 15 builds the tier, and
	 * after it what the scene took, from the command line, the saved choice or the frame guard's step down) and every
	 * switch of the table asked for, with its value as the scene took it. Each step that builds a switch writes its value
	 * in force here. */
	struct Look
	{
		int Tier = 0;
		std::vector<Asked> Given;
	};

	/** The switches of a table asked for, in the table's order: AskedFor(One, Value) says whether the switch One was asked
	 * for and, for one that takes a value, gives it (the scene asks the engine's command line; the cloud test a list). */
	template <typename AskFn>
	Look ReadOf(const Switch* Table, int Rows, AskFn&& AskedFor)
	{
		Look Out;
		for (int K = 0; K < Rows; ++K)
		{
			Asked One;
			if (AskedFor(Table[K], One.Value))
			{
				One.Index = K;
				One.Value = TakesValue(Table[K]) ? One.Value : std::string();
				Out.Given.push_back(One);
			}
		}
		return Out;
	}

	/** A built switch of 0 or 1 as the scene takes it (step 1(a)'s -TheaterSeaMarksPool=): on only when asked for as 1. Its
	 * value in force is written back into the look (1, or 0 for anything else asked), so the "Sea look:" line says what was
	 * applied, not what was typed. */
	inline bool TakeOnOff(Look& InForce, const char* Name)
	{
		for (Asked& One : InForce.Given)
		{
			if (One.Index >= 0 && One.Index < Count && std::string(All[One.Index].Name) == Name)
			{
				One.Value = One.Value == "1" ? "1" : "0";
				return One.Value == "1";
			}
		}
		return false;
	}

	/** A review switch of 0 or 1 (the ship detail plan's ships at sea, "review": review pictures only): taken as TakeOnOff
	 * takes it where review pictures are made (bReview), and never anywhere else, which is the month's sea scene inside a
	 * campaign: there it is off and, if it was asked for, said as 0 on the "Sea look:" line. */
	inline bool TakeReview(Look& InForce, const char* Name, bool bReview)
	{
		for (Asked& One : InForce.Given)
		{
			if (!bReview && One.Index >= 0 && One.Index < Count && std::string(All[One.Index].Name) == Name)
			{
				One.Value = "0";
			}
		}
		return TakeOnOff(InForce, Name);
	}

	/** A switch of 0 or 1 that only some builds can draw (the dramatic moments' -TheaterSeaGunSmoke=, which needs the kit's
	 * sea lamps): taken as TakeOnOff takes it where it can be drawn (bCan); where it cannot, off and, if it was asked for as
	 * 1, refused (OutRefused, for the scene's warning) and said as 0 on the "Sea look:" line. */
	inline bool TakeOnOffWhere(Look& InForce, const char* Name, bool bCan, bool* OutRefused = nullptr)
	{
		bool bRefused = false;
		for (Asked& One : InForce.Given)
		{
			if (!bCan && One.Index >= 0 && One.Index < Count && std::string(All[One.Index].Name) == Name)
			{
				bRefused = bRefused || One.Value == "1";
				One.Value = "0";
			}
		}
		if (OutRefused)
		{
			*OutRefused = bRefused;
		}
		return TakeOnOff(InForce, Name);
	}

	/** Plain digits with at most one point, as 0.08, 0.10, .1 or 0 (no sign, no exponent, no space, at most 12 digits), read
	 * as a float, the same on every machine (no locale); false for anything else. */
	inline bool PlainNumber(const std::string& Text, float& Out)
	{
		double Whole = 0.0, Part = 0.0, Scale = 1.0;
		int Digits = 0, Points = 0;
		for (const char C : Text)
		{
			if (C == '.')
			{
				++Points;
				continue;
			}
			if (C < '0' || C > '9' || Digits >= 12)
			{
				return false;
			}
			++Digits;
			if (Points == 0)
			{
				Whole = Whole * 10.0 + (C - '0');
			}
			else
			{
				Part = Part * 10.0 + (C - '0');
				Scale *= 10.0;
			}
		}
		if (Digits == 0 || Points > 1)
		{
			return false;
		}
		Out = static_cast<float>(Whole + Part / Scale);
		return true;
	}

	/** The finest a review switch's number is taken to: four places after the point (0.0001), not counting zeros at the
	 * end (0.10000 is 0.1). A number given finer, such as 0.0000000001, is refused and taken as off, so NumberSaid can
	 * always say the value in force back exactly and never says a light that is on as 0 or as 0.000000000. */
	inline constexpr int NumberPlaces = 4;

	/** How many places after the point plain digits give, not counting zeros at the end (0.125: 3, 0.10000: 1, 1: 0). */
	inline int PlacesOf(const std::string& Text)
	{
		const size_t Point = Text.find('.');
		if (Point == std::string::npos)
		{
			return 0;
		}
		size_t End = Text.size();
		while (End > Point + 1 && Text[End - 1] == '0')
		{
			--End;
		}
		return static_cast<int>(End - Point - 1);
	}

	/** A number as the "Sea look:" line says it: 0 for none, else with two places at least (0.10) and as many more as it
	 * needs to be read back as the same number (0.125). Every number TakeReviewNumber takes (at most NumberPlaces places)
	 * is said back exactly within four places. */
	inline std::string NumberSaid(float Value)
	{
		if (Value == 0.0f)
		{
			return "0";
		}
		char Text[48] = {};
		for (int Places = 2; Places <= 9; ++Places)
		{
			std::snprintf(Text, sizeof(Text), "%.*f", Places, static_cast<double>(Value));
			float Back = 0.0f;
			if (PlainNumber(Text, Back) && Back == Value)
			{
				break;
			}
		}
		return Text;
	}

	/** A review switch that takes a number, as TakeReviewNumber took it (the ship detail plan's -TheaterSeaShipLight=, the
	 * ships' top light): Value, the number in force, 0 for none; bRefused, asked for with a value it does not take (Typed),
	 * and so taken as off. */
	struct Number
	{
		float Value = 0.0f;
		bool bRefused = false;
		std::string Typed;
	};

	/** A review switch that takes a number: off or 0, none (0); 1 or on, OnValue; a number in plain digits from 0 to Most,
	 * given to at most NumberPlaces places after the point, that number; anything else refused and taken as off. As
	 * TakeReview, it is taken only where review pictures are made (bReview): in the month's sea scene inside a campaign it
	 * is off, whatever was asked. Its value in force is written back into the look (NumberSaid: 0, or the number as 0.10),
	 * so the "Sea look:" line says what was applied. */
	inline Number TakeReviewNumber(Look& InForce, const char* Name, bool bReview, float OnValue, float Most)
	{
		Number Out;
		for (Asked& One : InForce.Given)
		{
			if (One.Index < 0 || One.Index >= Count || std::string(All[One.Index].Name) != Name)
			{
				continue;
			}
			Out.Typed = One.Value;
			std::string Word;
			for (const char C : One.Value)
			{
				Word += (C >= 'A' && C <= 'Z') ? static_cast<char>(C - 'A' + 'a') : C;
			}
			float Got = 0.0f;
			if (Word == "off")
			{
				Out.Value = 0.0f;
			}
			else if (Word == "1" || Word == "on")
			{
				Out.Value = OnValue;
			}
			else if (PlainNumber(Word, Got) && Got <= Most && PlacesOf(Word) <= NumberPlaces)
			{
				Out.Value = Got;
			}
			else
			{
				Out.Value = 0.0f;
				Out.bRefused = bReview;
			}
			Out.Value = bReview ? Out.Value : 0.0f;
			One.Value = NumberSaid(Out.Value);
		}
		return Out;
	}

	/** The release 2 sea's switches asked for (ReadOf of All); the tier 0 until step 15 builds it. */
	template <typename AskFn>
	Look Read(AskFn&& AskedFor)
	{
		return ReadOf(All, Count, AskedFor);
	}

	/** A switch as it is written on the command line, with a value. */
	inline std::string Spelled(const Switch& One, const std::string& Value)
	{
		return TakesValue(One) ? "-" + std::string(One.Name) + Value : "-" + std::string(One.Name) + (Value.empty() ? "" : " " + Value);
	}

	/** The "Sea look:" line of a table of switches (All, or a test's own): the tier, every built switch with its value
	 * in force (asked or today's), and any asked for before its step has landed, which changes nothing. */
	inline std::string LineOf(const Switch* Table, int Rows, int Tier, const std::vector<Asked>& Given)
	{
		std::string Text = "Sea look: tier " + std::to_string(Tier) + (Tier == 0 ? " (release 1.5's sea, as made)" : "");
		int Built = 0;
		std::string InForce, NotBuilt;
		for (int K = 0; K < Rows; ++K)
		{
			const Switch& One = Table[K];
			const Asked* Mine = nullptr;
			for (const Asked& Each : Given)
			{
				Mine = Each.Index == K ? &Each : Mine;
			}
			if (One.bBuilt)
			{
				++Built;
				InForce += (InForce.empty() ? "" : ", ") + (Mine ? Spelled(One, Mine->Value) + " (asked)" : Spelled(One, TakesValue(One) ? One.Today : "off"));
			}
			else if (Mine)
			{
				NotBuilt += (NotBuilt.empty() ? "" : ", ") + Spelled(One, Mine->Value);
			}
		}
		if (Built == 0)
		{
			Text += "; none of the release 2 sea's " + std::to_string(Rows) + " switches is built yet, so every one is at today's value";
		}
		else
		{
			Text += "; " + std::to_string(Built) + " of the release 2 sea's " + std::to_string(Rows) + " switches built, in force: " + InForce;
		}
		if (!NotBuilt.empty())
		{
			Text += "; asked for but not built yet, so nothing changes: " + NotBuilt;
		}
		return Text + ".";
	}

	/** The "Sea look:" line of the release 2 sea's switches. Tier is the tier in force (0 until step 15 builds it). */
	inline std::string Line(int Tier, const std::vector<Asked>& Given)
	{
		return LineOf(All, Count, Tier, Given);
	}

	/** The "Sea look:" line of the look the scene applied. */
	inline std::string Line(const Look& InForce)
	{
		return Line(InForce.Tier, InForce.Given);
	}
}
